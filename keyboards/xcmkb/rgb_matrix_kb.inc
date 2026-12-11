// SPDX-License-Identifier: GPL-2.0-or-later
/* The OddlyRight/XCMKB lighting effects (v5.13), shared by the xcmkb boards.
 *
 * A keymap turns them on with RGB_MATRIX_CUSTOM_KB = yes in its rules.mk. QMK includes this
 * file several times (mode list, code, switch), which is why it has no include guard.
 *
 * The saved RGB mode is 6 bits, so a board can have 63 modes at most. These come after the
 * built-in ones: never reorder or remove, only add at the end. Vial knows them by the ids in
 * quantum/vialrgb_effects.inc (0x1001 and up), in this order.
 *
 * Both halves must draw the same picture without talking, so an effect may use only the LED's
 * position, g_rgb_timer (shared by the halves), the key presses (both halves see them all) and
 * the trackpad position that xcmkb_lighting.h gives both halves: never random(). */
#define XCMKB_RGB_EFFECTS   /* vialrgb_effects.inc looks for this */

RGB_MATRIX_EFFECT(XCMKB_AURORA)
RGB_MATRIX_EFFECT(XCMKB_EMBER)
RGB_MATRIX_EFFECT(XCMKB_COMET)
RGB_MATRIX_EFFECT(XCMKB_RIPPLE)
RGB_MATRIX_EFFECT(XCMKB_AFTERGLOW)
RGB_MATRIX_EFFECT(XCMKB_ARC)
RGB_MATRIX_EFFECT(XCMKB_MOMENTUM)
/* Follows the finger on the trackpad. A board without one draws only its dim background, and
 * vialrgb_effects.inc does not offer it there. */
RGB_MATRIX_EFFECT(XCMKB_TOUCH)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#ifndef RGB_MATRIX_KEYREACTIVE_ENABLED
#    error "The xcmkb effects need RGB_MATRIX_KEYPRESSES"
#endif

_Static_assert(RGB_MATRIX_EFFECT_MAX <= 64, "too many RGB effects: the saved mode is 6 bits");

/* Colour shift from Vial (VIALRGB 0x57): turns every colour of these effects round the colour
 * wheel, 256 = full circle, 0 = the effect's own colours. Set by xcmkb_lighting.h. */
volatile uint8_t xcmkb_fx_hue = 0;

/* The finger on the trackpad, in LED units: the pad's width is the whole keyboard (x 0-224,
 * y 0-64). Set by xcmkb_lighting.h, while the Touch effect runs. */
volatile uint8_t xcmkb_touch_x    = 0;
volatile uint8_t xcmkb_touch_y    = 0;
volatile bool    xcmkb_touch_down = false;

/* ---- helpers ---- */

typedef struct {
    uint8_t r, g, b;
} xl_rgb_t;

static const xl_rgb_t XL_AURORA[]  = {{0x24, 0x13, 0xA8}, {0x0B, 0x5B, 0xD8}, {0x00, 0xC9, 0xD6}, {0x1F, 0xE5, 0xA0}, {0x6A, 0x35, 0xE8}};
static const xl_rgb_t XL_EMBER[]   = {{0x14, 0x00, 0x00}, {0x7A, 0x08, 0x00}, {0xE8, 0x30, 0x00}, {0xFF, 0x8A, 0x10}, {0xFF, 0xD0, 0x60}};
static const xl_rgb_t XL_COMET[]   = {{0x0A, 0x04, 0x30}, {0x3A, 0x18, 0xC8}, {0x2A, 0x8C, 0xFF}, {0xD8, 0xF4, 0xFF}};
static const xl_rgb_t XL_RIPPLE[]  = {{0x0A, 0x1A, 0x6A}, {0x16, 0xD0, 0xD8}, {0xB2, 0xFF, 0xFF}};
static const xl_rgb_t XL_GLOW[]    = {{0x10, 0x04, 0x2A}, {0x5A, 0x12, 0xB8}, {0xE8, 0x20, 0x7C}, {0xFF, 0x8A, 0x20}, {0xFF, 0xF4, 0xD8}};
static const xl_rgb_t XL_ARC[]     = {{0x1A, 0x06, 0x48}, {0x7A, 0x2C, 0xFF}, {0x5F, 0xB4, 0xFF}, {0xF2, 0xFB, 0xFF}};
static const xl_rgb_t XL_MOMENTUM[] = {{0x0A, 0x4B, 0xD0}, {0x12, 0xC9, 0xD8}, {0xF0, 0x30, 0x8C}, {0xFF, 0x8A, 0x1C}, {0xFF, 0xF0, 0xB8}};
static const xl_rgb_t XL_TOUCH[]   = {{0x00, 0xD5, 0xE8}, {0x7A, 0x4C, 0xFF}, {0xFF, 0x3D, 0x9A}};
#define XL_STOPS(p) (sizeof(p) / sizeof((p)[0]))

