// SPDX-License-Identifier: GPL-2.0-or-later
/* The launch effect (wake-up animation) and the colour shift of the xcmkb effects, both chosen
 * in Vial (VIALRGB 0x57, layout in quantum/vialrgb.h). v5.13; was the Aurora block in keymap.c.
 *
 * It also saves the RGB effect (rgb_autosave()), in both halves.
 *
 * Shared by the xcmkb keymaps. This is part of keymap.c, not a module of its own: include it
 * once, after the keymap's EEPROM map and before housekeeping_task_user(). The keymap
 *   - defines EEPROM_XCMKB_LIGHTING_OFFSET: 6 free bytes (magic, launch effect, colour shift,
 *     and a second magic: the factory effect has been brought up to date);
 *   - calls aurora_init() in keyboard_post_init_user(), aurora_task() in housekeeping_task_user()
 *     and aurora_render() first thing in rgb_matrix_indicators_advanced_user();
 *   - in config.h: AURORA_WAKE_ENABLE, and AURORA_SYNC in SPLIT_TRANSACTION_IDS_USER;
 *   - in rules.mk: RGB_MATRIX_CUSTOM_KB = yes (rgb_matrix_kb.inc).
 *
 * A launch effect plays once, when the board is plugged in or the PC starts up, then hands over
 * to the user's own effect. It never touches the saved RGB mode or brightness, and it does not
 * play when RGB is switched off (the indicator callback it lives in does not run then).
 *
 * Timing is kept in each half's OWN timer (timer_read32), never sync_timer:
 *  - Plug-in: both halves get power at the same instant, so each simply runs the animation from
 *    its own power-on (start = 0). No message is needed, and a half that is slow to boot (the
 *    trackpad half) still lands on the right frame. So each half must know the chosen effect on
 *    its own: both keep it in their EEPROM.
 *  - PC start-up while already powered (a fresh USB enumeration: CONFIGURED reached from INIT;
 *    waking from sleep comes from SUSPEND and is ignored), or Preview in Vial: the master starts
 *    and sends the slave "ms elapsed since start" over AURORA_SYNC, re-sent until delivered. The
 *    slave converts that to its own clock in its main loop, so the clocks never have to agree.
 *  Some hosts reset the bus on wake instead of resuming; that counts as fresh. A PC start
 *  enumerates twice (BIOS, then the OS), and plug-in is followed by an enumeration;
 *  AURORA_REPLAY_GUARD_MS swallows those.
 * AURORA_SETTLE_MS keeps LEDs dark while the trackpad takes its power-up baseline (it shares the
 * rail with the LEDs), also with the launch effect Off. */
#pragma once

#if defined(AURORA_WAKE_ENABLE) && defined(RGB_MATRIX_ENABLE) && defined(VIALRGB_ENABLE)
#include "transactions.h"
#include "vialrgb.h"
#include <lib/lib8tion/lib8tion.h>
#if defined(DIGITIZER_ENABLE) && defined(XCMKB_RGB_EFFECTS)
#    include "digitizer.h"
#    define XCMKB_TOUCH_FEED   /* feeds the Touch effect */
#endif

/* Saved and sent to the host as numbers: never renumber, only add at the end. */
enum xcmkb_launch { LAUNCH_OFF, LAUNCH_AURORA, LAUNCH_SPARK, LAUNCH_POWER_UP, LAUNCH_COUNT };

#define XCMKB_LIGHTING_EEPROM_MAGIC 0x584Cu  /* 'X','L' */
#define XCMKB_FACTORY_EEPROM_MAGIC  0x5844u  /* 'X','D' */
#define XCMKB_LIGHTING_SAVE_DELAY_MS 1000    /* a slider sends many values: save the last one */
_Static_assert(EEPROM_XCMKB_LIGHTING_OFFSET + 6 <= WEAR_LEVELING_LOGICAL_SIZE,
               "the launch effect setting runs past the end of the EEPROM");

