// SPDX-License-Identifier: GPL-2.0-or-later
#include "quantum.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "wear_leveling_rp2040_flash_config.h"
#include "split_util.h"
#include "transactions.h"
#include "vial.h"
#include "vialrgb.h"
#include "oled_picture.h"

/* side 0 just below the EEPROM, side 1 below that */
#define PIC_BASE(side) (WEAR_LEVELING_RP2040_FLASH_BASE - ((side) + 1u) * OLED_PICTURE_AREA_SIZE)
#define PIC_PAGE FLASH_PAGE_SIZE  /* 256 */
#define PIC_DATA_OFFSET PIC_PAGE  /* the header has the first page to itself */
#define PIC_MAX_BYTES (OLED_PICTURE_AREA_SIZE - PIC_DATA_OFFSET)
#define PIC_FLASH(side, off) ((const uint8_t *)(XIP_BASE + PIC_BASE(side) + (off)))

_Static_assert(PIC_PAGE == 256, "unexpected flash page size");
_Static_assert(PIC_BASE(0) % FLASH_SECTOR_SIZE == 0, "picture area must start on a flash sector");
_Static_assert((OLED_PICTURE_AREA_SIZE) % FLASH_SECTOR_SIZE == 0, "picture area must be whole flash sectors");
/* Firmware grows up from the start of flash; it is ~0.1 MB of 2 MB. */
_Static_assert(PIC_BASE(OLED_PICTURE_SIDES - 1u) >= 0x100000u, "picture area too close to the firmware");

#define PIC_FORWARD_BYTES 96 /* picture bytes per split packet */
_Static_assert(PIC_FORWARD_BYTES + 4 <= RPC_M2S_BUFFER_SIZE, "picture packet does not fit RPC_M2S_BUFFER_SIZE");
_Static_assert(VIALRGB_OLED_PICTURE_STATUS_SIZE <= RPC_S2M_BUFFER_SIZE, "picture status does not fit RPC_S2M_BUFFER_SIZE");

#define PIC_HEADER_MAGIC 0x43495058u /* "XPIC" */

/* Written last, once the whole picture is in flash and its CRC is right: an interrupted
 * upload leaves no header, so it reads as "no picture". */
typedef struct {
    uint32_t magic;
    uint8_t  version;
    uint8_t  rows;
    uint16_t frames;
    uint32_t size;
    uint32_t crc;
} pic_header_t;

enum { SLAVE_NONE, SLAVE_OK, SLAVE_FAILED };

/* The upload in progress. Commands come from the HID handler (master) or the split
 * transport's slave context; flash is written only from oled_picture_task(). They take
 * turns on `state`: commands change things only outside ERASING / SAVING, the task only
 * inside them. */
static volatile uint8_t  state    = VIALRGB_OLED_PICTURE_IDLE;
static volatile uint16_t received = 0;
static uint8_t           up_side;
static uint8_t           up_rows;
static uint16_t          up_frames;
static uint16_t          up_size;
static uint32_t          up_crc;
static uint8_t           page[PIC_PAGE] __attribute__((aligned(4)));
static uint8_t           erase_next;

/* per side */
static volatile bool valid[OLED_PICTURE_SIDES]; /* `stored` describes a complete picture */
static pic_header_t  stored[OLED_PICTURE_SIDES];

/* master: passing the upload on to the other half */
static bool     local_done  = false;
static uint8_t  slave       = SLAVE_NONE;
static uint16_t fwd_off     = 0;
static uint32_t fwd_started = 0;
static uint32_t fwd_last    = 0;

// ---- flash ----

/* Same way the wear-leveling driver does it: the flash cannot be read meanwhile, so
 * nothing else may run. About 50 ms for an erase, 1 ms for a page. */
static void pic_erase_sector(uint32_t offset) {
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(PIC_BASE(up_side) + offset, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
}

static void pic_program_page(uint32_t offset) {
    uint32_t irq = save_and_disable_interrupts();
    flash_range_program(PIC_BASE(up_side) + offset, page, PIC_PAGE);
    restore_interrupts(irq);
}

static uint32_t pic_crc32(const uint8_t *data, uint32_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    while (length--) {
        crc ^= *data++;
        for (uint8_t i = 0; i < 8; i++) crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1u));
    }
    return ~crc;
}