/* a -> b as k goes 0 -> 255 */
static uint8_t xl_mix(uint8_t a, uint8_t b, uint8_t k) {
    return a + ((int16_t)b - a) * k / 255;
}

static xl_rgb_t xl_mix_rgb(xl_rgb_t a, xl_rgb_t b, uint8_t k) {
    return (xl_rgb_t){xl_mix(a.r, b.r, k), xl_mix(a.g, b.g, k), xl_mix(a.b, b.b, k)};
}

static xl_rgb_t xl_scale(xl_rgb_t c, uint8_t k) {
    return (xl_rgb_t){scale8(c.r, k), scale8(c.g, k), scale8(c.b, k)};
}

static xl_rgb_t xl_add(xl_rgb_t a, xl_rgb_t b) {
    return (xl_rgb_t){qadd8(a.r, b.r), qadd8(a.g, b.g), qadd8(a.b, b.b)};
}

static uint8_t xl_clamp(int32_t v) {
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

/* The colour at pos (0 = first stop, 65535 = last stop) */
static xl_rgb_t xl_grad16(const xl_rgb_t *stops, uint8_t count, uint16_t pos) {
    uint32_t p   = (uint32_t)pos * (count - 1);
    uint8_t  seg = p >> 16;              /* 0 .. count - 2 */
    return xl_mix_rgb(stops[seg], stops[seg + 1], (p >> 8) & 0xFF);
}
#define XL_GRAD(stops, pos8) xl_grad16(stops, XL_STOPS(stops), (uint16_t)(pos8) * 257)

/* Smooth step: 0 up to lo, 255 from hi */
static uint8_t xl_step(uint8_t lo, uint8_t hi, int16_t x) {
    if (x <= lo) return 0;
    if (x >= hi) return 255;
    return ease8InOutCubic((uint16_t)(x - lo) * 255 / (hi - lo));
}

/* Halves every `half` units: 255 at 0 */
static uint8_t xl_decay(uint16_t n, uint8_t half) {
    uint16_t q = n / half;
    if (q >= 8) return 0;
    uint8_t hi = 255 >> q, lo = 255 >> (q + 1);
    return hi - (uint16_t)(hi - lo) * (n % half) / half;
}

static uint8_t xl_hash(uint8_t x, uint8_t y) {
    uint32_t n = x * 374761393UL + y * 668265263UL;
    n          = (n ^ (n >> 13)) * 1274126177UL;
    return (n ^ (n >> 16)) & 0xFF;
}

/* Smooth noise 0..255. Coordinates are 8.8 fixed point (256 = one cell) and repeat after 256
 * cells, so a uint16_t that wraps round goes on without a jump. */
static uint8_t xl_noise(uint16_t x, uint16_t y) {
    uint8_t ix = x >> 8, iy = y >> 8;
    uint8_t fx = ease8InOutCubic(x & 0xFF), fy = ease8InOutCubic(y & 0xFF);
    uint8_t jx = ix + 1, jy = iy + 1;
    return xl_mix(xl_mix(xl_hash(ix, iy), xl_hash(jx, iy), fx),
                  xl_mix(xl_hash(ix, jy), xl_hash(jx, jy), fx), fy);
}

/* Distance between two LEDs in LED units (x 0-224, y 0-64) */
static uint8_t xl_dist(int16_t dx, int16_t dy) {
    return sqrt16((uint16_t)((uint32_t)(dx * dx) + (uint32_t)(dy * dy)));
}

/* Puts one LED's colour out: colour shift, a little gamma (the palettes are screen colours),
 * the brightness slider. */
static void xl_set(uint8_t led, xl_rgb_t c) {
    static uint8_t hue = 0;
    static int16_t m[3];                 /* 8.8 */
    if (hue != xcmkb_fx_hue) {
        hue     = xcmkb_fx_hue;
        float a = hue * 6.2831853f / 256.0f;
        float k = cosf(a), s = sinf(a) / 1.7320508f, q = (1.0f - k) / 3.0f;
        m[0] = (int16_t)((k + q) * 256.0f);
        m[1] = (int16_t)((q - s) * 256.0f);
        m[2] = (int16_t)((q + s) * 256.0f);
    }
    if (hue) {
        int32_t r = c.r, g = c.g, b = c.b;
        c.r = xl_clamp((r * m[0] + g * m[1] + b * m[2]) / 256);
        c.g = xl_clamp((r * m[2] + g * m[0] + b * m[1]) / 256);
        c.b = xl_clamp((r * m[1] + g * m[2] + b * m[0]) / 256);
    }
    uint16_t val = rgb_matrix_config.hsv.v + 1;
#    define XL_OUT(v) ((((uint32_t)(v) * (256 + (v))) >> 9) * val >> 8)
    rgb_matrix_set_color(led, XL_OUT(c.r), XL_OUT(c.g), XL_OUT(c.b));
#    undef XL_OUT
}

/* How fast the effects run, from the speed slider; 151 = the speed they were designed at (the
 * preview page). Rises with the square, so the slider has a wide range: 24 at the far left
 * (1/6 speed), 312 in the middle (2x), 1185 at the far right (8x). */
static uint32_t xl_speed(void) {
    uint32_t s = rgb_matrix_config.speed;
    return 24 + s * s / 56;
}

/* Effect time: 151,000 a second at design speed. It wraps round at 32 bits, so only shift it
 * (after a multiplication) by 16 or less and keep the low 16 bits. */
static uint32_t xl_time(void) {
    return g_rgb_timer * xl_speed();
}

typedef xl_rgb_t (*xl_effect_f)(uint8_t led, uint8_t x, uint8_t y, uint32_t t);

static bool xl_run(effect_params_t *params, xl_effect_f effect) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    uint32_t t = xl_time();
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        xl_set(i, effect(i, g_led_config.point[i].x, g_led_config.point[i].y, t));
    }
    return rgb_matrix_check_finished_leds(led_max);
}

