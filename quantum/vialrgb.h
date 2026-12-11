/* SPDX-License-Identifier: GPL-2.0-or-later */

#pragma once

#include <inttypes.h>
#include <stdbool.h>

#define VIALRGB_PROTOCOL_VERSION 1

/* Start at 0x40 in order to not conflict with existing "enum via_lighting_value",
   even though they likely wouldn't be enabled together with vialrgb */
enum {
    vialrgb_set_mode = 0x41,
    vialrgb_direct_fastset = 0x42,
    vialrgb_set_indicator_leds = 0x45,
    vialrgb_set_indicator_colors = 0x46,
    vialrgb_set_indicator_led_colors = 0x48,
    vialrgb_set_trackpad_settings = 0x50,
    vialrgb_set_trackpad_layers   = 0x51,
    vialrgb_set_oled_config       = 0x52,
    vialrgb_set_power_settings    = 0x53,
    vialrgb_set_oled_settings     = 0x55,
    vialrgb_set_oled_picture      = 0x56,
    vialrgb_set_xcmkb_lighting    = 0x57,
};

enum {
    vialrgb_get_info = 0x40,
    vialrgb_get_mode = 0x41,
    vialrgb_get_supported = 0x42,
    vialrgb_get_number_leds = 0x43,
    vialrgb_get_led_info = 0x44,
    vialrgb_get_indicator_leds = 0x45,
    vialrgb_get_indicator_colors = 0x46,
    vialrgb_get_direct_colors = 0x47,
    vialrgb_get_indicator_led_colors = 0x48,
    vialrgb_get_trackpad_settings = 0x50,
    vialrgb_get_trackpad_layers   = 0x51,
    vialrgb_get_oled_config       = 0x52,
    vialrgb_get_power_settings    = 0x53,
    vialrgb_get_encoder_events    = 0x54,
    vialrgb_get_oled_settings     = 0x55,
    vialrgb_get_oled_picture      = 0x56,
    vialrgb_get_xcmkb_lighting    = 0x57,
};

void vialrgb_get_value(uint8_t *data, uint8_t length);
void vialrgb_set_value(uint8_t *data, uint8_t length);
void vialrgb_save(uint8_t *data, uint8_t length);

/* Weak overrides: implement in keymap.c to handle trackpad settings get/set.
 * Packet layout (args[0..7]):
 *   [0] cursor_dpi_level (1-6)   [1] scroll_speed_level (1-8)
 *   [2] scroll_invert_v (0/1)    [3] scroll_invert_h (0/1)
 *   [4] zoom_enabled (0/1)       [5] trackpad_enabled (0/1)
 *   [6] sniper_scale_level (1-6) [7] taps_as_clicks (0/1)
 *   [8] sniper_modifier_mask (QMK mod bits: LCTL=0x01 LSFT=0x02 LALT=0x04 LGUI=0x08 ...) */
void vialrgb_get_trackpad_settings_user(uint8_t *args);
void vialrgb_set_trackpad_settings_user(const uint8_t *args);

/* Sub-ID 0x51 — trackpad layer behaviour bitmasks (6 bytes):
 *   [0-1] scroll_layers  (LE uint16 — bit N set → layer N uses 2-finger scroll)
 *   [2-3] swipe2_layers  (LE uint16 — bit N set → layer N uses 2-finger swipe)
 *   [4-5] swipe3_layers  (LE uint16 — bit N set → layer N uses 3-finger swipe)
 * Layer 0 (base) is always cursor; unset layers are also cursor. */
void vialrgb_get_trackpad_layers_user(uint8_t *args);
void vialrgb_set_trackpad_layers_user(const uint8_t *args);

/* Sub-ID 0x52 — OLED text labels (index-based, one item per call):
 *   item = 0xFF → keyboard name (row 1, "SOFLE" by default, max 5 chars)
 *   item = 0–9  → layer name for that layer (max 5 chars, null-padded to 5 bytes)
 * GET: args[0]=item → args[1..5]=name bytes (null-padded)
 * SET: args[0]=item,  args[1..5]=name bytes */
void vialrgb_get_oled_config_user(uint8_t item, char *name_out);
void vialrgb_set_oled_config_user(uint8_t item, const char *name_in);

/* Sub-ID 0x53 — shared OLED + RGB sleep timeout.
 *   GET: args[0] = sleep timeout in whole minutes (1-30)
 *   SET: args[0] = sleep timeout in whole minutes (firmware clamps to 1-30) */
void vialrgb_get_power_settings_user(uint8_t *args);
void vialrgb_set_power_settings_user(const uint8_t *args);

