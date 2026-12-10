// SPDX-License-Identifier: GPL-2.0-or-later
/* OLED settings made in Vial (VIALRGB 0x55): what they are, checking, loading and saving.
 *
 * Shared by the xcmkb keymaps. This is part of keymap.c, not a module of its own: include it
 * once, after the keymap's EEPROM map. The keymap
 *   - defines EEPROM_OLED_SETTINGS_{MAGIC,VERSION,DATA}_OFFSET and _END;
 *   - calls oled_settings_load() in keyboard_post_init_user(), oled_settings_flush(false) in
 *     housekeeping_task_user() and oled_settings_flush(true) in vialrgb_save_user();
 *   - carries g_oled_sides to the other half as the last field of tp_info_payload_t, and
 *     its handler there calls oled_settings_receive().
 * In the keymap's config.h:
 *   - OLED_TWO_SCREENS: a screen on each half, with its own settings and picture. They belong
 *     to the left and the right half, wherever the USB cable is;
 *   - OLED_SPACESHIP: oled_data.h has the spaceship animation.
 * xcmkb_oled_screen.h draws with them. */
#pragma once

#include "vialrgb.h"

/* (v5.12) Runtime OLED settings, VIALRGB 0x55 (layout in quantum/vialrgb.h).
 * Both halves hold the settings of both sides: the master's copy reaches the slave with
 * TP_INFO_SYNC. */
#ifdef OLED_TWO_SCREENS
#    define OLED_SIDES 2
#else
#    define OLED_SIDES 1
#endif

/* Blocks on the screen, in wire order. Each can be hidden or start on any row where
 * it fits; the screen has 16 rows, so not all of them fit at once. */
enum oled_block {
    OLED_B_NAME, OLED_B_OS, OLED_B_NUMLK, OLED_B_GESTURE, OLED_B_MODE, OLED_B_DPI, OLED_B_SCR,
    OLED_B_LAYER, OLED_B_DIGIT, OLED_B_WPM, OLED_B_CAPS, OLED_B_PICTURE, OLED_B_COUNT
};
#define OLED_ROW_HIDDEN 0xFF
/* the picture's rows are a setting, see oled_block_height() */
static const uint8_t oled_block_rows[OLED_B_COUNT]     = {1, 1, 1, 2, 1, 1, 1, 1, 4, 3, 1, 0};
static const uint8_t oled_default_layout[OLED_B_COUNT] = {1, 2, 3, 4, 6, 8, 9, 10, 12, OLED_ROW_HIDDEN,
                                                          OLED_ROW_HIDDEN, OLED_ROW_HIDDEN};

typedef struct {
    uint8_t brightness;       /* 0-255, contrast register                          */
    uint8_t options;          /* OLED_OPT_* bits                                   */
    uint8_t overlay_s;        /* slave TP_INFO overlay length, 0 = off, 1-30       */
    uint8_t row[OLED_B_COUNT];/* first row of each block, or OLED_ROW_HIDDEN       */
    uint8_t pic_rows;         /* 1-16: rows the uploaded picture takes             */
    uint8_t pic_frame_10ms;   /* 3-50: its frame time in 10 ms steps               */
} __attribute__((packed)) oled_settings_t;
_Static_assert(sizeof(oled_settings_t) == 17, "oled_settings_t must stay 17 bytes (VIALRGB 0x55 wire format)");

#define OLED_SETTINGS_EEPROM_MAGIC   0x4F53u  /* 'O','S' */
#define OLED_SETTINGS_EEPROM_VERSION (OLED_SIDES > 1 ? 6 : 5)   /* 6 = 5 with a second struct; 3, 4 = older */
/* EEPROM versions 3 and 4 had an animation (its speed, and its row as the 12th block);
 * 3 had no picture yet */
#define OLED_SETTINGS_V3_SIZE 16
#define OLED_SETTINGS_V4_SIZE 19

#define OLED_OPT_OFF  0x01   /* the whole screen stays off */
#define OLED_OPT_FLIP 0x02   /* upside-down */
#define OLED_OPT_SPACESHIP 0x04   /* the animation instead of the blocks (OLED_SPACESHIP) */

/* Capability bits reported by 0x55 GET: b0 brightness, b1 blocks, b2 spaceship, b4 overlay, b5 flip,
 * b6 screen off, b7 two screens. */
#ifdef OLED_SPACESHIP
#    define OLED_SETTINGS_OPTIONS (OLED_OPT_OFF | OLED_OPT_FLIP | OLED_OPT_SPACESHIP)
#    define OLED_SETTINGS_CAP_SPACESHIP 0x04
#else
#    define OLED_SETTINGS_OPTIONS (OLED_OPT_OFF | OLED_OPT_FLIP)
#    define OLED_SETTINGS_CAP_SPACESHIP 0
#endif
#define OLED_SETTINGS_CAPS (0x01 | 0x02 | OLED_SETTINGS_CAP_SPACESHIP | 0x10 | 0x20 | 0x40 | (OLED_SIDES > 1 ? 0x80 : 0))