#define AURORA_SETTLE_MS        300
#define AURORA_TIDE_GAP_MS     1900    /* second tide starts this long after the first */
#define AURORA_SPEED_NUM         16    /* crest speed = 16/100 x-units per ms (~1.7 s across) */
#define AURORA_SPEED_DEN        100
#define AURORA_START_X          (-40)  /* crest starts just off the left edge */
#define AURORA_WASH_NEAR         30    /* behind the last crest: aurora fades out from here ... */
#define AURORA_WASH_FAR          60    /* ... and the user's effect shows from here */
#define AURORA_REPLAY_GUARD_MS 120000
#define AURORA_DARK_LUM          26    /* below this the LED is off */

extern volatile uint8_t xcmkb_fx_hue;            /* rgb_matrix_kb.inc */
void last_matrix_activity_trigger(void);         /* quantum/keyboard.c */

typedef enum { AURORA_IDLE, AURORA_PLAYING } aurora_state_t;
/* Both halves start playing at power-on (= plug-in), timed from their own boot. */
static aurora_state_t aurora_state      = AURORA_PLAYING;
static uint32_t       aurora_start      = 0;           /* local timer_read32() domain */
static uint32_t       aurora_last_play  = 0;           /* master: replay guard */
static bool           aurora_send_play  = false;       /* master: "play" not yet delivered */
static bool           aurora_send_cfg   = true;        /* master: settings not yet delivered */
static uint32_t       aurora_send_at    = 0;
static volatile bool  aurora_usb_fresh  = false;       /* set from the USB ISR */

static uint8_t        launch_effect     = LAUNCH_AURORA;
static bool           rgb_tell_save     = true;        /* master: slave has yet to save the effect */
static bool           rgb_dirty         = false;       /* slave: save the effect ... */
static uint32_t       rgb_dirty_at      = 0;           /* ... this long after */
static bool           lighting_dirty    = false;       /* changed, not yet in EEPROM */
static uint32_t       lighting_dirty_at = 0;

/* AURORA_SYNC. v5.12 sent only `elapsed`, which meant "play". */
typedef struct __attribute__((packed)) {
    uint32_t elapsed;
    uint8_t  launch;
    uint8_t  hue;
    uint8_t  play;
    uint8_t  save_rgb;   /* keep the RGB effect you are showing (0 from older firmware) */
} aurora_msg_t;
static volatile bool aurora_rx = false;                /* slave: set from the RPC handler */
static aurora_msg_t  aurora_rx_msg;

#ifdef XCMKB_TOUCH_FEED
/* ---- the trackpad position for the Touch effect ----
 * The half with the trackpad reads it itself, and the master always has it (SPLIT_DIGITIZER).
 * So only with the cable in the trackpad half is there a half that needs telling: the master
 * sends it this, also over AURORA_SYNC (told apart by its length). */
extern volatile uint8_t xcmkb_touch_x, xcmkb_touch_y;   /* rgb_matrix_kb.inc */
extern volatile bool    xcmkb_touch_down;
void last_pointing_device_activity_trigger(void);       /* quantum/keyboard.c */

typedef struct __attribute__((packed)) {
    uint8_t x, y, down;
} touch_msg_t;
static volatile bool touch_rx = false;                  /* slave: set from the RPC handler */

#    define TOUCH_READ_MS    10
#    define TOUCH_SEND_MS    20
#    define TOUCH_REPEAT_MS 200    /* sent this often while the finger rests ... */
#    define TOUCH_EXPIRE_MS 600    /* ... and without it the slave takes the finger as lifted */
#    define TOUCH_MOVE        6    /* LED units: a move this long keeps the lights awake */