static void pic_load_header(uint8_t side) {
    pic_header_t *h = &stored[side];
    memcpy(h, PIC_FLASH(side, 0), sizeof(*h));
    valid[side] = h->magic == PIC_HEADER_MAGIC && h->version == 1 && h->rows >= 1 &&
                  h->rows <= OLED_PICTURE_MAX_ROWS && h->frames >= 1 && h->size <= PIC_MAX_BYTES &&
                  h->size == (uint32_t)h->rows * OLED_PICTURE_ROW_BYTES * h->frames;
}

// ---- commands (no flash writes here) ----

static void pic_begin(const uint8_t *a) {
    if (state == VIALRGB_OLED_PICTURE_ERASING || state == VIALRGB_OLED_PICTURE_SAVING) return;
    uint8_t  rows   = a[0];
    uint16_t frames = a[1] | (a[2] << 8);
    uint32_t size   = (uint32_t)rows * OLED_PICTURE_ROW_BYTES * frames;
    uint32_t crc    = a[3] | (a[4] << 8) | ((uint32_t)a[5] << 16) | ((uint32_t)a[6] << 24);
    uint8_t  side   = a[7];
    if (side >= OLED_PICTURE_SIDES || rows < 1 || rows > OLED_PICTURE_MAX_ROWS || size > PIC_MAX_BYTES) {
        state = VIALRGB_OLED_PICTURE_FAILED;
        return;
    }
    if (state == (up_frames ? VIALRGB_OLED_PICTURE_RECEIVING : VIALRGB_OLED_PICTURE_IDLE) && !valid[side] && received == 0 &&
        side == up_side && rows == up_rows && frames == up_frames && crc == up_crc) {
        return; /* a repeat of the same request */
    }
    valid[side] = false;
    received   = 0;
    up_side    = side;
    up_rows    = rows;
    up_frames  = frames;
    up_size    = size;
    up_crc     = crc;
    erase_next = 0;
    slave      = SLAVE_NONE;
    local_done = false;
    state      = VIALRGB_OLED_PICTURE_ERASING;
}

/* a: offset (2), count, bytes. Takes only what comes next in the picture, so repeated
 * or late packets do no harm; the sender carries on from `received` in the status. */
static void pic_data(const uint8_t *a, uint8_t avail) {
    if (state != VIALRGB_OLED_PICTURE_RECEIVING) return;
    uint16_t offset = a[0] | (a[1] << 8);
    uint16_t count  = a[2];
    uint16_t at     = received % PIC_PAGE;
    if (offset != received) return;
    if (count > avail) count = avail;
    if (count > PIC_PAGE - at) count = PIC_PAGE - at;
    if (count > up_size - received) count = up_size - received;
    if (count == 0) return;
    memcpy(page + at, a + 3, count);
    received += count;
    at += count;
    if (at == PIC_PAGE || received == up_size) {
        memset(page + at, 0xFF, PIC_PAGE - at);
        local_done = false;
        state      = VIALRGB_OLED_PICTURE_SAVING;
    }
}

static void pic_command(const uint8_t *msg, uint8_t length) {
    switch (msg[0]) {
        case VIALRGB_OLED_PICTURE_OP_BEGIN:
            if (length >= 9) pic_begin(msg + 1);
            break;
        case VIALRGB_OLED_PICTURE_OP_DATA:
            if (length >= 4) pic_data(msg + 1, length - 4);
            break;
    }
}

void oled_picture_command(const uint8_t *msg) {
    pic_command(msg, VIAL_RAW_EPSIZE - 2);
}