#define OLED_ANIM_MIN 3
#define OLED_ANIM_MAX 50
#define OLED_OVERLAY_MAX_S 30
#define OLED_SETTINGS_SAVE_DELAY_MS 1500   /* EEPROM write this long after the last change */
#define OLED_WPM_BAR_MAX 150               /* WPM at which the bar is full */

#ifdef OLED_BRIGHTNESS
#    define OLED_SETTINGS_DEFAULT_BRIGHTNESS OLED_BRIGHTNESS
#else
#    define OLED_SETTINGS_DEFAULT_BRIGHTNESS 100
#endif

_Static_assert(EEPROM_OLED_SETTINGS_DATA_OFFSET + OLED_SIDES * sizeof(oled_settings_t) <= EEPROM_OLED_SETTINGS_END,
               "OLED settings struct overflows its reserved block");
_Static_assert(EEPROM_OLED_SETTINGS_END <= WEAR_LEVELING_LOGICAL_SIZE,
               "OLED settings block runs past the end of the EEPROM");

/* (v5.12) runtime OLED settings. g_oled_sides has the left and the right screen's;
 * g_oled_settings is the one of the half this runs on, which it renders with.
 *  - dirty/dirty_timer: EEPROM save pending; housekeeping_task_user writes it
 *    OLED_SETTINGS_SAVE_DELAY_MS after the last change (never from the HID or RPC
 *    handler), vialrgb_save_user flushes it at once.
 *  - apply: oled_task_user must re-apply brightness / clear the screen. Set at boot
 *    and on every change; on the slave it is set from the RPC handler, which must
 *    not touch I2C itself. */
static oled_settings_t g_oled_sides[OLED_SIDES];
static inline uint8_t oled_this_side(void) {
    return (OLED_SIDES > 1 && !is_keyboard_left()) ? 1 : 0;
}
#define g_oled_settings (g_oled_sides[oled_this_side()])
static bool     g_oled_settings_dirty       = false;
static uint32_t g_oled_settings_dirty_timer = 0;
static bool     g_oled_settings_apply       = true;

static void oled_settings_defaults(oled_settings_t *s, uint8_t side) {
    memset(s, 0, sizeof(*s));
    s->brightness      = OLED_SETTINGS_DEFAULT_BRIGHTNESS;
    s->overlay_s       = 5;
#ifdef OLED_SPACESHIP
    if (side == 1) s->options = OLED_OPT_SPACESHIP;   /* as before v5.12, with the USB cable on the left */
#endif
    memcpy(s->row, oled_default_layout, sizeof(s->row));
    s->pic_rows        = 5;
    s->pic_frame_10ms  = 10;
}

static uint8_t oled_block_height(const oled_settings_t *s, uint8_t block) {
    return block == OLED_B_PICTURE ? s->pic_rows : oled_block_rows[block];
}

/* Every shown block on the screen and no two on the same row */
static bool oled_layout_valid(const oled_settings_t *s) {
    uint32_t used = 0;
    for (uint8_t i = 0; i < OLED_B_COUNT; i++) {
        if (s->row[i] == OLED_ROW_HIDDEN) continue;
        uint8_t rows = oled_block_height(s, i);
        if (s->row[i] + rows > 16) return false;
        uint32_t mask = ((1ul << rows) - 1) << s->row[i];
        if (used & mask) return false;
        used |= mask;
    }
    return true;
}

static void oled_settings_sanitize(oled_settings_t *s) {
    /* brightness: any 0-255 is a valid contrast value */
    s->options &= OLED_SETTINGS_OPTIONS;
    if (s->overlay_s > OLED_OVERLAY_MAX_S) s->overlay_s = OLED_OVERLAY_MAX_S;
    if (s->pic_rows < 1) s->pic_rows = 1;
    if (s->pic_rows > 16) s->pic_rows = 16;
    if (s->pic_frame_10ms < OLED_ANIM_MIN) s->pic_frame_10ms = OLED_ANIM_MIN;
    if (s->pic_frame_10ms > OLED_ANIM_MAX) s->pic_frame_10ms = OLED_ANIM_MAX;
    if (!oled_layout_valid(s)) memcpy(s->row, oled_default_layout, sizeof(s->row));
}