static void touch_task(uint32_t now) {
    static uint32_t    read_at = 0, sent_at = 0, rx_at = 0;
    static uint8_t     seen_x = 0, seen_y = 0;
    static touch_msg_t sent   = {0};
    if (!rgb_matrix_is_enabled() || rgb_matrix_get_mode() != RGB_MATRIX_CUSTOM_XCMKB_TOUCH) {
        xcmkb_touch_down = false;
        return;
    }
#    if defined(DIGITIZER_LEFT)
    const bool pad_here = is_keyboard_left();
#    elif defined(DIGITIZER_RIGHT)
    const bool pad_here = !is_keyboard_left();
#    else
    const bool pad_here = is_keyboard_master();
#    endif
    if (!pad_here && !is_keyboard_master()) {
        if (touch_rx) {
            touch_rx = false;
            rx_at    = now;
        }
        if (TIMER_DIFF_32(now, rx_at) >= TOUCH_EXPIRE_MS) xcmkb_touch_down = false;
        return;
    }

    if (TIMER_DIFF_32(now, read_at) < TOUCH_READ_MS) return;
    read_at = now;
    digitizer_t state = digitizer_get_state();
    touch_msg_t msg   = {.x = xcmkb_touch_x, .y = xcmkb_touch_y, .down = 0};
    for (uint8_t i = 0; i < DIGITIZER_CONTACT_COUNT; i++) {
        if (state.contacts[i].type != FINGER || !state.contacts[i].tip) continue;
        uint32_t x = (uint32_t)state.contacts[i].x * 224 / DIGITIZER_RESOLUTION_X;
        uint32_t y = (uint32_t)state.contacts[i].y * 64 / DIGITIZER_RESOLUTION_Y;
        msg = (touch_msg_t){.x = x > 224 ? 224 : x, .y = y > 64 ? 64 : y, .down = 1};
        break;
    }
    xcmkb_touch_x    = msg.x;
    xcmkb_touch_y    = msg.y;
    xcmkb_touch_down = msg.down;
    if (!is_keyboard_master()) return;

    /* Windows' own trackpad mode does not count as activity, so the lights would go to sleep
     * under the finger. Only a moving finger counts: a phantom contact stays where it is. */
    if (msg.down) {
        int16_t dx = (int16_t)msg.x - seen_x, dy = (int16_t)msg.y - seen_y;
        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) >= TOUCH_MOVE) {
            seen_x = msg.x;
            seen_y = msg.y;
            last_pointing_device_activity_trigger();
        }
    }
    if (pad_here && ((memcmp(&msg, &sent, sizeof(msg)) != 0 && TIMER_DIFF_32(now, sent_at) >= TOUCH_SEND_MS) ||
                     (msg.down && TIMER_DIFF_32(now, sent_at) >= TOUCH_REPEAT_MS))) {
        sent_at = now;
        if (transaction_rpc_exec(AURORA_SYNC, sizeof(msg), &msg, 0, NULL)) sent = msg;
    }
}
#endif

/* How long each launch effect takes, settle time included */
static uint32_t aurora_total_ms(void) {
    switch (launch_effect) {
        case LAUNCH_AURORA:   return 4500;
        case LAUNCH_SPARK:    return 1700;
        case LAUNCH_POWER_UP: return 2200;
        default:              return AURORA_SETTLE_MS;
    }
}

/* Runs in the USB event ISR: flags only. */
void notify_usb_device_state_change_user(struct usb_device_state s) {
    static usb_configure_state_t prev = USB_DEVICE_STATE_NO_INIT;
    if (s.configure_state == USB_DEVICE_STATE_CONFIGURED && prev != USB_DEVICE_STATE_SUSPEND) {
        aurora_usb_fresh = true;
    }
    prev = s.configure_state;
}

/* Slave, in the split transport: store only; aurora_task() does the rest. */
static void aurora_sync_handler(uint8_t in_buflen, const void *in_data, uint8_t out_buflen, void *out_data) {
#ifdef XCMKB_TOUCH_FEED
    if (in_buflen == sizeof(touch_msg_t)) {
        const touch_msg_t *msg = in_data;
        xcmkb_touch_x    = msg->x;
        xcmkb_touch_y    = msg->y;
        xcmkb_touch_down = msg->down != 0;
        touch_rx         = true;
        return;
    }
#endif
    if (in_buflen == sizeof(aurora_msg_t)) {
        memcpy(&aurora_rx_msg, in_data, sizeof(aurora_rx_msg));
    } else if (in_buflen == sizeof(uint32_t)) {        /* the other half still runs v5.12 */
        memcpy(&aurora_rx_msg.elapsed, in_data, sizeof(uint32_t));
        aurora_rx_msg.launch = launch_effect;
        aurora_rx_msg.hue    = xcmkb_fx_hue;
        aurora_rx_msg.play   = 1;
        aurora_rx_msg.save_rgb = 0;
    } else {
        return;
    }
    aurora_rx = true;
}