void oled_picture_status(uint8_t side, uint8_t *out) {
    memset(out, 0, VIALRGB_OLED_PICTURE_STATUS_SIZE);
    if (side >= OLED_PICTURE_SIDES) return;
    bool     ok     = valid[side];
    uint8_t  rows   = ok ? stored[side].rows : up_rows;
    uint16_t frames = ok ? stored[side].frames : up_frames;
    uint32_t crc    = ok ? stored[side].crc : up_crc;
    out[0]  = VIALRGB_OLED_PICTURE_MAGIC;
    out[1]  = VIALRGB_OLED_PICTURE_VERSION;
    out[2]  = state;
    out[3]  = ok ? 1 : 0;
    out[4]  = received & 0xFF;
    out[5]  = received >> 8;
    out[6]  = PIC_MAX_BYTES & 0xFF;
    out[7]  = PIC_MAX_BYTES >> 8;
    out[8]  = rows;
    out[9]  = frames & 0xFF;
    out[10] = frames >> 8;
    out[11] = crc & 0xFF;
    out[12] = crc >> 8;
    out[13] = crc >> 16;
    out[14] = crc >> 24;
    out[15] = slave;
}

/* slave: a command from the master, answered with this half's status */
static void pic_sync_handler(uint8_t in_len, const void *in, uint8_t out_len, void *out) {
    if (in_len < 4) return;
    pic_command((const uint8_t *)in, in_len);
    if (out_len >= VIALRGB_OLED_PICTURE_STATUS_SIZE) oled_picture_status(up_side, (uint8_t *)out);
}

// ---- task ----

/* Master: pass the current step on to the other half. True when it is done (or the
 * other half is given up on, which the status reports). */
static bool pic_forward(void) {
    if (slave != SLAVE_OK) return true;
    bool erasing = state == VIALRGB_OLED_PICTURE_ERASING;
    if (timer_elapsed32(fwd_started) > (erasing ? 12000 : 4000)) {
        slave = SLAVE_FAILED;
        return true;
    }
    if (timer_elapsed32(fwd_last) < 2) return false;
    fwd_last = timer_read32();

    uint8_t msg[4 + PIC_FORWARD_BYTES];
    uint8_t st[VIALRGB_OLED_PICTURE_STATUS_SIZE] = {0};
    uint8_t length;
    if (erasing) {
        msg[0] = VIALRGB_OLED_PICTURE_OP_BEGIN;
        msg[1] = up_rows;
        msg[2] = up_frames & 0xFF;
        msg[3] = up_frames >> 8;
        msg[4] = up_crc & 0xFF;
        msg[5] = up_crc >> 8;
        msg[6] = up_crc >> 16;
        msg[7] = up_crc >> 24;
        msg[8] = up_side;
        length = 9;
    } else {
        /* count 0 just asks for the status */
        uint16_t count = received - fwd_off;
        if (count > PIC_FORWARD_BYTES) count = PIC_FORWARD_BYTES;
        msg[0] = VIALRGB_OLED_PICTURE_OP_DATA;
        msg[1] = fwd_off & 0xFF;
        msg[2] = fwd_off >> 8;
        msg[3] = count;
        memcpy(msg + 4, page + fwd_off % PIC_PAGE, count);
        length = 4 + count;
    }
    if (!transaction_rpc_exec(OLED_PICTURE_SYNC, length, msg, sizeof(st), st)) return false;
    if (st[0] != VIALRGB_OLED_PICTURE_MAGIC || st[1] != VIALRGB_OLED_PICTURE_VERSION) return false;

    uint16_t s_received = st[4] | (st[5] << 8);
    uint16_t s_frames   = st[9] | (st[10] << 8);
    uint32_t s_crc      = st[11] | (st[12] << 8) | ((uint32_t)st[13] << 16) | ((uint32_t)st[14] << 24);
    if (erasing) {
        if (st[8] != up_rows || s_frames != up_frames || s_crc != up_crc || s_received != 0) return false;
        return st[2] == (up_size ? VIALRGB_OLED_PICTURE_RECEIVING : VIALRGB_OLED_PICTURE_IDLE) && !st[3];
    }
    if (st[2] == VIALRGB_OLED_PICTURE_FAILED) {
        slave = SLAVE_FAILED;
        return true;
    }
    if (st[2] == VIALRGB_OLED_PICTURE_SAVING || st[2] == VIALRGB_OLED_PICTURE_ERASING) return false;
    /* never outside the page still held here */
    uint16_t page_start = (received - 1) / PIC_PAGE * PIC_PAGE;
    if (s_received < page_start || s_received > received) return false;
    fwd_off = s_received;
    if (fwd_off != received) return false;
    return st[2] == (received == up_size ? VIALRGB_OLED_PICTURE_DONE : VIALRGB_OLED_PICTURE_RECEIVING);
}