/* Sub-ID 0x55 — runtime OLED settings (v5.12).
 * A board may have two screens: side 0 is the left one (or the only one), 1 the right.
 *   GET: args[0]=side
 *       -> args[0]=VIALRGB_OLED_SETTINGS_MAGIC, args[1]=VIALRGB_OLED_SETTINGS_VERSION,
 *          args[2]=capability bits (b0 brightness, b1 blocks, b2 spaceship, b4 overlay duration,
 *                  b5 flip, b6 screen off, b7 two screens),
 *          args[3]=number of blocks the keymap knows (12),
 *          args[4..20]=17-byte settings struct:
 *            [0] brightness 0-255     [1] options (b0 screen off, b1 flipped 180 deg,
 *            b2 spaceship animation instead of the blocks)
 *            [2] overlay seconds (0 = off, 1-30)
 *            [3..14] first row (0-15, 0xFF = hidden) of: keyboard name, OS, NUMLK,
 *            gesture icon (2 rows), trackpad mode, pointer speed, scroll speed, layer
 *            name, layer number (4), WPM (3), Caps Lock, uploaded picture ([15] rows);
 *            overlapping or off-screen = default layout
 *            [15] rows the picture takes (1-16)
 *            [16] its frame time in 10 ms units (3-50)
 *   SET:   args[0]=version, args[1..17]=settings struct, args[18]=side. The keymap clamps every
 *          field, applies at once and saves to EEPROM later (never in the handler).
 * The core zero-fills the reply and writes magic + version before calling the GET
 * hook, which fills args[2..20]. The weak GET stub clears the magic again, so a
 * keymap without the hooks answers args[0] = 0; old firmware echoes the request
 * (args[0] = 0 too). Either way a host sees no magic and hides the controls. */
#define VIALRGB_OLED_SETTINGS_MAGIC   0x4F
#define VIALRGB_OLED_SETTINGS_VERSION 4
void vialrgb_get_oled_settings_user(uint8_t side, uint8_t *args);
void vialrgb_set_oled_settings_user(const uint8_t *args);

/* Sub-ID 0x56 — picture / animation upload for the OLED (v5.12, quantum/oled_picture.c).
 * Side as in 0x55; the upload in progress, if any, is the same whichever side is asked for.
 *   GET: args[0] = side
 *       -> 16-byte status: [0] magic, [1] version, [2] state, [3] 1 = a picture is stored,
 *          [4..5] bytes received so far, [6..7] most bytes a picture may have, [8] rows,
 *          [9..10] frames, [11..14] CRC32 (stored picture, or the upload in progress),
 *          [15] other half: 0 not there, 1 in step, 2 failed. All little-endian.
 *   GET: args[0] = side, args[1] = VIALRGB_OLED_PICTURE_READ, args[2..3] = offset
 *       -> what is stored, from there: [0] VIALRGB_OLED_PICTURE_READ_MAGIC, [1] side,
 *          [2..3] offset, [4..29] bytes (26). No such magic = nothing there (older
 *          firmware answers the status).
 *   SET: args[0] = op; the reply is the status too, so a sender needs no GET in between.
 *     OP_BEGIN: [1] rows, [2..3] frames, [4..7] CRC32 of all the data, [8] side. Erases; frames 0
 *               just removes the picture. Wait for RECEIVING (IDLE after a removal).
 *     OP_DATA:  [1..2] offset, [3] count (1-26), [4..] bytes. Taken only in RECEIVING and
 *               only at offset == received; anything else is ignored. After each 256 bytes
 *               the state is SAVING for a moment. The last byte ends the upload: DONE or
 *               FAILED (the CRC did not match).
 * No magic in the reply = not supported. */
#define VIALRGB_OLED_PICTURE_MAGIC 0x50
#define VIALRGB_OLED_PICTURE_VERSION 1
#define VIALRGB_OLED_PICTURE_STATUS_SIZE 16
#define VIALRGB_OLED_PICTURE_READ 1
#define VIALRGB_OLED_PICTURE_READ_MAGIC 0x51
#define VIALRGB_OLED_PICTURE_READ_BYTES 26
#define VIALRGB_OLED_PICTURE_OP_BEGIN 1
#define VIALRGB_OLED_PICTURE_OP_DATA 2
enum {
    VIALRGB_OLED_PICTURE_IDLE,
    VIALRGB_OLED_PICTURE_ERASING,
    VIALRGB_OLED_PICTURE_RECEIVING,
    VIALRGB_OLED_PICTURE_SAVING,
    VIALRGB_OLED_PICTURE_DONE,
    VIALRGB_OLED_PICTURE_FAILED,
};
void vialrgb_get_oled_picture_user(uint8_t side, uint8_t *args);
void vialrgb_read_oled_picture_user(uint8_t side, uint16_t offset, uint8_t *args);
void vialrgb_set_oled_picture_user(uint8_t *args);