/* Takes new settings; saved to EEPROM a little later, by aurora_task(). */
static void lighting_set(uint8_t launch, uint8_t hue) {
    if (launch >= LAUNCH_COUNT) launch = LAUNCH_AURORA;
    if (launch == launch_effect && hue == xcmkb_fx_hue) return;
    launch_effect     = launch;
    xcmkb_fx_hue      = hue;
    lighting_dirty    = true;
    lighting_dirty_at = timer_read32();
}

static void aurora_init(void) {
    transaction_register_rpc(AURORA_SYNC, aurora_sync_handler);
    if (eeprom_read_word((const uint16_t *)EEPROM_XCMKB_LIGHTING_OFFSET) == XCMKB_LIGHTING_EEPROM_MAGIC) {
        uint8_t launch = eeprom_read_byte((const uint8_t *)(EEPROM_XCMKB_LIGHTING_OFFSET + 2));
        launch_effect  = launch < LAUNCH_COUNT ? launch : LAUNCH_AURORA;
        xcmkb_fx_hue   = eeprom_read_byte((const uint8_t *)(EEPROM_XCMKB_LIGHTING_OFFSET + 3));
    }
    /* Once, on the first start of v5.13: a board still on the old factory effect (the rainbow)
     * gets the new one. RGB_MATRIX_DEFAULT_MODE alone does not do it, because the rainbow is
     * stored in the EEPROM from the day the board was made, and an update keeps that. Any other
     * effect was the client's choice and stays. Each half does this to its own EEPROM. */
    if (eeprom_read_word((const uint16_t *)(EEPROM_XCMKB_LIGHTING_OFFSET + 4)) != XCMKB_FACTORY_EEPROM_MAGIC) {
#ifdef ENABLE_RGB_MATRIX_CYCLE_LEFT_RIGHT
        if (rgb_matrix_config.mode == RGB_MATRIX_CYCLE_LEFT_RIGHT) {
            rgb_matrix_config.mode = RGB_MATRIX_DEFAULT_MODE;
            eeconfig_force_flush_rgb_matrix();
        }
#endif
        eeprom_update_word((uint16_t *)(EEPROM_XCMKB_LIGHTING_OFFSET + 4), XCMKB_FACTORY_EEPROM_MAGIC);
    }
}

/* Saves the RGB effect, its speed, colour and brightness by themselves. Vial does it only on
 * Save, and only in the half that has the cable: the other half then started with its own old
 * effect when the cable moved over. The master watches for a change, saves it once it has
 * settled, and tells the slave (which already shows the same) to do so too; it also tells it
 * once after power-on. */
#define RGB_AUTOSAVE_MS 2000

static void rgb_autosave(uint32_t now) {
    if (!is_keyboard_master()) {
        if (rgb_dirty && TIMER_DIFF_32(now, rgb_dirty_at) >= RGB_AUTOSAVE_MS) {
            rgb_dirty = false;
            eeconfig_force_flush_rgb_matrix();
        }
        return;
    }
    static rgb_config_t seen;
    static bool         started = false, changed = false;
    static uint32_t     changed_at = 0;
    if (!started) {
        seen    = rgb_matrix_config;      /* as loaded from EEPROM */
        started = true;
    } else if (seen.raw != rgb_matrix_config.raw) {
        seen       = rgb_matrix_config;
        changed    = true;
        changed_at = now;
    }
    if (!changed || TIMER_DIFF_32(now, changed_at) < RGB_AUTOSAVE_MS) return;
    changed = false;
#ifdef RGB_MATRIX_EFFECT_VIALRGB_DIRECT
    /* A program on the PC is driving the lights: saved, they would be dark after a replug. */
    if (seen.mode == RGB_MATRIX_VIALRGB_DIRECT) return;
#endif
    eeconfig_force_flush_rgb_matrix();
    rgb_tell_save   = true;
    aurora_send_cfg = true;
}