/* This half has the whole picture: check it, then make it valid */
static bool pic_finish(void) {
    if (pic_crc32(PIC_FLASH(up_side, PIC_DATA_OFFSET), up_size) != up_crc) return false;
    pic_header_t h = {.magic = PIC_HEADER_MAGIC, .version = 1, .rows = up_rows, .frames = up_frames, .size = up_size, .crc = up_crc};
    memset(page, 0xFF, sizeof(page));
    memcpy(page, &h, sizeof(h));
    pic_program_page(0);
    pic_load_header(up_side);
    return valid[up_side];
}

void oled_picture_task(void) {
    if (state != VIALRGB_OLED_PICTURE_ERASING && state != VIALRGB_OLED_PICTURE_SAVING) return;
    bool erasing = state == VIALRGB_OLED_PICTURE_ERASING;

    if (!local_done) {
        if (erasing) {
            pic_erase_sector((uint32_t)erase_next * FLASH_SECTOR_SIZE);
            erase_next++;
            if ((uint32_t)erase_next * FLASH_SECTOR_SIZE < PIC_DATA_OFFSET + (uint32_t)up_size) return;
            if (is_keyboard_master()) slave = is_transport_connected() ? SLAVE_OK : SLAVE_NONE;
        } else {
            fwd_off = (received - 1) / PIC_PAGE * PIC_PAGE;
            pic_program_page(PIC_DATA_OFFSET + fwd_off);
        }
        fwd_started = timer_read32();
        local_done  = true;
    }

    if (is_keyboard_master() && !pic_forward()) return;

    local_done = false; /* before the state: a command may follow at once */
    if (erasing) {
        state = up_size ? VIALRGB_OLED_PICTURE_RECEIVING : VIALRGB_OLED_PICTURE_IDLE;
    } else if (received == up_size) {
        state = pic_finish() ? VIALRGB_OLED_PICTURE_DONE : VIALRGB_OLED_PICTURE_FAILED;
    } else {
        state = VIALRGB_OLED_PICTURE_RECEIVING;
    }
}

void oled_picture_init(void) {
    for (uint8_t side = 0; side < OLED_PICTURE_SIDES; side++) pic_load_header(side);
    transaction_register_rpc(OLED_PICTURE_SYNC, pic_sync_handler);
}

// ---- drawing ----

uint16_t oled_picture_frames(uint8_t side) {
    return valid[side] ? stored[side].frames : 0;
}

uint8_t oled_picture_rows(uint8_t side) {
    return stored[side].rows;
}

const uint8_t *oled_picture_frame(uint8_t side, uint16_t frame) {
    return PIC_FLASH(side, PIC_DATA_OFFSET + (uint32_t)frame * stored[side].rows * OLED_PICTURE_ROW_BYTES);
}

// ---- Vial ----

void vialrgb_get_oled_picture_user(uint8_t side, uint8_t *args) {
    oled_picture_status(side, args);
}

_Static_assert(4 + VIALRGB_OLED_PICTURE_READ_BYTES <= VIAL_RAW_EPSIZE - 2, "picture read answer does not fit a packet");

/* args comes zero-filled; left that way when there is nothing to read */
void vialrgb_read_oled_picture_user(uint8_t side, uint16_t offset, uint8_t *args) {
    if (side >= OLED_PICTURE_SIDES || !valid[side] || offset >= stored[side].size) return;
    uint16_t count = stored[side].size - offset;
    if (count > VIALRGB_OLED_PICTURE_READ_BYTES) count = VIALRGB_OLED_PICTURE_READ_BYTES;
    args[0] = VIALRGB_OLED_PICTURE_READ_MAGIC;
    args[1] = side;
    args[2] = offset & 0xFF;
    args[3] = offset >> 8;
    memcpy(args + 4, PIC_FLASH(side, PIC_DATA_OFFSET + offset), count);
}

void vialrgb_set_oled_picture_user(uint8_t *args) {
    oled_picture_command(args);
    memset(args, 0, VIAL_RAW_EPSIZE - 2);
    oled_picture_status(up_side, args);
}
