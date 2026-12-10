// SPDX-License-Identifier: GPL-2.0-or-later
/* What the OLED shows, drawn with the settings in xcmkb_oled_settings.h.
 *
 * Shared by the xcmkb keymaps. This is part of keymap.c, not a module of its own: include it
 * once, inside #ifdef OLED_ENABLE, after oled_data.h (the big layer digits) and after the
 * keymap's trackpad state (user_config, trackpad_enabled, scroll_speed, sniper_*),
 * g_oled_config, g_tp_info_data and g_sleep_timeout. It defines oled_init_user() and
 * oled_task_user(). The keymap's rules.mk adds quantum/oled_picture.c. */
#pragma once

#include "oled_picture.h"

// Gesture bitmaps (32x11px each, stored as 64 bytes per bitmap)
static const char PROGMEM gesture_2finger[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xe0, 0xf8, 0xfe, 0xf8, 0xe0, 0x80, 0x0c,
    0x34, 0x44, 0x84, 0x04, 0x84, 0x44, 0x34, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x00, 0x00, 0x01, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const char PROGMEM gesture_3finger[] = {
    0x00, 0x00, 0x00, 0x00, 0x80, 0xe0, 0xf8, 0xfe, 0xf8, 0xe0, 0x80, 0x0c, 0x34, 0x44, 0x84, 0x04,
    0x84, 0x44, 0x34, 0x0c, 0x80, 0xe0, 0xf8, 0xfe, 0xf8, 0xe0, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x01, 0x02,
    0x01, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00
};

static const char PROGMEM gesture_default[] = {
    0x00, 0x20, 0x20, 0x70, 0xf8, 0xfc, 0xfe, 0x00, 0x00, 0x80, 0xe0, 0xf8, 0xfe, 0xf8, 0xe0, 0x84,
    0x0c, 0x3c, 0xfc, 0xfc, 0xfc, 0x3c, 0x0c, 0x04, 0x00, 0xfe, 0xfc, 0xf8, 0x70, 0x20, 0x20, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const char PROGMEM gesture_scroll[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xe0, 0xf8, 0xfe, 0xf8, 0xe0, 0x80, 0x04,
    0x0c, 0x3c, 0xfc, 0xfc, 0xfc, 0x3c, 0x0c, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const char gesture_blank[64] PROGMEM = {0};

__attribute__((unused)) static const char* get_trackpad_gesture_bitmap(uint8_t layer) {
    if (user_config.scroll_layers & (1 << layer)) return gesture_scroll;
    if (user_config.swipe2_layers & (1 << layer)) return gesture_2finger;
    if (user_config.swipe3_layers & (1 << layer)) return gesture_3finger;
    return gesture_default;
}
__attribute__((unused)) static const char* get_trackpad_gesture_bitmap_by_mode(uint8_t mode) {
    switch (mode) {
        case 1: return gesture_scroll;
        case 2: return gesture_2finger;
        case 3: return gesture_3finger;
        default: return gesture_default;
    }
}

// Large layer number display
static void display_large_layer_number(uint8_t row, uint8_t layer) {
    const uint8_t* bitmap = NULL;
    switch (layer) {
        case 0: bitmap = digit_0; break;
        case 1: bitmap = digit_1; break;
        case 2: bitmap = digit_2; break;
        case 3: bitmap = digit_3; break;
        case 4: bitmap = digit_4; break;
        case 5: bitmap = digit_5; break;
        case 6: bitmap = digit_6; break;
        case 7: bitmap = digit_7; break;
        case 8: bitmap = digit_8; break;
        case 9: bitmap = digit_9; break;
        default: bitmap = digit_0; break;
    }
    if (bitmap) {
        oled_set_cursor(0, row);
        oled_write_raw_P((const char*)bitmap, 128);
    }
}

/* v5.12: WPM, 3 rows: label, 3-digit number, then a framed bar that fills with WPM
 * (full at OLED_WPM_BAR_MAX). */
static void display_wpm(uint8_t top) {
    uint8_t wpm = get_current_wpm();
    oled_set_cursor(0, top);
    oled_write_P(PSTR(" WPM "), false);
    oled_set_cursor(0, top + 1);
    char s[6];
    snprintf(s, sizeof(s), " %3u ", (unsigned)wpm);
    oled_write(s, false);

    /* 32 x 8 px: 1 px frame, 1 px gap, 28 x 4 px fill area (x 2..29). */
    uint8_t fill = (uint8_t)(((uint16_t)(wpm > OLED_WPM_BAR_MAX ? OLED_WPM_BAR_MAX : wpm) * 28u) / OLED_WPM_BAR_MAX);
    char bar[32];
    for (uint8_t x = 0; x < 32; x++) {
        bool edge = (x == 0 || x == 31);
        bool on   = (x >= 2 && x < 2 + fill);
        bar[x]    = (char)(edge ? 0xFF : (0x81 | (on ? 0x3C : 0x00)));
    }
    oled_set_cursor(0, top + 2);
    oled_write_raw(bar, sizeof(bar));
}

/* v5.12: the picture or animation uploaded with Vial (quantum/oled_picture.c), in the
 * first `rows` rows from `top`. Blank while there is none. */
static void display_picture(uint8_t top, uint8_t rows) {
    static uint16_t frame       = 0;
    static uint32_t frame_timer = 0;
    uint16_t frames = oled_picture_frames(oled_this_side());
    uint8_t  stored = frames ? oled_picture_rows(oled_this_side()) : 0;
    if (timer_elapsed32(frame_timer) >= (uint32_t)g_oled_settings.pic_frame_10ms * 10u) {
        frame_timer = timer_read32();
        frame++;
    }
    if (frame >= frames) frame = 0;
    if (stored > rows) stored = rows;
    if (stored) {
        oled_set_cursor(0, top);
        oled_write_raw_P((const char *)oled_picture_frame(oled_this_side(), frame), (uint16_t)stored * OLED_PICTURE_ROW_BYTES);
    }
    for (uint8_t r = stored; r < rows; r++) {
        oled_set_cursor(0, top + r);
        oled_write_raw_P(gesture_blank, OLED_PICTURE_ROW_BYTES);
    }
}

// Determine if we are in PTP mode (Windows/Linux sends PTP feature report)
static bool is_ptp_mode(void) {
    return !digitizer_send_mouse_reports;
}

/* v5.12: text in a 5-character row, padded with spaces or cut to fit. Written in one
 * go (not blanked first), so an unchanged row causes no I2C traffic. */
static void oled_put_row(uint8_t row, const char *text) {
    oled_set_cursor(0, row);
    for (uint8_t i = 0; i < 5; i++) {
        oled_write_char(*text ? *text : ' ', false);
        if (*text) text++;
    }
}

/* row: first row of each block, or OLED_ROW_HIDDEN */
static void print_status_narrow(const uint8_t *row) {
    uint8_t current_layer = get_highest_layer(layer_state);
    bool    is_slave      = !is_keyboard_master();

    /* Compute display values: live on master, synced on slave via auto-sync */
    uint8_t d_os         = is_slave ? g_tp_info_data.os_variant    : (uint8_t)detected_host_os();
    bool    d_ptp        = is_slave ? g_tp_info_data.ptp_mode       : is_ptp_mode();
    bool    d_trackpad   = is_slave ? g_tp_info_data.trackpad_on    : trackpad_enabled;
    uint8_t d_gesture    = is_slave ? g_tp_info_data.gesture_mode   :
                           (user_config.scroll_layers & (1 << current_layer)) ? 1 :
                           (user_config.swipe2_layers & (1 << current_layer)) ? 2 :
                           (user_config.swipe3_layers & (1 << current_layer)) ? 3 : 0;
    uint8_t d_dpi        = is_slave ? g_tp_info_data.dpi            : (uint8_t)digitizer_get_mouse_scale();
    uint8_t d_sniper_dpi = is_slave ? g_tp_info_data.sniper_dpi     : (uint8_t)digitizer_get_sniper_scale();
    uint8_t d_scroll     = is_slave ? g_tp_info_data.scroll_spd     : (uint8_t)scroll_speed;
    bool    d_sniper     = is_slave ? g_tp_info_data.sniper_active  : sniper_mode_active;
    bool    d_learn      = is_slave ? false : sniper_learning_mode;  // transient, not synced
    bool    d_info       = is_slave ? false : sniper_info_mode;      // transient, not synced
    bool    d_os_enabled = is_slave ? g_tp_info_data.os_detect_enabled : os_detection_enabled;

    /* Short trackpad screens (LEARN, sniper info): fixed on rows 6-9, over whatever
     * block is there. The screen is cleared when one comes or goes. */
    bool        learn       = d_learn && d_trackpad && !d_ptp;
    bool        transient   = learn || d_info;
    static bool was_transient = false;
    if (transient != was_transient) {
        was_transient = transient;
        oled_clear();
    }
#define OLED_BLOCK_SHOWN(b) (row[b] != OLED_ROW_HIDDEN && (!transient || row[b] > 9 || row[b] + oled_block_height(&g_oled_settings, b) <= 6))

    /* Keyboard name (default "SOFLE") */
    if (OLED_BLOCK_SHOWN(OLED_B_NAME)) oled_put_row(row[OLED_B_NAME], g_oled_config.row1);

    /* OS. Blank when there is none to show (OS detection off / not yet detected) */
    if (OLED_BLOCK_SHOWN(OLED_B_OS)) {
        const char *os = "";
        if (is_slave && !g_slave_sync_valid) {
            os = "SYNC ";   /* the slave is still waiting for its first sync */
        } else if (d_os_enabled) {
            switch ((os_variant_t)d_os) {
                case OS_MACOS:
                case OS_IOS:     os = " MAC "; break;
                case OS_WINDOWS: os = " WIN "; break;
                case OS_LINUX:   os = " LNX "; break;
                default: break;
            }
        }
        oled_put_row(row[OLED_B_OS], os);
    }

    /* Num Lock (synced automatically by QMK split) */
    if (OLED_BLOCK_SHOWN(OLED_B_NUMLK)) {
        oled_put_row(row[OLED_B_NUMLK], host_keyboard_led_state().num_lock ? "NUMLK" : "");
    }

    /* Caps Lock (same) */
    if (OLED_BLOCK_SHOWN(OLED_B_CAPS)) {
        oled_put_row(row[OLED_B_CAPS], host_keyboard_led_state().caps_lock ? "CAPS" : "");
    }

    /* Gesture bitmap, 2 rows: mouse mode only */
    if (OLED_BLOCK_SHOWN(OLED_B_GESTURE)) {
        oled_set_cursor(0, row[OLED_B_GESTURE]);
        oled_write_raw_P((!d_ptp && d_trackpad && !transient)
                             ? get_trackpad_gesture_bitmap_by_mode(d_gesture) : gesture_blank, 64);
    }

    /* Trackpad mode */
    if (OLED_BLOCK_SHOWN(OLED_B_MODE)) {
        const char *mode = "";
        if (d_ptp) {
            mode = " PTP ";
        } else if (!d_trackpad) {
            mode = "NO TP";   /* trackpad switched off */
        } else {
            switch (d_gesture) {
                case 1:  mode = "SCROL"; break;
                case 2:  mode = "2SWPE"; break;
                case 3:  mode = "3SWPE"; break;
                default: mode = "CURSR"; break;
            }
        }
        oled_put_row(row[OLED_B_MODE], mode);
    }

    /* Pointer and scroll speed: mouse mode only */
    char speed_str[8];
    if (OLED_BLOCK_SHOWN(OLED_B_DPI)) {
        speed_str[0] = 0;
        if (!d_ptp && d_trackpad) {
            snprintf(speed_str, sizeof(speed_str), d_sniper ? "SNP%d" : "DPI%d", d_sniper ? d_sniper_dpi : d_dpi);
        }
        oled_put_row(row[OLED_B_DPI], speed_str);
    }
    if (OLED_BLOCK_SHOWN(OLED_B_SCR)) {
        speed_str[0] = 0;
        if (!d_ptp && d_trackpad) {
            snprintf(speed_str, sizeof(speed_str), "SCR%d", d_scroll);
        }
        oled_put_row(row[OLED_B_SCR], speed_str);
    }

    /* Layer name */
    if (OLED_BLOCK_SHOWN(OLED_B_LAYER)) {
        oled_put_row(row[OLED_B_LAYER], g_oled_config.layer_names[current_layer < 10 ? current_layer : 0]);
    }

    if (OLED_BLOCK_SHOWN(OLED_B_DIGIT)) display_large_layer_number(row[OLED_B_DIGIT], current_layer);
    if (OLED_BLOCK_SHOWN(OLED_B_WPM)) display_wpm(row[OLED_B_WPM]);
    if (OLED_BLOCK_SHOWN(OLED_B_PICTURE)) display_picture(row[OLED_B_PICTURE], g_oled_settings.pic_rows);
#undef OLED_BLOCK_SHOWN

    if (d_info) {   /* sniper info (master only -- not synced) */
        oled_put_row(6, "SNIPE");
        oled_put_row(7, "MODS:");
        char mod_str[17] = "";   /* up to 8 modifiers x 2 characters */
        if (sniper_modifier_mask == 0) strcat(mod_str, "NONE");
        if (sniper_modifier_mask & MOD_BIT(KC_LCTL)) strcat(mod_str, "LC");
        if (sniper_modifier_mask & MOD_BIT(KC_LSFT)) strcat(mod_str, "LS");
        if (sniper_modifier_mask & MOD_BIT(KC_LALT)) strcat(mod_str, "LA");
        if (sniper_modifier_mask & MOD_BIT(KC_LGUI)) strcat(mod_str, "LG");
        if (sniper_modifier_mask & MOD_BIT(KC_RCTL)) strcat(mod_str, "RC");
        if (sniper_modifier_mask & MOD_BIT(KC_RSFT)) strcat(mod_str, "RS");
        if (sniper_modifier_mask & MOD_BIT(KC_RALT)) strcat(mod_str, "RA");
        if (sniper_modifier_mask & MOD_BIT(KC_RGUI)) strcat(mod_str, "RG");
        oled_put_row(8, mod_str);
        oled_put_row(9, strlen(mod_str) > 5 ? mod_str + 5 : "");
    } else if (learn) {
        oled_put_row(6, "LEARN");
        oled_put_row(7, "SNIPE");
        oled_put_row(8, "HOLD");
        oled_put_row(9, "MODS");
    }
}

#ifdef OLED_SPACESHIP
/* The spaceship flies faster as you type. Drawn sideways: 128 x 32. */
static unsigned int animation_state = 0;

static void render_space(void) {
    char wpm = get_current_wpm();
    uint8_t render_row[128];
    int i;

    oled_set_cursor(0,0);
    for(i=0; i<wpm/4; i++) render_row[i] = pgm_read_byte(space_row_1+i+animation_state);
    for(i=wpm/4; i<128; i++) render_row[i] = (pgm_read_byte(space_row_1+i+animation_state) & pgm_read_byte(mask_row_1+i-wpm/4)) | pgm_read_byte(ship_row_1+i-wpm/4);
    oled_write_raw((const char*)render_row, 128);

    oled_set_cursor(0,1);
    for(i=0; i<wpm/4; i++) render_row[i] = pgm_read_byte(space_row_2+i+animation_state);
    for(i=wpm/4; i<128; i++) render_row[i] = (pgm_read_byte(space_row_2+i+animation_state) & pgm_read_byte(mask_row_2+i-wpm/4)) | pgm_read_byte(ship_row_2+i-wpm/4);
    oled_write_raw((const char*)render_row, 128);

    oled_set_cursor(0,2);
    for(i=0; i<wpm/4; i++) render_row[i] = pgm_read_byte(space_row_3+i+animation_state);
    for(i=wpm/4; i<128; i++) render_row[i] = (pgm_read_byte(space_row_3+i+animation_state) & pgm_read_byte(mask_row_3+i-wpm/4)) | pgm_read_byte(ship_row_3+i-wpm/4);
    oled_write_raw((const char*)render_row, 128);

    oled_set_cursor(0,3);
    for(i=0; i<wpm/4; i++) render_row[i] = pgm_read_byte(space_row_4+i+animation_state);
    for(i=wpm/4; i<128; i++) render_row[i] = (pgm_read_byte(space_row_4+i+animation_state) & pgm_read_byte(mask_row_4+i-wpm/4)) | pgm_read_byte(ship_row_4+i-wpm/4);
    oled_write_raw((const char*)render_row, 128);

    animation_state = (animation_state + 1 + (wpm/15)) % (128*2);
}
#endif

/* The TP_INFO key shows the standard layout on the other half for a while */
static bool g_oled_overlay = false;

static bool oled_ship_shown(const oled_settings_t *s) {
#ifdef OLED_SPACESHIP
    return (s->options & OLED_OPT_SPACESHIP) && !g_oled_overlay;
#else
    (void)s;
    return false;
#endif
}

/* v5.12: what the next oled_init() programs: b0 upside-down, b1 sideways (spaceship). Set
 * only by oled_settings_task (from its snapshot of g_oled_settings, never from the HID/RPC
 * handlers). It is 0 for the boot oled_init(): keyboard_init() runs oled_init() before
 * keyboard_post_init_user() loads the settings, so the board always boots at 270 and
 * oled_settings_task re-inits once when the settings want another. */
static uint8_t g_oled_init_turn = 0;

oled_rotation_t oled_init_user(oled_rotation_t rotation) {
    (void)rotation;
    switch (g_oled_init_turn) {
        case 1:  return OLED_ROTATION_90;
        case 2:  return OLED_ROTATION_0;
        case 3:  return OLED_ROTATION_180;
        default: return OLED_ROTATION_270;
    }
}

/* v5.12: apply runtime OLED settings from the OLED task (both halves; the slave's
 * RPC handler only sets g_oled_settings_apply). Brightness is sent when it differs
 * from the driver's cached value; the first time it is sent as v^1 then v, so that
 * cache can never swallow it (oled_init() programs the compile-time OLED_BRIGHTNESS
 * without touching the cache; the re-init below resets `first` for that).
 * The screen is cleared once when anything that changes the layout differs. */
static void oled_settings_task(void) {
    static bool            first   = true;
    static uint8_t         hw_turn = 0;   /* g_oled_init_turn of the last good oled_init(); 0xFF = failed, redo */
    static oled_settings_t applied;
    if (!g_oled_settings_apply) return;
    g_oled_settings_apply = false;   /* cleared before reading: a change landing now re-arms it */
    oled_settings_t s;
    memcpy(&s, &g_oled_settings, sizeof(s));
    uint8_t turn = ((s.options & OLED_OPT_FLIP) ? 1 : 0) | (oled_ship_shown(&s) ? 2 : 0);

    /* Turn: re-init the panel with another rotation (oled_init -> oled_init_user).
     * oled_init() sends DISPLAY_ON and sets the driver active, so a sleeping OLED is
     * switched straight back off; it also clears the buffer and reprograms the
     * compile-time brightness, hence `first` (v^1 then v below). On an I2C failure
     * the driver may already hold the new rotation: hw_turn = 0xFF forces a retry
     * next frame whatever turn is then. */
    if (turn != hw_turn) {
        bool was_on      = is_oled_on();
        g_oled_init_turn = turn;
        if (oled_init(OLED_ROTATION_0)) {
            hw_turn = turn;
        } else {
            hw_turn               = 0xFF;
            g_oled_settings_apply = true;
        }
        if (!was_on) oled_off();
        first = true;
    }

    if (first || s.brightness != oled_get_brightness()) {
        if (first) oled_set_brightness(s.brightness ^ 1);
        if (oled_set_brightness(s.brightness) != s.brightness) {
            g_oled_settings_apply = true;   /* I2C write failed (cache unchanged): retry next frame */
        }
    }
    if (first || s.options != applied.options ||
        memcmp(s.row, applied.row, sizeof(s.row)) != 0 || s.pic_rows != applied.pic_rows) {
        oled_clear();
    }
    first   = false;
    applied = s;
}

/* v5.12: "turn the OLED off completely" (OLED_OPT_OFF). Returns true while off.
 * oled_render() calls oled_on() whenever the buffer is dirty (so a settings change
 * or flip can switch the panel on for one pass until it is switched off here again).
 * Going off therefore first writes a blank picture: such a pass shows nothing. */
static bool oled_screen_off_task(void) {
    static bool was_off = false;
    if (!(g_oled_settings.options & OLED_OPT_OFF)) {
        if (was_off) {
            was_off = false;
            oled_on();   /* the sleep timeout below takes over again */
        }
        return false;
    }
    if (!was_off) {
        was_off = true;
        oled_clear();
        oled_render_dirty(true);
    }
    if (is_oled_on()) oled_off();
    return true;
}

/* The overlay lasts overlay_s seconds (0 = never), whatever the screen shows otherwise. */
static void oled_overlay_task(void) {
    bool overlay = !is_keyboard_master() && tp_info_active &&
                   timer_elapsed32(tp_info_timer) < (uint32_t)g_oled_settings.overlay_s * 1000u;
    if (!overlay) tp_info_active = false;
    if (overlay == g_oled_overlay) return;
    g_oled_overlay        = overlay;
    g_oled_settings_apply = true;   /* it may have to turn the panel */
    oled_clear();
}

bool oled_task_user(void) {
    oled_overlay_task();
    oled_settings_task();
    if (oled_screen_off_task()) return false;
    if (is_oled_on()) {
        if (last_input_activity_elapsed() > g_sleep_timeout) {
            oled_off();
#ifdef OLED_SPACESHIP
        } else if (oled_ship_shown(&g_oled_settings)) {
            render_space();
#endif
        } else {
            print_status_narrow(g_oled_overlay ? oled_default_layout : g_oled_settings.row);
        }
    }
    if (!is_oled_on() && last_input_activity_elapsed() < 1000) {
        oled_on();
    }
    return false;
}