static void aurora_play(uint32_t start) {
    aurora_start = start;
    aurora_state = launch_effect == LAUNCH_OFF ? AURORA_IDLE : AURORA_PLAYING;
}

/* Master: play now, on both halves. `now` must not be later than the caller's own idea of the
 * time, or "elapsed" comes out negative. */
static void aurora_play_both(uint32_t now) {
    aurora_play(now);
    aurora_last_play = aurora_start;
    aurora_send_play = true;
    aurora_send_at   = aurora_start - 1000;   /* send on this pass */
}

static void aurora_task(void) {
    uint32_t now = timer_read32();
#ifdef XCMKB_TOUCH_FEED
    touch_task(now);
#endif
    rgb_autosave(now);
    if (is_keyboard_master()) {
        if (aurora_usb_fresh) {
            aurora_usb_fresh = false;
            /* the power-up run counts as a play at t = 0 */
            if (TIMER_DIFF_32(now, aurora_last_play) >= AURORA_REPLAY_GUARD_MS) aurora_play_both(now);
        }
        /* Tell the slave: "play" is retried every 50 ms, settings alone every 500 ms. */
        if ((aurora_send_play || aurora_send_cfg) &&
                TIMER_DIFF_32(now, aurora_send_at) >= (aurora_send_play ? 50 : 500)) {
            aurora_send_at   = now;
            uint32_t elapsed = TIMER_DIFF_32(now, aurora_start);
            if (elapsed >= aurora_total_ms()) aurora_send_play = false;   /* too late to join in */
            aurora_msg_t msg = {.elapsed = elapsed, .launch = launch_effect, .hue = xcmkb_fx_hue,
                                .play = aurora_send_play && launch_effect != LAUNCH_OFF,
                                .save_rgb = rgb_tell_save};
            if (transaction_rpc_exec(AURORA_SYNC, sizeof(msg), &msg, 0, NULL)) {
                aurora_send_play = false;
                aurora_send_cfg  = false;
                rgb_tell_save    = false;
            }
        }
    } else if (aurora_rx) {
        aurora_rx = false;
        lighting_set(aurora_rx_msg.launch, aurora_rx_msg.hue);
        if (aurora_rx_msg.play) aurora_play(now - aurora_rx_msg.elapsed);
        if (aurora_rx_msg.save_rgb) {
            rgb_dirty    = true;
            rgb_dirty_at = now;
        }
    }
    if (aurora_state == AURORA_PLAYING && TIMER_DIFF_32(now, aurora_start) >= aurora_total_ms()) {
        aurora_state = AURORA_IDLE;
    }
    if (lighting_dirty && TIMER_DIFF_32(now, lighting_dirty_at) >= XCMKB_LIGHTING_SAVE_DELAY_MS) {
        lighting_dirty = false;
        eeprom_update_word((uint16_t *)EEPROM_XCMKB_LIGHTING_OFFSET, XCMKB_LIGHTING_EEPROM_MAGIC);
        eeprom_update_byte((uint8_t *)(EEPROM_XCMKB_LIGHTING_OFFSET + 2), launch_effect);
        eeprom_update_byte((uint8_t *)(EEPROM_XCMKB_LIGHTING_OFFSET + 3), xcmkb_fx_hue);
    }
}

/* ---- Vial (VIALRGB 0x57), master only ---- */

void vialrgb_get_xcmkb_lighting_user(uint8_t *args) {
    args[0] = VIALRGB_XCMKB_LIGHTING_MAGIC;
    args[1] = VIALRGB_XCMKB_LIGHTING_VERSION;
    args[2] = launch_effect;
    args[3] = (1u << LAUNCH_COUNT) - 1;
    args[4] = xcmkb_fx_hue;
}