static void oled_settings_load(void) {
    uint8_t version = eeprom_read_byte((const uint8_t *)EEPROM_OLED_SETTINGS_VERSION_OFFSET);
    bool    stored  = eeprom_read_word((const uint16_t *)EEPROM_OLED_SETTINGS_MAGIC_OFFSET) == OLED_SETTINGS_EEPROM_MAGIC;
    for (uint8_t side = 0; side < OLED_SIDES; side++) oled_settings_defaults(&g_oled_sides[side], side);
    if (stored && version == OLED_SETTINGS_EEPROM_VERSION) {
        eeprom_read_block(g_oled_sides, (const void *)EEPROM_OLED_SETTINGS_DATA_OFFSET, sizeof(g_oled_sides));
    } else if (stored && version == 5) {   /* one screen's: they become the left one's */
        eeprom_read_block(&g_oled_sides[0], (const void *)EEPROM_OLED_SETTINGS_DATA_OFFSET, sizeof(oled_settings_t));
    } else if (stored && (version == 3 || version == 4)) {
        oled_settings_t *s = &g_oled_sides[0];
        uint8_t old[OLED_SETTINGS_V4_SIZE];
        eeprom_read_block(old, (const void *)EEPROM_OLED_SETTINGS_DATA_OFFSET,
                          version == 3 ? OLED_SETTINGS_V3_SIZE : OLED_SETTINGS_V4_SIZE);
        s->brightness = old[0];
        s->options    = old[1];
        s->overlay_s  = old[3];
        memcpy(s->row, old + 4, OLED_B_PICTURE);   /* the blocks before the animation */
        if (version == 4) {
            s->row[OLED_B_PICTURE] = old[16];
            s->pic_rows            = old[17];
            s->pic_frame_10ms      = old[18];
        }
    }
    for (uint8_t side = 0; side < OLED_SIDES; side++) oled_settings_sanitize(&g_oled_sides[side]);
    g_oled_settings_apply = true;
}

static void oled_settings_save(void) {
    eeprom_update_word((uint16_t *)EEPROM_OLED_SETTINGS_MAGIC_OFFSET, OLED_SETTINGS_EEPROM_MAGIC);
    eeprom_update_byte((uint8_t *)EEPROM_OLED_SETTINGS_VERSION_OFFSET, OLED_SETTINGS_EEPROM_VERSION);
    eeprom_update_block(g_oled_sides, (void *)EEPROM_OLED_SETTINGS_DATA_OFFSET, sizeof(g_oled_sides));
}

/* Store a (sanitized) new value: RAM now, EEPROM later. Returns false if unchanged. */
static bool oled_settings_store(uint8_t side, const oled_settings_t *s) {
    if (memcmp(s, &g_oled_sides[side], sizeof(oled_settings_t)) == 0) return false;
    memcpy(&g_oled_sides[side], s, sizeof(oled_settings_t));
    g_oled_settings_dirty_timer = timer_read32();
    g_oled_settings_dirty       = true;
    g_oled_settings_apply       = true;   /* set last: the slave's RPC handler runs in another thread */
    return true;
}

/* Slave: the settings of all sides, from the master. Runs in the split transport's slave
 * context: no I2C / OLED calls here, oled_task_user applies changes. */
static void oled_settings_receive(const oled_settings_t *all) {
    for (uint8_t side = 0; side < OLED_SIDES; side++) {
        oled_settings_t s;
        memcpy(&s, &all[side], sizeof(s));
        oled_settings_sanitize(&s);
        oled_settings_store(side, &s);   /* marks dirty + apply only on change */
    }
}

/* Delayed EEPROM write, from housekeeping_task_user / vialrgb_save_user. Dirty is
 * cleared before writing so a change that lands meanwhile is saved again later. */
static void oled_settings_flush(bool now) {
    if (!g_oled_settings_dirty) return;
    if (!now && timer_elapsed32(g_oled_settings_dirty_timer) < OLED_SETTINGS_SAVE_DELAY_MS) return;
    g_oled_settings_dirty = false;
    oled_settings_save();
}

/* Sub-ID 0x55 -- the core has already zero-filled the reply and written the magic
 * and version into args[0..1]. */
void vialrgb_get_oled_settings_user(uint8_t side, uint8_t *args) {
    if (side >= OLED_SIDES) {
        args[0] = 0;   /* no such screen */
        return;
    }
    args[2] = OLED_SETTINGS_CAPS;
    args[3] = OLED_B_COUNT;
    memcpy(args + 4, &g_oled_sides[side], sizeof(oled_settings_t));
}

void vialrgb_set_oled_settings_user(const uint8_t *args) {
    uint8_t side = args[1 + sizeof(oled_settings_t)];
    if (args[0] != VIALRGB_OLED_SETTINGS_VERSION || side >= OLED_SIDES) return;
    oled_settings_t s;
    memcpy(&s, args + 1, sizeof(s));
    oled_settings_sanitize(&s);
    oled_settings_store(side, &s);   /* no EEPROM write here */
}