/* Weak overrides: implement in keymap.c to handle indicator config get/set.
 *
 * Bitmask LED protocol (0x45):
 *   GET: args[0]=role_idx (0=Caps,1-9=Layers) → response args[0..7]: 8-byte LE uint64 mask
 *   SET: args[0]=role_idx, args[1..8]: 8-byte LE uint64 mask
 *   LEDs can belong to multiple roles simultaneously.
 *
 * Colors protocol (0x46): 30 bytes, [r,g,b] × 10 roles (unchanged) */
void vialrgb_get_indicator_leds_user(uint8_t role_idx, uint8_t *mask_out);
void vialrgb_set_indicator_leds_user(uint8_t role_idx, const uint8_t *mask_in);
void vialrgb_get_indicator_colors_user(uint8_t *colors_out);
void vialrgb_set_indicator_colors_user(const uint8_t *colors_in);

/* Per-LED indicator colours (0x48) -- each LED in a role can have its own colour.
 * Membership still comes from the 0x45 mask; this only carries colours.
 *   GET: args[0]=role_idx, args[1]=first LED
 *        -> args[0]=VIALRGB_INDICATOR_LED_COLORS_MAGIC, args[1]=count (<= 9),
 *           args[2..]=[r,g,b] x count for LEDs first..first+count-1
 *   SET: args[0]=role_idx, args[1]=first LED, args[2]=count (<= 9),
 *        args[3..]=[r,g,b] x count
 * The GET hook returns false when the keymap does not implement per-LED colours;
 * the request is then echoed unchanged (args[0] = role_idx, never the magic), which
 * is how a host tells old firmware apart and falls back to one colour per role.
 * A 0x46 SET still repaints every LED of each role in that role's colour, so hosts
 * that only know 0x46 keep their old behaviour. */
#define VIALRGB_INDICATOR_LED_COLORS_MAGIC 0x49
#define VIALRGB_INDICATOR_LED_COLORS_MAX   9

/* Indicator masks for LEDs 64-127 (0x45 with role_idx | VIALRGB_INDICATOR_MASK_HI):
 * same 8-byte LE layout, bit i = LED 64 + i. Handled by the keymap hooks; old keymaps
 * see role >= 10 and ignore it (SET) or answer zeros (GET), so hosts only use it once
 * per-LED colours (0x48) are confirmed. Needed on 72-LED boards. */
#define VIALRGB_INDICATOR_MASK_HI 0x80

/* Encoder activity (0x54), for the matrix tester:
 *   GET -> args[0]=VIALRGB_ENCODER_EVENTS_MAGIC, args[1]=n encoders (<= 14),
 *          args[2..]=[ccw_count, cw_count] x n, each a wrapping uint8 turn counter.
 * Old firmware echoes the request (args[0] = 0). */
#define VIALRGB_ENCODER_EVENTS_MAGIC 0x45
bool vialrgb_get_indicator_led_colors_user(uint8_t role_idx, uint8_t first, uint8_t *count_out, uint8_t *rgb_out);
void vialrgb_set_indicator_led_colors_user(uint8_t role_idx, uint8_t first, uint8_t count, const uint8_t *rgb_in);

/* Sub-ID 0x57 - launch effect and colour shift of the xcmkb effects (v5.13, xcmkb_lighting.h).
 *   GET -> args[0]=VIALRGB_XCMKB_LIGHTING_MAGIC, args[1]=VIALRGB_XCMKB_LIGHTING_VERSION,
 *          args[2]=launch effect (0 off, 1 Aurora Tide, 2 Spark, 3 Power Up),
 *          args[3]=bitmask of the launch effects the firmware has,
 *          args[4]=colour shift (256 = once round the colour wheel)
 *   SET:   args[0]=version, args[1]=launch effect, args[2]=colour shift,
 *          args[3]: b0 = play the launch effect now. Saved by the firmware, no Save needed.
 * The core zero-fills the reply, so a keymap without the hook answers args[0] = 0, like old
 * firmware, which echoes the request. */
#define VIALRGB_XCMKB_LIGHTING_MAGIC   0x58
#define VIALRGB_XCMKB_LIGHTING_VERSION 1
void vialrgb_get_xcmkb_lighting_user(uint8_t *args);
void vialrgb_set_xcmkb_lighting_user(const uint8_t *args);

#if defined(VIALRGB_ENABLE) && !defined(RGB_MATRIX_ENABLE)
#error VIALRGB_ENABLE=yes requires RGB_MATRIX_ENABLE=yes
#endif