void vialrgb_set_xcmkb_lighting_user(const uint8_t *args) {
    if (args[0] != VIALRGB_XCMKB_LIGHTING_VERSION || args[1] >= LAUNCH_COUNT) return;
    lighting_set(args[1], args[2]);
    if (aurora_send_cfg == false) aurora_send_at = timer_read32() - 500;   /* send soon */
    aurora_send_cfg = true;
    if (args[3] & 1) {                        /* Preview */
        last_matrix_activity_trigger();       /* the lights may be asleep */
        aurora_play_both(timer_read32());
    }
}

/* ---- drawing ---- */

/* Crest front, 255 * exp(-(d/16)^2) for d = 0..40 x-units ahead of the crest. */
static const uint8_t aurora_front[41] = {
    255, 254, 251, 246, 240, 231, 222, 211, 199, 186, 173, 159, 145, 132, 119, 106, 94, 82, 72, 62,
    53, 46, 38, 32, 27, 22, 18, 15, 12, 10, 8, 6, 5, 4, 3, 2, 2, 1, 1, 1, 0,
};

/* 255 at n = 0, halving every `half` */
static uint8_t launch_decay(uint16_t n, uint8_t half) {
    uint16_t q = n / half;
    uint8_t  r = n % half;
    if (q >= 8) return 0;
    uint8_t hi = 255 >> q, lo = 255 >> (q + 1);
    return hi - (uint8_t)((uint16_t)(hi - lo) * r / half);
}

/* Brightness vs distance d from a crest (d > 0 = ahead): sharp front, long tail
 * behind that halves every 48 units (~exp(d/70)). */
static uint8_t aurora_profile(int16_t d) {
    if (d >= 0) return d > 40 ? 0 : aurora_front[d];
    return launch_decay((uint16_t)(-d), 48);
}

/* Aurora tide: two broad tides roll left -> right across both halves (sharp bright crest, long
 * tail that fades through teal to deep indigo, dark ahead of it), and the second one brings the
 * user's own effect in behind it. `ms` counts from the end of the settle time. */
static void launch_draw_aurora(uint8_t led_min, uint8_t led_max, uint32_t ms, uint8_t bright) {
    /* Crest positions of the two tides (x-units); the second is the last. */
    int32_t c1 = AURORA_START_X + (int32_t)ms * AURORA_SPEED_NUM / AURORA_SPEED_DEN;
    int32_t c2 = ms >= AURORA_TIDE_GAP_MS
               ? AURORA_START_X + (int32_t)(ms - AURORA_TIDE_GAP_MS) * AURORA_SPEED_NUM / AURORA_SPEED_DEN
               : INT16_MIN;

    for (uint8_t led = led_min; led < led_max; led++) {
        bool    under = g_led_config.flags[led] & LED_FLAG_UNDERGLOW;
        /* slight diagonal: lower rows (thumbs) trail the top a little */
        int16_t xs = (int16_t)g_led_config.point[led].x + ((int16_t)g_led_config.point[led].y - 32) * 45 / 128;

        int32_t d1  = xs - c1;
        uint8_t lum = (d1 > -400 && d1 < 400) ? aurora_profile((int16_t)d1) : 0;
        uint8_t a   = 255;
        if (c2 != INT16_MIN) {
            int32_t d2 = xs - c2;
            if (d2 <= -AURORA_WASH_FAR) continue;    /* washed in: leave the user's effect */
            uint8_t l2 = d2 < 400 ? aurora_profile((int16_t)d2) : 0;
            if (l2 > lum) lum = l2;
            if (d2 < -AURORA_WASH_NEAR) {
                a = (uint8_t)((d2 + AURORA_WASH_FAR) * 255 / (AURORA_WASH_FAR - AURORA_WASH_NEAR));
            }
        }

        if (lum < AURORA_DARK_LUM) {
            rgb_matrix_set_color(led, 0, 0, 0);
            continue;
        }
        /* brightness -> colour: crest aqua-cyan going white, tail deep indigo */
        uint8_t k = (uint8_t)((uint16_t)(lum - AURORA_DARK_LUM) * 255 / (255 - AURORA_DARK_LUM));
        uint8_t h = 172 - (uint8_t)((uint16_t)k * 52 / 255) + (under ? 8 : 0);   /* 172 .. 120 */
        uint8_t s = k > 209 ? 255 - (uint8_t)((uint16_t)(k - 209) * 140 / 46) : 255;
        uint8_t v = AURORA_DARK_LUM + (uint8_t)((uint16_t)k * (255 - AURORA_DARK_LUM) / 255);
        if (under) v = scale8(v, 192);
        v = scale8(scale8(v, bright), a);
        RGB rgb = hsv_to_rgb((HSV){h, s, v});
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
    }
}