/* ---- the effects ---- */

/* Slow drifting curtains, the look of the launch effect */
static xl_rgb_t xl_aurora(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    uint8_t n = xl_noise((uint16_t)(x * 7 / 2 - (t >> 12)), (uint16_t)(t >> 12));
    uint8_t c = sin8((uint8_t)(x * 6 / 5 + n * 2 / 3 + ((t * 3) >> 15)));
    c         = (c + scale8(c, c)) / 2;
    return xl_scale(XL_GRAD(XL_AURORA, xl_clamp(n * 147 / 128 - 30 + y / 2)),
                    30 + scale8(225, scale8(c, 255 - y * 7 / 5)));
}

/* Warm, glowing coals */
static xl_rgb_t xl_ember(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    uint8_t n = (xl_noise(x * 8 + led * 33, (uint16_t)(y * 6 + (t >> 10))) * 154 +
                 xl_noise(x * 16 + 0x700, (uint16_t)(y * 8 + (t >> 9))) * 102) >> 8;
    return XL_GRAD(XL_EMBER, scale8(xl_step(38, 217, n), 191 + y));
}

/* A bright head with a fading tail, crossing both halves on a new path each time */
static xl_rgb_t xl_comet(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    uint32_t q    = (t * 80) >> 9;
    uint8_t  pass = (q >> 16) & 0x7F;
    int16_t  head = (int16_t)(((q & 0xFFFF) * 470) >> 16) - 26;
    int16_t  d    = head - x;            /* > 0: the head has passed this LED */
    uint8_t  b    = 0;
    if (d >= 0) {
        b = xl_decay(d, 42);
    } else if (d > -24) {
        b = ease8InOutCubic(255 + d * 255 / 24);
    }
    int16_t dy = y - (5 + scale8(54, sin8(pass * 98))) - d * ((int16_t)sin8(pass * 122) - 128) / 1280;
    if (dy < 0) dy = -dy;
    int16_t width = d > 0 ? 28 + d / 2 : 28;
    if (width > 80) width = 80;
    uint8_t v = dy >= width ? 0 : scale8(b, ease8InOutCubic(255 - dy * 255 / width));
    return xl_scale(XL_GRAD(XL_COMET, v), qadd8(v, 13));
}