/* Spark: a warm flash runs outward from the gap between the halves; the user's effect follows. */
static void launch_draw_spark(uint8_t led_min, uint8_t led_max, uint32_t ms, uint8_t bright) {
    int16_t front = (int16_t)(ms * 106 / 1000);
    for (uint8_t led = led_min; led < led_max; led++) {
        int16_t d = (int16_t)g_led_config.point[led].x - 112;
        int16_t k = front - (d < 0 ? -d : d);        /* > 0: the flash has passed */
        if (k >= 28) continue;                       /* leave the user's effect */
        if (k < -7) {
            rgb_matrix_set_color(led, 0, 0, 0);
            continue;
        }
        uint8_t v = k < 0 ? (uint8_t)((k + 7) * 255 / 7) : launch_decay(k, 11);
        /* gold, whiter the brighter it is */
        uint8_t g = 115 + scale8(127, v), b = 20 + scale8(184, v);
        v = scale8(v, bright);
        rgb_matrix_set_color(led, v, scale8(g, v), scale8(b, v));
    }
}

/* Power Up: the rows light from bottom to top, then change to the user's effect in that order. */
static void launch_draw_power_up(uint8_t led_min, uint8_t led_max, uint32_t ms, uint8_t bright) {
    for (uint8_t led = led_min; led < led_max; led++) {
        uint8_t  y      = g_led_config.point[led].y;
        uint16_t h      = y < 64 ? 64 - y : 0;       /* height above the thumb keys */
        uint32_t on     = h * 1100u / 64;            /* ms: this LED lights, */
        uint32_t reveal = 1300u + h * 8;             /* and changes to the user's effect */
        if (ms >= reveal) continue;
        if (ms < on) {
            rgb_matrix_set_color(led, 0, 0, 0);
            continue;
        }
        uint8_t v = 102 + scale8(153, launch_decay((uint16_t)(ms - on), 150));
        if (reveal - ms < 250) v = (uint16_t)v * (reveal - ms) / 250;
        v = scale8(v, bright);
        rgb_matrix_set_color(led, scale8(38, v), scale8(191, v), v);
    }
}

/* Draws this half's LEDs. Returns true while the launch effect owns the frame. */
static bool aurora_render(uint8_t led_min, uint8_t led_max) {
    if (aurora_state == AURORA_IDLE) return false;
    uint32_t t = TIMER_DIFF_32(timer_read32(), aurora_start);
    if (t >= aurora_total_ms()) return false;
    if (t < AURORA_SETTLE_MS) {
        for (uint8_t led = led_min; led < led_max; led++) rgb_matrix_set_color(led, 0, 0, 0);
        return true;
    }

    /* Follow the user's brightness, but never so dim the show is lost. */
    uint8_t bright = rgb_matrix_get_val();
    if (bright < RGB_MATRIX_MAXIMUM_BRIGHTNESS / 2) bright = RGB_MATRIX_MAXIMUM_BRIGHTNESS / 2;

    switch (launch_effect) {
        case LAUNCH_AURORA:   launch_draw_aurora(led_min, led_max, t - AURORA_SETTLE_MS, bright); return true;
        case LAUNCH_SPARK:    launch_draw_spark(led_min, led_max, t - AURORA_SETTLE_MS, bright); return true;
        case LAUNCH_POWER_UP: launch_draw_power_up(led_min, led_max, t - AURORA_SETTLE_MS, bright); return true;
        default:              return false;
    }
}
#else
static inline void aurora_init(void) {}
static inline void aurora_task(void) {}
static inline bool aurora_render(uint8_t led_min, uint8_t led_max) { return false; }
#endif