/* Each key press sends out a soft ring */
static xl_rgb_t xl_ripple(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    xl_rgb_t c = xl_scale(XL_RIPPLE[0], 77 + scale8(77, xl_noise((uint16_t)(x * 4 + (t >> 11)), (uint16_t)(y * 4 + (t >> 12)))));
    for (uint8_t j = 0; j < g_last_hit_tracker.count; j++) {
        uint32_t r = (uint32_t)g_last_hit_tracker.tick[j] * xl_speed() / 1390;
        if (r >= 154) continue;          /* faded out */
        int16_t dd = xl_dist((int16_t)x - g_last_hit_tracker.x[j], (int16_t)y - g_last_hit_tracker.y[j]) - (int16_t)r;
        if (dd < 0) dd = -dd;
        if (dd >= 28) continue;
        uint8_t v = scale8(ease8InOutCubic(255 - dd * 255 / 28), 255 - r * 255 / 154);
        c         = xl_add(c, xl_scale(xl_mix_rgb(XL_RIPPLE[1], XL_RIPPLE[2], v / 2), v));
    }
    return c;
}

/* How hot each LED still is, for Afterglow and Touch (only one of them runs at a time). */
static uint16_t xl_heat[RGB_MATRIX_LED_COUNT];

static void xl_heat_start(effect_params_t *params, uint32_t cool) {
    if (params->init) memset(xl_heat, 0, sizeof(xl_heat));
    for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) {
        xl_heat[i] = xl_heat[i] > cool ? xl_heat[i] - cool : 0;
    }
}

/* Pressed keys flash bright, then cool and fade. Heat: ms of glow left. */
#    define XL_GLOW_MS 2600

static xl_rgb_t xl_afterglow(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    uint8_t v = (uint32_t)xl_heat[led] * 255 / XL_GLOW_MS;
    return xl_scale(XL_GRAD(XL_GLOW, v), 64 + scale8(191, sqrt16((uint16_t)v * 255)));
}

/* A spark jumps from each key pressed to the next one. Times are ms at design speed. */
#    define XL_ARC_TRAVEL 220            /* from key to key */
#    define XL_ARC_WIDTH   24

static xl_rgb_t xl_arc(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    const last_hit_t *hit = &g_last_hit_tracker;
    xl_rgb_t          c   = xl_scale(XL_ARC[0], 90);
    for (uint8_t j = 1; j < hit->count; j++) {
        uint32_t age = (uint32_t)hit->tick[j] * xl_speed() / 151;
        if (age >= 1100) continue;                                           /* faded out */
        if ((int32_t)hit->tick[j - 1] - hit->tick[j] > 2500) continue;       /* typing paused */
        int32_t ax = hit->x[j - 1], ay = hit->y[j - 1];
        int32_t dx = hit->x[j] - ax, dy = hit->y[j] - ay;
        int32_t len2 = dx * dx + dy * dy;
        if (len2 == 0) continue;                                             /* the same key */
        /* The nearest point of the line: u = 0 at the first key, 256 at the second */
        int32_t  dot = (x - ax) * dx + (y - ay) * dy;
        uint16_t u   = dot <= 0 ? 0 : dot >= len2 ? 256 : dot * 256 / len2;
        uint32_t at  = (uint32_t)u * XL_ARC_TRAVEL / 256;                    /* the spark gets there */
        if (age < at) continue;
        /* Zigzag: up to 7 units off the straight line, none at the keys */
        int32_t zig = ((int32_t)sin8(u / 2) - 128) * ((int32_t)sin8((uint8_t)(u * 367 / 256 + ax * 7 + hit->x[j] * 13)) - 128) / 2304;
        int32_t len = sqrt16((uint16_t)len2);
        int32_t ox  = x - (ax + dx * u / 256 - dy * zig / len);
        int32_t oy  = y - (ay + dy * u / 256 + dx * zig / len);
        uint8_t d   = xl_dist(ox, oy);
        if (d >= XL_ARC_WIDTH) continue;
        uint8_t v = scale8(ease8InOutCubic(255 - d * 255 / XL_ARC_WIDTH), xl_decay(age - at, 192));
        c         = xl_add(c, xl_scale(XL_GRAD(XL_ARC, 89 + scale8(166, v)), v));
    }
    return c;
}

/* Columns rise and get hotter the faster you type, and settle when you stop. */
static uint16_t xl_energy = 0;           /* 65535 = about 80 words a minute */

static xl_rgb_t xl_momentum(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    uint8_t e    = xl_energy >> 8;
    uint8_t up   = y < 64 ? 255 - y * 255 / 64 : 0;                          /* height above the thumb keys */
    uint8_t col  = (x * 17 + 160) / 320;
    uint8_t n    = xl_noise(col * 435, (uint16_t)(t >> 9));
    int16_t top  = e * (51 + n * 147 / 128) / 255;
    uint8_t v    = xl_step(0, 56, top - up + 31);
    uint8_t heat = xl_clamp(up * 141 / 256 + e * 102 / 256);
    return xl_add(xl_scale(XL_MOMENTUM[0], 33), xl_scale(XL_GRAD(XL_MOMENTUM, heat), v));
}

/* Light follows the finger on the trackpad and fades behind it. Heat: 8 x brightness. */
#    define XL_TOUCH_REACH 48

static xl_rgb_t xl_touch(uint8_t led, uint8_t x, uint8_t y, uint32_t t) {
    uint8_t  v = xl_heat[led] / 8;
    xl_rgb_t c = XL_GRAD(XL_TOUCH, x * 255 / 224);
    c          = xl_mix_rgb(c, (xl_rgb_t){255, 255, 255}, scale8(153, xl_step(178, 255, v)));
    return xl_add(xl_scale(XL_TOUCH[1], 18), xl_scale(c, v));
}

static void xl_touch_heat(int16_t x, int16_t y) {
    for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) {
        uint8_t d = xl_dist((g_led_config.point[i].x - x) * 9 / 10, g_led_config.point[i].y - y);
        if (d >= XL_TOUCH_REACH) continue;
        uint16_t heat = ease8InOutCubic(255 - d * 255 / XL_TOUCH_REACH) * 8;
        if (heat > xl_heat[i]) xl_heat[i] = heat;
    }
}

bool XCMKB_AURORA(effect_params_t *params) { return xl_run(params, xl_aurora); }
bool XCMKB_EMBER(effect_params_t *params) { return xl_run(params, xl_ember); }
bool XCMKB_COMET(effect_params_t *params) { return xl_run(params, xl_comet); }
bool XCMKB_RIPPLE(effect_params_t *params) { return xl_run(params, xl_ripple); }

bool XCMKB_AFTERGLOW(effect_params_t *params) {
    if (params->iter == 0) {
        static uint32_t last = 0;
        uint32_t dt = g_rgb_timer - last;
        last        = g_rgb_timer;
        if (dt > XL_GLOW_MS) dt = XL_GLOW_MS;   /* just switched to, or back from sleep */
        xl_heat_start(params, dt * xl_speed() / 151);
        /* The tracker holds only the last 8 presses, so note the new ones as they come. */
        for (uint8_t j = 0; j < g_last_hit_tracker.count; j++) {
            if (g_last_hit_tracker.tick[j] <= dt) xl_heat[g_last_hit_tracker.index[j]] = XL_GLOW_MS;
        }
    }
    return xl_run(params, xl_afterglow);
}

bool XCMKB_ARC(effect_params_t *params) { return xl_run(params, xl_arc); }

bool XCMKB_MOMENTUM(effect_params_t *params) {
    if (params->iter == 0) {
        static uint32_t last = 0;
        uint32_t dt = g_rgb_timer - last;
        last        = g_rgb_timer;
        if (params->init) xl_energy = 0;
        if (dt > 1000) dt = 1000;
        uint32_t e = xl_energy;
        e -= (e * (dt * 46)) >> 16;      /* loses 70% a second, whatever the speed slider says */
        for (uint8_t j = 0; j < g_last_hit_tracker.count; j++) {
            if (g_last_hit_tracker.tick[j] < dt) e += 5900;
        }
        xl_energy = e > 65535 ? 65535 : e;
    }
    return xl_run(params, xl_momentum);
}

bool XCMKB_TOUCH(effect_params_t *params) {
    if (params->iter == 0) {
        static uint32_t last = 0;
        static int16_t  px = 0, py = 0;  /* the finger in the last frame */
        static bool     was_down = false;
        uint32_t dt = g_rgb_timer - last;
        last        = g_rgb_timer;
        if (dt > 1000) dt = 1000;
        xl_heat_start(params, dt * xl_speed() / 67);   /* cold after 0.9 s at design speed */
        if (xcmkb_touch_down) {
            int16_t x = xcmkb_touch_x, y = xcmkb_touch_y;
            int16_t jump = x - px;
            /* a new touch, or another finger: do not draw a line to it */
            if (!was_down || jump > 90 || jump < -90) {
                px = x;
                py = y;
            }
            for (uint8_t i = 1; i <= 3; i++) {         /* no gaps in a fast swipe */
                xl_touch_heat(px + (x - px) * i / 3, py + (y - py) * i / 3);
            }
            px       = x;
            py       = y;
            was_down = true;
        } else {
            was_down = false;
        }
    }
    return xl_run(params, xl_touch);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
