/**
 * Pixel Bar — a pixel-art neighbourhood-bar watchface.
 *
 * Sibling to Pixel Town, Pixel City and Pixel Big Box, built on the same
 * bones: the same status plate, clock, settings, weather pipeline and holiday
 * calendar, with a different scene in the frame.
 *
 * What fills the frame is the inside of a bar, seen from the room: a back bar
 * of lit bottles under a neon sign and a TV, a bartender working the rail, a
 * row of stools and the crowd in front of them. The crowd is the point. It
 * follows the clock (dead at opening, building through the evening, peaking
 * around eleven, gone at two) and the drinking calendar: an ordinary Tuesday
 * is a handful of regulars, a Saturday is busy, and Blackout Wednesday,
 * St. Patrick's Day and New Year's Eve are wall to wall.
 *
 * Holiday dressing comes from Pixel Town's calendar (update_holiday() is
 * copied verbatim), with the bar's own big nights layered over it: St.
 * Patrick's, the Super Bowl, Mardi Gras, Cinco de Mayo, the Derby, March
 * Madness, SantaCon and Blackout Wednesday. Those get hats, pennants and a
 * name on the neon sign.
 *
 * Battery-efficient: redraws only on MINUTE_UNIT ticks, like the rest of the
 * family. The crowd shuffles, cheers and the bartender moves on that same
 * tick, so there is no animation timer. Weather refreshes every 30 minutes via
 * PebbleKit JS (src/pkjs/index.js).
 */

#include <pebble.h>
#include <string.h>


// ============================================================================
// STATE
// ============================================================================


static Window *s_main_window;
static Layer *s_canvas_layer;

static int s_battery_level = 100;

static int s_temperature = 0;
static char s_conditions[16] = "--";
static int s_weather_code = -1;   // -1 = no data yet -> treated as clear
static int s_cloud_cover = -1;    // 0..100 from the phone; -1 = unknown
static bool s_have_weather = false;

static char s_sunrise_str[6] = "6:30";
static char s_sunset_str[6] = "19:30";
static int s_sunrise_min = 390;   // 6:30, fallback until phone data arrives
static int s_sunset_min = 1170;   // 19:30

static int s_frame = 0;           // increments each minute, drives the crowd

// ---- User settings (edited on the phone via Clay, persisted on the watch) --
#define PKEY_TEMP_UNIT     1
#define PKEY_TIME_FORMAT   2
#define PKEY_SHOW_BATTERY  3
#define PKEY_SHOW_CROWD    4
#define PKEY_SHOW_WEATHER  5
#define PKEY_SHOW_HOLIDAYS 6
// Last known weather/sun times. Persisted so returning from the launcher —
// which relaunches the watchface — redraws the scene it was already showing.
#define PKEY_TEMPERATURE   10
#define PKEY_CONDITIONS    11
#define PKEY_WEATHER_CODE  12
#define PKEY_HAVE_WEATHER  13
#define PKEY_SUNRISE       14
#define PKEY_SUNSET        15
#define PKEY_CLOUD_COVER   16

static int s_temp_unit = 1;        // 0 = Celsius, 1 = Fahrenheit
static int s_time_format = 0;      // 0 = follow watch, 1 = 12-hour, 2 = 24-hour
static bool s_show_battery = true;
static bool s_show_crowd = true;
static bool s_show_weather = true;
static bool s_show_holidays = true;

static void load_settings(void) {
    if (persist_exists(PKEY_TEMP_UNIT))     s_temp_unit = persist_read_int(PKEY_TEMP_UNIT);
    if (persist_exists(PKEY_TIME_FORMAT))   s_time_format = persist_read_int(PKEY_TIME_FORMAT);
    if (persist_exists(PKEY_SHOW_BATTERY))  s_show_battery = persist_read_bool(PKEY_SHOW_BATTERY);
    if (persist_exists(PKEY_SHOW_CROWD))    s_show_crowd = persist_read_bool(PKEY_SHOW_CROWD);
    if (persist_exists(PKEY_SHOW_WEATHER))  s_show_weather = persist_read_bool(PKEY_SHOW_WEATHER);
    if (persist_exists(PKEY_SHOW_HOLIDAYS)) s_show_holidays = persist_read_bool(PKEY_SHOW_HOLIDAYS);
}

static void save_settings(void) {
    persist_write_int(PKEY_TEMP_UNIT, s_temp_unit);
    persist_write_int(PKEY_TIME_FORMAT, s_time_format);
    persist_write_bool(PKEY_SHOW_BATTERY, s_show_battery);
    persist_write_bool(PKEY_SHOW_CROWD, s_show_crowd);
    persist_write_bool(PKEY_SHOW_WEATHER, s_show_weather);
    persist_write_bool(PKEY_SHOW_HOLIDAYS, s_show_holidays);
}

// Parses a simple "H:MM" or "HH:MM" string into minutes-since-midnight.
// Avoids sscanf/atoi (pulls in libc bits that conflict with libpebble's link).
static int parse_hhmm_to_minutes(const char *s) {
    int h = 0, m = 0;
    const char *colon = strchr(s, ':');
    if (!colon) return -1;
    for (const char *p = s; p < colon; p++) {
        if (*p < '0' || *p > '9') return -1;
        h = h * 10 + (*p - '0');
    }
    if (colon == s) return -1;
    bool got_min = false;
    for (const char *p = colon + 1; *p; p++) {
        if (*p < '0' || *p > '9') break;
        m = m * 10 + (*p - '0');
        got_min = true;
    }
    if (!got_min || h > 23 || m > 59) return -1;
    return h * 60 + m;
}

static bool use_24h_clock(void) {
    if (s_time_format == 2) return true;
    if (s_time_format == 1) return false;
    return clock_is_24h_style();
}

static void format_clock_time(int minutes, char *out, size_t n) {
    int h = (minutes / 60) % 24;
    int m = minutes % 60;
    if (use_24h_clock()) {
        snprintf(out, n, "%02d:%02d", h, m);
    } else {
        int h12 = h % 12;
        if (h12 == 0) h12 = 12;
        snprintf(out, n, "%d:%02d", h12, m);
    }
}

static void save_weather(void) {
    persist_write_int(PKEY_TEMPERATURE, s_temperature);
    persist_write_string(PKEY_CONDITIONS, s_conditions);
    persist_write_int(PKEY_WEATHER_CODE, s_weather_code);
    persist_write_int(PKEY_CLOUD_COVER, s_cloud_cover);
    persist_write_bool(PKEY_HAVE_WEATHER, s_have_weather);
    persist_write_string(PKEY_SUNRISE, s_sunrise_str);
    persist_write_string(PKEY_SUNSET, s_sunset_str);
}

static void load_weather(void) {
    if (persist_exists(PKEY_TEMPERATURE))  s_temperature = persist_read_int(PKEY_TEMPERATURE);
    if (persist_exists(PKEY_WEATHER_CODE)) s_weather_code = persist_read_int(PKEY_WEATHER_CODE);
    if (persist_exists(PKEY_CLOUD_COVER))  s_cloud_cover = persist_read_int(PKEY_CLOUD_COVER);
    if (persist_exists(PKEY_HAVE_WEATHER)) s_have_weather = persist_read_bool(PKEY_HAVE_WEATHER);
    if (persist_exists(PKEY_CONDITIONS)) {
        persist_read_string(PKEY_CONDITIONS, s_conditions, sizeof(s_conditions));
    }
    if (persist_exists(PKEY_SUNRISE)) {
        persist_read_string(PKEY_SUNRISE, s_sunrise_str, sizeof(s_sunrise_str));
        int m = parse_hhmm_to_minutes(s_sunrise_str);
        if (m >= 0) s_sunrise_min = m;
    }
    if (persist_exists(PKEY_SUNSET)) {
        persist_read_string(PKEY_SUNSET, s_sunset_str, sizeof(s_sunset_str));
        int m = parse_hhmm_to_minutes(s_sunset_str);
        if (m >= 0) s_sunset_min = m;
    }
}

// ============================================================================
// WEATHER
// ============================================================================


// Same buckets as Pixel Town. The bar has no sky, so the weather only does
// one thing here: a wet or snowy ordinary night keeps people at home.
typedef enum { WCAT_CLEAR, WCAT_PARTLY, WCAT_CLOUDY, WCAT_RAIN, WCAT_SNOW, WCAT_STORM } WeatherCat;

static WeatherCat weather_category(int code) {
    if (code < 0) return WCAT_CLEAR;
    if (code <= 1) return WCAT_CLEAR;
    if (code == 2) return WCAT_PARTLY;
    if (code == 3) return WCAT_CLOUDY;
    if (code <= 48) return WCAT_CLOUDY;      // fog
    if (code <= 67) return WCAT_RAIN;        // drizzle, rain, freezing rain
    if (code <= 77) return WCAT_SNOW;
    if (code <= 82) return WCAT_RAIN;        // showers
    if (code <= 86) return WCAT_SNOW;        // snow showers
    return WCAT_STORM;
}

// ============================================================================
// LAYOUT CONSTANTS
// ============================================================================


// Three hand-tuned sets, not one scaled by a ratio, for the same reason as
// Pixel Town: the scene is pixel art, and the three platforms are different
// problems. The chrome (status plate, clock, bottom row) sits exactly where
// Pixel Town puts it, so the family reads as one family. What changes is the
// room underneath.
//
// Bands, top to bottom: pennants in the strip between the clock and the sign;
// the neon sign and TV; two shelves of bottles; the bartender's head and
// shoulders; the counter; the stools; and four or five standing rows. Each
// standing row's feet are 12px below the last, so a full house is a wall of
// heads all the way down to the bezel.
//
// People are the same size on every platform (7px wide, 35px tall standing).
// A wider screen holds more of them rather than bigger ones.

#if defined(PBL_PLATFORM_GABBRO)
  #define SCREEN_W        260
  #define SCREEN_H        260

  #define CLOCK_FONT      FONT_KEY_LECO_42_NUMBERS
  #define CLOCK_RECT_Y    58
  #define CLOCK_RECT_H    50
  #define STATUS_Y        38
  #define STATUS_PLATE_X  38
  #define STATUS_INSET    46
  #define DATE_FORMAT     "%a %b %d"
  #define CROWDROW_Y      216
  #define CROWDROW_FONT   FONT_KEY_GOTHIC_18_BOLD
  #define CROWDROW_TEXT_W 80
  #define CROWDROW_TEXT_H 20
  #define CROWD_GLYPH_INSET 52
  #define CROWD_TEXT_INSET  62
  #define WEATHER_RECT_W  56

  #define PENNANT_Y       109
  #define SIGN_X0         40
  #define SIGN_X1         158
  #define SIGN_Y0         114
  #define SIGN_Y1         130
  #define TV_X0           172
  #define TV_X1           218
  #define TV_Y0           112
  #define TV_Y1           134
  #define SHELF1_Y        146
  #define SHELF2_Y        162
  #define COUNTER_Y       182
  #define FLOOR_Y         202
  #define STOOL_X0        25
  #define STOOL_STEP      14
  #define STOOL_N         15
  #define STOOL_BASE_Y    212
  #define BARTENDER_MIN   44
  #define BARTENDER_MAX   210
  static const struct { int16_t x0, step; uint8_t n; int16_t fy; } STAND_ROWS[] = {
      {32, 14, 14, 214}, {20, 12, 19, 226}, {26, 12, 18, 238}, {32, 12, 17, 250},
  };

#elif defined(PBL_PLATFORM_EMERY)
  #define SCREEN_W        200
  #define SCREEN_H        228

  #define CLOCK_FONT      FONT_KEY_LECO_42_NUMBERS
  #define CLOCK_RECT_Y    20
  #define CLOCK_RECT_H    50
  #define STATUS_Y        2
  #define STATUS_PLATE_X  2
  #define STATUS_INSET    6
  #define DATE_FORMAT     "%a %b %d"
  #define CROWDROW_Y      206
  #define CROWDROW_FONT   FONT_KEY_GOTHIC_18_BOLD
  #define CROWDROW_TEXT_W 80
  #define CROWDROW_TEXT_H 20
  #define CROWD_GLYPH_INSET 14
  #define CROWD_TEXT_INSET  24
  #define WEATHER_RECT_W  52

  #define PENNANT_Y       71
  #define SIGN_X0         6
  #define SIGN_X1         134
  #define SIGN_Y0         77
  #define SIGN_Y1         93
  #define TV_X0           146
  #define TV_X1           194
  #define TV_Y0           75
  #define TV_Y1           97
  #define SHELF1_Y        108
  #define SHELF2_Y        125
  #define COUNTER_Y       146
  #define FLOOR_Y         166
  #define STOOL_X0        10
  #define STOOL_STEP      14
  #define STOOL_N         14
  #define STOOL_BASE_Y    178
  #define BARTENDER_MIN   6
  #define BARTENDER_MAX   186
  static const struct { int16_t x0, step; uint8_t n; int16_t fy; } STAND_ROWS[] = {
      {17, 14, 13, 180}, {6, 12, 16, 192}, {12, 12, 16, 204}, {4, 12, 17, 216}, {10, 12, 16, 228},
  };

#else
  // basalt — 144x168. The clock leaves 4px under its baseline before the sign,
  // so the pennants are three rows deep here, and the sign drops to the 1x
  // font for anything longer than a short name. Ten stools.
  #define SCREEN_W        144
  #define SCREEN_H        168

  #define CLOCK_FONT      FONT_KEY_LECO_32_BOLD_NUMBERS
  #define CLOCK_RECT_Y    18
  #define CLOCK_RECT_H    38
  #define STATUS_Y        2
  #define STATUS_PLATE_X  2
  #define STATUS_INSET    4
  #define DATE_FORMAT     "%a %d"     // no room for the month at 144px
  #define CROWDROW_Y      148
  #define CROWDROW_FONT   FONT_KEY_GOTHIC_14_BOLD
  #define CROWDROW_TEXT_W 64
  #define CROWDROW_TEXT_H 18
  #define CROWD_GLYPH_INSET 10
  #define CROWD_TEXT_INSET  18
  #define WEATHER_RECT_W  44

  #define PENNANT_Y       56
  #define SIGN_X0         4
  #define SIGN_X1         94
  #define SIGN_Y0         60
  #define SIGN_Y1         74
  #define TV_X0           102
  #define TV_X1           140
  #define TV_Y0           59
  #define TV_Y1           77
  #define SHELF1_Y        88
  #define SHELF2_Y        102
  #define COUNTER_Y       118
  #define FLOOR_Y         136
  #define STOOL_X0        9
  #define STOOL_STEP      14
  #define STOOL_N         10
  #define STOOL_BASE_Y    148
  #define BARTENDER_MIN   4
  #define BARTENDER_MAX   130
  static const struct { int16_t x0, step; uint8_t n; int16_t fy; } STAND_ROWS[] = {
      {16, 14, 9, 150}, {4, 12, 12, 160}, {10, 12, 11, 170}, {2, 12, 12, 180},
  };
#endif

#define STAND_ROW_COUNT ((int)(sizeof(STAND_ROWS) / sizeof(STAND_ROWS[0])))
#define SEAT_Y          (COUNTER_Y + 12)    // seated people's torsos end here
#define SEATED_HY       (COUNTER_Y - 6)     // ...so heads and shoulders clear the bar
#define BARTENDER_HY    (COUNTER_Y - 15)
#define MAX_PATRONS     96

// ============================================================================
// PIXEL / COLOUR PRIMITIVES
// ============================================================================


// Colours are carried as raw RGB triples rather than GColor so that darken()
// can step whole palette levels, the way Pixel Town does it. They convert to
// GColor only at the moment of drawing — and at that moment, with the bar
// shut, everything is taken down one level (s_lights_down).
typedef struct { uint8_t r, g, b; } RGB;

static bool s_lights_down = false;

static uint8_t sub85(uint8_t v) { return v >= 85 ? v - 85 : 0; }
static RGB darken(RGB c)  { return (RGB){ sub85(c.r), sub85(c.g), sub85(c.b) }; }

static GColor rgbc(RGB c) {
    if (s_lights_down) c = darken(c);
    return GColorFromRGB(c.r, c.g, c.b);
}

static const RGB BLACK = {0, 0, 0};
static const RGB WHITE = {255, 255, 255};
static const RGB BEER  = {255, 170, 0};
static const RGB FOAM  = {255, 255, 170};

static void fill_rect(GContext *ctx, int x0, int y0, int x1, int y1, RGB c) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    if (y1 > SCREEN_H - 1) y1 = SCREEN_H - 1;
    if (x1 < x0 || y1 < y0) return;
    graphics_context_set_fill_color(ctx, rgbc(c));
    graphics_fill_rect(ctx, GRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1), 0, GCornerNone);
}

// Width/height form, because sprites are specified that way.
static void box(GContext *ctx, int x, int y, int w, int h, RGB c) {
    if (w <= 0 || h <= 0) return;
    fill_rect(ctx, x, y, x + w - 1, y + h - 1, c);
}

static void px(GContext *ctx, int x, int y, RGB c) { box(ctx, x, y, 1, 1, c); }

// Same hash as Pixel Town: every term widened to uint32_t before multiplying.
static int hash3(int x, int y, int seed) {
    uint32_t h = (uint32_t)x * 374761393u
               + (uint32_t)y * 668265263u
               + (uint32_t)seed * 69069u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int)((h ^ (h >> 16)) & 0xFF);      // 0..255
}

// ============================================================================
// MINI FONT (3x5, variable width)
// ============================================================================


// Pixel Town's font, plus the three marks the neon sign needs (' % -).
// Bit i of each row is column i, leftmost first.
typedef struct { uint8_t w; uint8_t row[5]; } Glyph;

static const Glyph FONT_AZ[26] = {
    {3, {2, 5, 7, 5, 5}},        // A
    {3, {3, 5, 3, 5, 3}},        // B
    {3, {6, 1, 1, 1, 6}},        // C
    {3, {3, 5, 5, 5, 3}},        // D
    {3, {7, 1, 3, 1, 7}},        // E
    {3, {7, 1, 3, 1, 1}},        // F
    {3, {6, 1, 5, 5, 6}},        // G
    {3, {5, 5, 7, 5, 5}},        // H
    {3, {7, 2, 2, 2, 7}},        // I
    {3, {6, 4, 4, 5, 2}},        // J
    {3, {5, 5, 3, 5, 5}},        // K
    {3, {1, 1, 1, 1, 7}},        // L
    {5, {17, 27, 21, 17, 17}},   // M
    {4, {9, 11, 13, 9, 9}},      // N
    {3, {7, 5, 5, 5, 7}},        // O
    {3, {3, 5, 3, 1, 1}},        // P
    {3, {7, 5, 5, 7, 4}},        // Q
    {3, {3, 5, 3, 5, 5}},        // R
    {3, {6, 1, 2, 4, 3}},        // S
    {3, {7, 2, 2, 2, 2}},        // T
    {3, {5, 5, 5, 5, 7}},        // U
    {3, {5, 5, 5, 5, 2}},        // V
    {5, {17, 17, 21, 27, 17}},   // W
    {3, {5, 5, 2, 5, 5}},        // X
    {3, {5, 5, 2, 2, 2}},        // Y
    {3, {7, 4, 2, 1, 7}},        // Z
};

static const Glyph FONT_09[10] = {
    {3, {7, 5, 5, 5, 7}},        // 0
    {3, {2, 3, 2, 2, 7}},        // 1
    {3, {3, 4, 2, 1, 7}},        // 2
    {3, {7, 4, 6, 4, 7}},        // 3
    {3, {5, 5, 7, 4, 4}},        // 4
    {3, {7, 1, 3, 4, 3}},        // 5
    {3, {6, 1, 7, 5, 7}},        // 6
    {3, {7, 4, 2, 2, 2}},        // 7
    {3, {7, 5, 7, 5, 7}},        // 8
    {3, {7, 5, 7, 4, 3}},        // 9
};

static const Glyph FONT_SPACE = {1, {0, 0, 0, 0, 0}};
static const Glyph FONT_APOS  = {1, {1, 1, 0, 0, 0}};
static const Glyph FONT_DASH  = {3, {0, 0, 7, 0, 0}};

static const Glyph *glyph_for(char c) {
    if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
    if (c >= 'A' && c <= 'Z') return &FONT_AZ[c - 'A'];
    if (c >= '0' && c <= '9') return &FONT_09[c - '0'];
    if (c == '\'') return &FONT_APOS;
    if (c == '-') return &FONT_DASH;
    return &FONT_SPACE;
}

#define FONT_GAP 1

static int text_width(const char *s, int k) {
    int w = 0;
    for (const char *p = s; *p; p++) w += (glyph_for(*p)->w + FONT_GAP) * k;
    return w > 0 ? w - FONT_GAP * k : 0;
}

static void draw_text(GContext *ctx, const char *s, int x, int y, RGB c, int k) {
    for (const char *p = s; *p; p++) {
        const Glyph *g = glyph_for(*p);
        for (int j = 0; j < 5; j++) {
            for (int i = 0; i < g->w; i++) {
                if (g->row[j] & (1 << i)) box(ctx, x + i * k, y + j * k, k, k, c);
            }
        }
        x += (g->w + FONT_GAP) * k;
    }
}

// ============================================================================
// HOLIDAYS (Pixel Town's calendar, verbatim)
// ============================================================================


// The decorations follow Pixel Town exactly, so the family agrees on when it
// is Halloween. update_holiday() and its two helpers are copied unchanged;
// tests/test_crowd_logic.py checks they still match Pixel Town's text if a
// checkout of it is available next to this one.

typedef enum {
    HOL_NONE, HOL_VALENTINES, HOL_MEMORIAL, HOL_JULY4, HOL_LABOR,
    HOL_HALLOWEEN, HOL_THANKSGIVING, HOL_CHRISTMAS, HOL_NEW_YEAR
} Holiday;

static Holiday s_holiday = HOL_NONE;
static bool s_fireworks = false;      // Jul 4 / New Year, after dark only

static int first_weekday_of_month(int mday, int wday, int want) {
    int wd_of_1 = (((wday - (mday - 1)) % 7) + 7) % 7;
    return 1 + (((want - wd_of_1) % 7) + 7) % 7;
}

static int last_weekday_of_month(int mday, int wday, int want, int days_in_month) {
    int d = first_weekday_of_month(mday, wday, want);
    while (d + 7 <= days_in_month) d += 7;
    return d;
}

static void update_holiday(int cur_min, int sunrise_min, int sunset_min) {
    s_holiday = HOL_NONE;
    s_fireworks = false;
    if (!s_show_holidays) return;

    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (!t) return;
    int mon = t->tm_mon + 1;          // 1 = January
    int day = t->tm_mday;
    int wday = t->tm_wday;            // 0 = Sunday

    bool after_dark = (cur_min > sunset_min) || (cur_min < sunrise_min);

    switch (mon) {
        case 1:
            // The small hours of New Year's Day still belong to the party.
            if (day == 1 && cur_min < sunrise_min) {
                s_holiday = HOL_NEW_YEAR;
                s_fireworks = true;
            }
            break;
        case 2:
            if (day >= 11 && day <= 17) s_holiday = HOL_VALENTINES;
            break;
        case 5: {
            int monday = last_weekday_of_month(day, wday, 1, 31);
            if (day >= monday - 2 && day <= monday) s_holiday = HOL_MEMORIAL;
            break;
        }
        case 7:
            if (day >= 1 && day <= 7) {
                s_holiday = HOL_JULY4;
                if (after_dark) s_fireworks = true;
            }
            break;
        case 8: {
            // Labor Day's long weekend can open in AUGUST. The first Monday in
            // September falls anywhere from the 1st to the 7th, and when it is
            // the 1st or 2nd the Saturday and Sunday are Aug 30/31 — outside
            // the September branch entirely. Without this the whole weekend
            // collapsed to a single day in 2025, 2031 and 2036, and to two in
            // 2030. Memorial Day needs no equivalent: the last Monday in May
            // is never earlier than the 25th, so its weekend cannot leave May.
            if (day >= 30) {
                int wd_sep1 = (wday + (32 - day)) % 7;
                int monday = 1 + ((((1 - wd_sep1) % 7) + 7) % 7);
                if ((31 - day) + monday <= 2) s_holiday = HOL_LABOR;
            }
            break;
        }
        case 9: {
            int monday = first_weekday_of_month(day, wday, 1);
            if (day >= monday - 2 && day <= monday) s_holiday = HOL_LABOR;
            break;
        }
        case 10:
            s_holiday = HOL_HALLOWEEN;
            break;
        case 11: {
            int thu = first_weekday_of_month(day, wday, 4) + 21;
            if (day >= thu - 3 && day <= thu + 3) s_holiday = HOL_THANKSGIVING;
            break;
        }
        case 12:
            s_holiday = HOL_CHRISTMAS;
            // New Year's Eve after dark takes over, keeping the lights up.
            if (day == 31 && after_dark) {
                s_holiday = HOL_NEW_YEAR;
                s_fireworks = true;
            }
            break;
        default:
            break;
    }
}

// ============================================================================
// THE DRINKING CALENDAR
// ============================================================================


// Pixel Town's calendar decides the dressing. This one decides how busy the
// bar is, and it needs dates that calendar does not have: the Super Bowl,
// Mardi Gras (from Easter), the Derby, SantaCon and the night before
// Thanksgiving. Those need real date arithmetic across month and year
// boundaries — the night of Dec 31 runs into Jan 1 — so days are counted from
// 1970-01-01 rather than derived from today's weekday.

static int32_t days_from_civil(int y, int m, int d) {   // m = 1..12
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

static void civil_from_days(int32_t z, int *y, int *m, int *d) {
    z += 719468;
    int era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)yoe + era * 400 + (*m <= 2);
}

// 0 = Sunday. 1970-01-01 was a Thursday.
static int weekday_of(int32_t z) { return (int)(((z % 7) + 11) % 7); }

static int32_t nth_weekday(int y, int m, int dow, int n) {
    int32_t first = days_from_civil(y, m, 1);
    return first + (dow - weekday_of(first) + 7) % 7 + 7 * (n - 1);
}

static int32_t last_weekday(int y, int m, int dow) {
    int32_t end = (m == 12 ? days_from_civil(y + 1, 1, 1) : days_from_civil(y, m + 1, 1)) - 1;
    return end - (weekday_of(end) - dow + 7) % 7;
}

// Anonymous Gregorian algorithm.
static int32_t easter_sunday(int y) {
    int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4;
    int f = (b + 8) / 25, g = (b - f + 1) / 3;
    int h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4;
    int l = (32 + 2 * e + 2 * i - h - k) % 7;
    int m = (a + 11 * h + 22 * l) / 451;
    int mo = (h + l - 7 * m + 114) / 31, da = ((h + l - 7 * m + 114) % 31) + 1;
    return days_from_civil(y, mo, da);
}

// How a night's crowd builds, hour by hour from 6 AM to 6 AM the next day,
// as a share of that night's peak. Zero is shut. Every curve except NYE's is
// shut by 2 AM; New Year's runs an hour late.
typedef enum { CURVE_NORMAL, CURVE_STPAT, CURVE_DAY, CURVE_GAME, CURVE_NYE, CURVE_EVE, CURVE_QUIET } Curve;

static const int8_t CURVES[7][25] = {
    // 6a       9a         12p          3p           6p           9p             12a          3a
    {0,0,0,0,0,12,20,20,15,15,22,38,48,55,65,80,93,100,92,70,0,0,0,0,0},     // normal: opens 11
    {0,0,35,50,60,70,80,85,90,92,95,100,100,98,95,95,95,90,80,60,0,0,0,0,0}, // St Pat's: opens 8
    {0,0,0,0,0,30,50,65,75,85,90,95,100,100,95,90,90,85,75,55,0,0,0,0,0},    // all-day party
    {0,0,0,0,0,10,12,15,20,30,50,75,95,100,100,95,75,55,40,25,0,0,0,0,0},    // a 6:30 kickoff
    {0,0,0,0,0,10,12,12,15,18,22,30,40,50,60,75,90,100,100,85,50,0,0,0,0},   // NYE: shut at 3
    {0,0,0,0,0,10,12,12,12,15,25,40,50,60,75,90,100,100,95,75,0,0,0,0,0},    // a big night out
    {0,0,0,0,0,0,0,0,0,0,40,60,70,80,90,100,100,90,60,30,0,0,0,0,0},         // opens 4 for the regulars
};

typedef enum {
    NIGHT_PLAIN, NIGHT_STPAT, NIGHT_NYE, NIGHT_HALLOWEEN, NIGHT_SANTACON, NIGHT_XMAS,
    NIGHT_THANKS, NIGHT_SUPERBOWL, NIGHT_MADNESS, NIGHT_MARDIGRAS, NIGHT_USA,
    NIGHT_CINCO, NIGHT_DERBY
} NightKind;

typedef struct {
    int32_t day;
    const char *sign;        // as it reads on the neon sign
    const char *sign_short;  // when the long one will not fit
    int8_t peak;             // how full at the busiest hour, 0..100
    int8_t curve;
    int8_t kind;
} BigNight;

#define BIG_NIGHT_COUNT 18
static BigNight s_nights[BIG_NIGHT_COUNT];
static int s_nights_year = -1;

static void build_big_nights(int y) {
    int32_t easter = easter_sunday(y);
    int32_t thanks = nth_weekday(y, 11, 4, 4);
    int32_t oct31 = days_from_civil(y, 10, 31);
    const BigNight n[BIG_NIGHT_COUNT] = {
        {nth_weekday(y, 2, 0, 2), "SUPER BOWL", "GAME DAY", 92, CURVE_GAME, NIGHT_SUPERBOWL},
        {easter - 47, "MARDI GRAS", "MARDI GRAS", 85, CURVE_EVE, NIGHT_MARDIGRAS},
        {nth_weekday(y, 3, 4, 3), "MARCH MADNESS", "MADNESS", 75, CURVE_DAY, NIGHT_MADNESS},
        {days_from_civil(y, 3, 17), "ST PAT'S DAY", "ST PAT'S", 100, CURVE_STPAT, NIGHT_STPAT},
        {easter, "EASTER", "EASTER", 25, CURVE_QUIET, NIGHT_PLAIN},
        {nth_weekday(y, 5, 6, 1), "DERBY DAY", "DERBY", 80, CURVE_DAY, NIGHT_DERBY},
        {days_from_civil(y, 5, 5), "CINCO DE MAYO", "CINCO", 82, CURVE_DAY, NIGHT_CINCO},
        {last_weekday(y, 5, 1) - 1, "MEMORIAL DAY", "MEMORIAL", 84, CURVE_EVE, NIGHT_USA},
        {days_from_civil(y, 7, 4), "JULY 4TH", "JULY 4TH", 88, CURVE_DAY, NIGHT_USA},
        {nth_weekday(y, 9, 1, 1) - 1, "LABOR DAY", "LABOR DAY", 82, CURVE_EVE, NIGHT_USA},
        // The Saturday on or before the 31st. When the 31st IS a Saturday
        // this lands on the same day, and the higher-peak entry below wins.
        {oct31 - (weekday_of(oct31) + 1) % 7, "HALLOWEEN", "HALLOWEEN", 90, CURVE_EVE, NIGHT_HALLOWEEN},
        {oct31, "HALLOWEEN", "HALLOWEEN", 92, CURVE_EVE, NIGHT_HALLOWEEN},
        {thanks - 1, "BLACKOUT WED", "BLACKOUT", 100, CURVE_EVE, NIGHT_THANKS},
        {thanks, "THANKSGIVING", "TURKEY DAY", 30, CURVE_QUIET, NIGHT_THANKS},
        // SantaCon has no fixed date and varies by city; the second Saturday
        // of December is the usual pick.
        {nth_weekday(y, 12, 6, 2), "SANTACON", "SANTACON", 95, CURVE_DAY, NIGHT_SANTACON},
        {days_from_civil(y, 12, 24), "XMAS EVE", "XMAS EVE", 50, CURVE_NORMAL, NIGHT_XMAS},
        {days_from_civil(y, 12, 25), "MERRY XMAS", "XMAS", 22, CURVE_QUIET, NIGHT_XMAS},
        {days_from_civil(y, 12, 31), "NEW YEAR'S EVE", "NYE", 100, CURVE_NYE, NIGHT_NYE},
    };
    memcpy(s_nights, n, sizeof(n));
    s_nights_year = y;
}

static const BigNight *big_night_on(int32_t day) {
    int y, m, d;
    civil_from_days(day, &y, &m, &d);
    if (y != s_nights_year) build_big_nights(y);
    const BigNight *best = NULL;
    for (int i = 0; i < BIG_NIGHT_COUNT; i++) {
        if (s_nights[i].day == day && (!best || s_nights[i].peak > best->peak)) best = &s_nights[i];
    }
    return best;
}

// An ordinary night's peak by weekday, then by month. January is Dry
// January; December is office parties.
static const int8_t WEEKDAY_PEAK[7] = {45, 25, 30, 40, 55, 80, 88};   // Sun..Sat
static const int8_t MONTH_PCT[12] = {80, 90, 100, 100, 105, 105, 105, 105, 100, 100, 100, 105};

typedef struct {
    int32_t night;            // the date the night STARTED on
    int hm;                   // minutes since that date's midnight (to 1800)
    int peak, curve, kind;
    const char *sign, *sign_short;
    bool open;
    int level;                // 0..100
} BarState;

// The bar's state at one wall-clock minute. A bar night runs 6 AM to 6 AM, so
// 00:30 on Jan 1 belongs to New Year's Eve, not New Year's Day.
static void bar_state(int32_t today, int cur_min, WeatherCat cat, BarState *b) {
    int32_t night = today;
    int hm = cur_min;
    if (cur_min < 360) { night--; hm += 1440; }

    const BigNight *bn = big_night_on(night);
    int y, m, d;
    civil_from_days(night, &y, &m, &d);
    b->night = night;
    b->hm = hm;
    if (bn) {
        b->peak = bn->peak; b->curve = bn->curve; b->kind = bn->kind;
        b->sign = bn->sign; b->sign_short = bn->sign_short;
    } else {
        int p = WEEKDAY_PEAK[weekday_of(night)] * MONTH_PCT[m - 1] / 100;
        b->peak = p > 90 ? 90 : p;
        b->curve = CURVE_NORMAL; b->kind = NIGHT_PLAIN;
        b->sign = NULL; b->sign_short = NULL;
    }
    // Rain and snow keep people in on an ordinary night. Nobody skips
    // St. Patrick's because it is drizzling.
    if (b->peak < 90 && (cat == WCAT_RAIN || cat == WCAT_SNOW || cat == WCAT_STORM)) {
        b->peak = b->peak * 85 / 100;
    }

    const int8_t *c = CURVES[b->curve];
    int i = hm - 360, f = i / 60, fr = i % 60;
    int f1 = f + 1 > 24 ? 24 : f + 1;
    b->open = c[f] > 0;
    int v = b->open ? c[f] + (c[f1] - c[f]) * fr / 60 : 0;
    int lvl = b->peak * v / 100;
    b->level = b->open ? (lvl < 3 ? 3 : lvl) : 0;
}

// The busiest minute of a night, sampled every quarter hour, and the hour the
// bar first opens. Both read the same curves as bar_state(), so the bottom
// row can never promise a peak the scene does not show.
static int night_peak_minute(int32_t night, WeatherCat cat, int *level_out) {
    int best_m = 0, best_l = -1;
    for (int hm = 360; hm < 1800; hm += 15) {
        BarState b;
        if (hm < 1440) bar_state(night, hm, cat, &b);
        else bar_state(night + 1, hm - 1440, cat, &b);
        if (b.level > best_l) { best_l = b.level; best_m = hm; }
    }
    if (level_out) *level_out = best_l;
    return best_m % 1440;
}

static int opening_minute(int32_t day) {
    BarState b;
    bar_state(day, 720, WCAT_CLEAR, &b);
    const int8_t *c = CURVES[b.curve];
    int i = 0;
    while (i < 24 && c[i] == 0) i++;
    return (6 + i) * 60;
}

// ============================================================================
// THE CROWD
// ============================================================================


// Every slot in the room, seated or standing, gets a person for the night:
// skin, hair, clothes, and a hat if the night calls for one. They are dealt
// from the night's date, so the same people are in the same places all night
// and as the room fills they are joined, not replaced.

typedef struct {
    int16_t x, fy;
    uint8_t row, seat;
    RGB skin, hair, shirt, pants, hat_c;
    uint8_t bald, hat, number, beads;
} Patron;

enum { HAT_NONE, HAT_TOP, HAT_PARTY, HAT_WITCH, HAT_SANTA, HAT_DERBY };

static Patron s_crowd[MAX_PATRONS];
static int s_crowd_n = 0;
static uint32_t s_crowd_key = 0xFFFFFFFFu;

static const RGB SKIN[] = {{255,170,170}, {255,170,85}, {170,85,85}, {170,85,0}, {85,0,0}};
static const RGB HAIR[] = {{0,0,0}, {85,0,0}, {170,85,0}, {255,255,85}, {170,170,170}, {170,0,0}, {85,85,85}};
static const RGB SHIRT[] = {{0,85,255}, {255,85,85}, {255,255,255}, {0,170,85}, {170,85,255},
                            {255,170,0}, {85,85,85}, {0,170,170}, {255,85,170}, {85,170,0}};
static const RGB PANTS[] = {{0,0,85}, {85,85,85}, {85,0,0}, {0,85,85}};
#define PICK(a, h) (a[(h) % (sizeof(a) / sizeof(a[0]))])

static int hat_for(int kind, int *chance) {
    switch (kind) {
        case NIGHT_STPAT:     *chance = 60; return HAT_TOP;
        case NIGHT_NYE:       *chance = 75; return HAT_PARTY;
        case NIGHT_HALLOWEEN: *chance = 45; return HAT_WITCH;
        case NIGHT_SANTACON:  *chance = 95; return HAT_SANTA;
        case NIGHT_XMAS:      *chance = 30; return HAT_SANTA;
        case NIGHT_DERBY:     *chance = 55; return HAT_DERBY;
        default:              *chance = 0;  return HAT_NONE;
    }
}

static void deal_crowd(int32_t night, int kind) {
    uint32_t key = (uint32_t)night * 16u + (uint32_t)kind;
    if (key == s_crowd_key) return;
    s_crowd_key = key;
    s_crowd_n = 0;
    int seed = (int)night;

    // Seated first, then each standing row from the bar outward; inside a
    // row the order is shuffled, so a quiet night is a few scattered regulars
    // rather than the left end of the bar.
    for (int row = 0; row <= STAND_ROW_COUNT; row++) {
        int n = row == 0 ? STOOL_N : STAND_ROWS[row - 1].n;
        int start = s_crowd_n;
        for (int i = 0; i < n && s_crowd_n < MAX_PATRONS; i++) {
            Patron *p = &s_crowd[s_crowd_n++];
            memset(p, 0, sizeof(*p));
            p->row = row;
            p->seat = row == 0;
            p->x = row == 0 ? STOOL_X0 + i * STOOL_STEP - 3 : STAND_ROWS[row - 1].x0 + i * STAND_ROWS[row - 1].step - 3;
            p->fy = row == 0 ? SEAT_Y : STAND_ROWS[row - 1].fy;
        }
        for (int i = s_crowd_n - 1; i > start; i--) {
            int j = start + hash3(i, row, seed) % (i - start + 1);
            Patron t = s_crowd[i]; s_crowd[i] = s_crowd[j]; s_crowd[j] = t;
        }
    }
    for (int i = 0; i < s_crowd_n; i++) {
        Patron *p = &s_crowd[i];
        p->skin = PICK(SKIN, hash3(i, 1, seed));
        p->hair = PICK(HAIR, hash3(i, 2, seed));
        p->shirt = PICK(SHIRT, hash3(i, 3, seed));
        p->pants = PICK(PANTS, hash3(i, 4, seed));
        p->bald = hash3(i, 5, seed) < 30;
        if (!s_show_holidays) continue;
        int chance;
        int hat = hat_for(kind, &chance);
        if (hat && hash3(i, 6, seed) * 100 / 256 < chance) {
            static const RGB PARTY[] = {{255,85,85}, {85,170,255}, {255,255,85}, {85,255,85}};
            static const RGB DERBY[] = {{255,170,255}, {170,255,255}, {255,255,170}, {170,255,170}};
            p->hat = hat;
            p->hat_c = hat == HAT_PARTY ? PICK(PARTY, hash3(i, 7, seed))
                     : hat == HAT_WITCH ? (hash3(i, 7, seed) & 1 ? (RGB){85,0,85} : BLACK)
                     : PICK(DERBY, hash3(i, 7, seed));
        }
        if ((kind == NIGHT_SUPERBOWL || kind == NIGHT_MADNESS) && hash3(i, 8, seed) < 166) {
            bool home = hash3(i, 9, seed) & 1;
            p->shirt = kind == NIGHT_SUPERBOWL ? (home ? (RGB){0,0,170} : (RGB){170,0,0})
                                               : (home ? (RGB){255,85,0} : (RGB){0,0,170});
            p->number = 1 + hash3(i, 10, seed) % 9;
        }
        if (kind == NIGHT_MARDIGRAS && hash3(i, 11, seed) < 180) p->beads = 1;
    }
}

// How many of the room's slots are filled at a level: the square of it. Not
// linear, because the front rows are what read as "packed" and they are the
// last to fill. On a straight line (or the 1.5 power, tried first) a regular
// Friday at 80% already showed a wall of heads to the bezel and looked the
// same as Blackout Wednesday; squared it leaves the front two rows thin, and
// only the big nights close them.
static int crowd_count(int level) {
    int n = (s_crowd_n * level * level + 5000) / 10000;
    return n > s_crowd_n ? s_crowd_n : n;
}

// ============================================================================
// DRAWING: PEOPLE
// ============================================================================


static void draw_hat(GContext *ctx, const Patron *p, int x, int hy) {
    RGB k = p->hat_c, red = {255, 0, 0};
    switch (p->hat) {
        case HAT_TOP:
            box(ctx, x, hy, 7, 1, (RGB){0, 85, 0});
            box(ctx, x + 1, hy - 4, 5, 4, (RGB){0, 170, 85});
            box(ctx, x + 1, hy - 1, 5, 1, (RGB){255, 170, 0});
            break;
        case HAT_SANTA:
            box(ctx, x + 1, hy - 2, 5, 2, red);
            box(ctx, x + 2, hy - 3, 3, 1, red);
            px(ctx, x + 5, hy - 3, red);
            px(ctx, x + 6, hy - 2, WHITE);
            box(ctx, x, hy, 7, 1, WHITE);
            break;
        case HAT_PARTY:
            box(ctx, x + 1, hy - 1, 5, 1, k);
            box(ctx, x + 2, hy - 2, 3, 1, k);
            px(ctx, x + 3, hy - 3, k);
            px(ctx, x + 2, hy - 1, WHITE);
            px(ctx, x + 3, hy - 4, WHITE);
            break;
        case HAT_WITCH:
            box(ctx, x - 1, hy, 9, 1, BLACK);
            box(ctx, x + 1, hy - 2, 5, 2, k);
            box(ctx, x + 1, hy - 1, 5, 1, (RGB){255, 85, 0});
            box(ctx, x + 2, hy - 4, 3, 2, k);
            box(ctx, x + 3, hy - 6, 1, 2, k);
            px(ctx, x + 4, hy - 7, k);
            break;
        case HAT_DERBY:
            box(ctx, x - 2, hy + 1, 11, 1, k);
            box(ctx, x + 1, hy - 1, 5, 2, k);
            px(ctx, x + 5, hy - 1, (RGB){255, 85, 85});
            break;
    }
}

// Seen from behind, facing the bar. Light from the left: the right arm is a
// level darker. fy is the feet row, or 0 for someone seated (no legs).
static void draw_person(GContext *ctx, const Patron *p, int x, int hy, int fy, bool cheer) {
    RGB S = p->skin, H = p->hair, sh = p->shirt;
    int ty = hy + 5;
    box(ctx, x + 2, hy, 3, 1, p->bald ? S : H);
    box(ctx, x + 1, hy + 1, 5, 3, H);
    if (p->bald) box(ctx, x + 1, hy + 1, 5, 1, S);
    px(ctx, x, hy + 2, S);
    px(ctx, x + 6, hy + 2, S);
    box(ctx, x + 2, hy + 4, 3, 1, S);

    box(ctx, x + 1, ty, 5, 1, sh);
    box(ctx, x, ty + 1, cheer ? 6 : 7, 12, sh);
    box(ctx, x + 1, ty + 4, 1, 8, darken(sh));
    if (!cheer) {
        box(ctx, x + 6, ty + 1, 1, 12, darken(darken(sh)));
        px(ctx, x + 6, ty + 12, darken(S));
    }
    px(ctx, x, ty + 12, S);
    if (p->number) {
        char n[2] = {(char)('0' + p->number), 0};
        draw_text(ctx, n, x + 2, ty + 3, WHITE, 1);
    }
    if (p->beads) {
        static const RGB BEAD[] = {{170, 0, 255}, {0, 255, 85}, {255, 255, 0}};
        for (int i = 0; i < 5; i++) px(ctx, x + 1 + i, ty + (i % 4 ? 1 : 2), BEAD[i % 3]);
    }
    if (cheer) {
        box(ctx, x + 6, ty - 3, 1, 4, sh);
        px(ctx, x + 6, ty - 4, S);
        box(ctx, x + 5, ty - 8, 3, 4, BEER);
        box(ctx, x + 5, ty - 8, 3, 1, FOAM);
    }
    if (fy) {
        box(ctx, x + 1, ty + 13, 5, 1, BLACK);
        box(ctx, x + 1, ty + 14, 2, fy - ty - 15, p->pants);
        box(ctx, x + 4, ty + 14, 2, fy - ty - 15, p->pants);
        box(ctx, x + 1, fy - 1, 2, 2, BLACK);
        box(ctx, x + 4, fy - 1, 2, 2, BLACK);
    } else {
        box(ctx, x + 1, ty + 13, 5, 1, p->pants);
    }
    if (p->hat) draw_hat(ctx, p, x, hy);
}

static void draw_bartender(GContext *ctx, int bx, bool busy, int frame) {
    int hy = BARTENDER_HY;
    RGB skin = {255, 170, 85}, hair = {85, 0, 0};
    box(ctx, bx + 1, hy, 5, 5, skin);
    box(ctx, bx + 1, hy, 5, 1, hair);
    px(ctx, bx + 1, hy + 1, hair);
    px(ctx, bx + 5, hy + 1, hair);
    px(ctx, bx + 2, hy + 2, BLACK);
    px(ctx, bx + 4, hy + 2, BLACK);
    px(ctx, bx + 3, hy + 4, (RGB){170, 85, 85});
    box(ctx, bx, hy + 5, 7, 10, WHITE);
    box(ctx, bx + 1, hy + 6, 2, 9, (RGB){85, 85, 85});
    box(ctx, bx + 4, hy + 6, 2, 9, (RGB){85, 85, 85});
    px(ctx, bx + 3, hy + 5, (RGB){170, 0, 0});
    if (busy) {
        int u = frame & 1;
        box(ctx, bx + 7, hy + 3 - u, 2, 4, (RGB){170, 170, 170});
        px(ctx, bx + 7, hy + 3 - u, WHITE);
        box(ctx, bx + 6, hy + 7 - u, 2, 1, WHITE);
    }
}

// ============================================================================
// DRAWING: THE ROOM
// ============================================================================


static const RGB WALL      = {0, 0, 85};
static const RGB GLOW      = {85, 0, 85};      // the back-lit strip behind the bottles
static const RGB SHELF     = {170, 85, 0};
static const RGB SHELF_HI  = {255, 170, 85};
static const RGB BAR_TOP   = {170, 85, 0};
static const RGB BAR_FRONT = {85, 0, 0};
static const RGB RAIL      = {255, 170, 0};
static const RGB FLOOR_A   = {85, 0, 0};
static const RGB FLOOR_B   = {0, 0, 0};
static const RGB BOTTLES[] = {{0,170,85}, {170,85,0}, {255,170,0}, {85,0,170}, {0,85,170},
                              {255,255,170}, {170,0,0}, {85,170,255}};

static void draw_shelf(GContext *ctx, int y, int seed) {
    fill_rect(ctx, 0, y - 10, SCREEN_W - 1, y - 1, GLOW);
    for (int x = 2; x < SCREEN_W - 2; x += 4) {
        int h = 4 + hash3(x, y, seed) % 3;
        RGB c = PICK(BOTTLES, hash3(x, y + 1, seed));
        box(ctx, x, y - h, 3, h, c);
        box(ctx, x + 1, y - h - 2, 1, 2, c);
        px(ctx, x, y - h + 1, WHITE);
    }
    fill_rect(ctx, 0, y, SCREEN_W - 1, y + 1, SHELF);
    fill_rect(ctx, 0, y, SCREEN_W - 1, y, SHELF_HI);
}

static RGB neon_for(int kind) {
    switch (kind) {
        case NIGHT_STPAT:     return (RGB){85, 255, 85};
        case NIGHT_NYE:       return (RGB){255, 255, 85};
        case NIGHT_HALLOWEEN: case NIGHT_MADNESS: case NIGHT_THANKS: return (RGB){255, 170, 0};
        case NIGHT_SUPERBOWL: return (RGB){85, 255, 255};
        case NIGHT_MARDIGRAS: return (RGB){170, 85, 255};
        case NIGHT_USA:       return (RGB){85, 170, 255};
        case NIGHT_CINCO:     return (RGB){255, 85, 255};
        case NIGHT_DERBY:     return (RGB){255, 85, 170};
        default:              return (RGB){255, 85, 85};
    }
}

// The sign is the one thing in the room that has to be read, so it picks the
// biggest lettering that fits: the full name at 2x, the short name at 2x, then
// the full name at 1x — decided from text_width() on each platform.
static void draw_sign(GContext *ctx, const char *msg, const char *alt, RGB neon, bool lit) {
    fill_rect(ctx, SIGN_X0 - 1, SIGN_Y0 - 1, SIGN_X1 + 1, SIGN_Y1 + 1, lit ? darken(darken(neon)) : WALL);
    fill_rect(ctx, SIGN_X0 + 1, SIGN_Y0 + 1, SIGN_X1 - 1, SIGN_Y1 - 1, BLACK);
    fill_rect(ctx, SIGN_X0, SIGN_Y0, SIGN_X1, SIGN_Y0, neon);
    fill_rect(ctx, SIGN_X0, SIGN_Y1, SIGN_X1, SIGN_Y1, neon);
    fill_rect(ctx, SIGN_X0, SIGN_Y0, SIGN_X0, SIGN_Y1, neon);
    fill_rect(ctx, SIGN_X1, SIGN_Y0, SIGN_X1, SIGN_Y1, neon);
    if (!msg) return;
    int room = SIGN_X1 - SIGN_X0 - 6;
    const char *s = msg;
    int k = 2;
    if (text_width(s, 2) > room) s = alt ? alt : msg;
    if (text_width(s, 2) > room) { s = msg; k = 1; }
    if (text_width(s, 1) > room && alt) s = alt;
    int w = text_width(s, k), h = 5 * k;
    draw_text(ctx, s, (SIGN_X0 + SIGN_X1 + 1 - w) / 2, (SIGN_Y0 + SIGN_Y1 + 1 - h) / 2, neon, k);
}

typedef enum { TV_GAME, TV_HOOPS, TV_FIRE, TV_BALL_DROP } TvShow;

static void draw_tv(GContext *ctx, TvShow show, bool on, const BarState *b, int frame) {
    fill_rect(ctx, TV_X0, TV_Y0, TV_X1, TV_Y1, BLACK);
    int x0 = TV_X0 + 2, y0 = TV_Y0 + 2, x1 = TV_X1 - 2, y1 = TV_Y1 - 2;
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if (!on) { fill_rect(ctx, x0, y0, x1, y1, (RGB){0, 0, 0}); fill_rect(ctx, x0, y0, x1, y0, (RGB){85, 85, 85}); return; }
    switch (show) {
        case TV_FIRE:          // the yule log, for the quiet holidays
            fill_rect(ctx, x0, y0, x1, y1, BLACK);
            fill_rect(ctx, x0 + 4, y1 - 2, x1 - 4, y1 - 1, (RGB){85, 0, 0});
            for (int x = x0 + 5; x < x1 - 5; x += 3) {
                int fh = 3 + hash3(x, frame, 7) % (h / 2);
                box(ctx, x, y1 - 2 - fh, 2, fh, (x & 1) ? (RGB){255, 85, 0} : (RGB){255, 170, 0});
            }
            break;
        case TV_BALL_DROP: {
            fill_rect(ctx, x0, y0, x1, y1, (RGB){0, 0, 85});
            int cx = (x0 + x1) / 2;
            fill_rect(ctx, cx, y0 + 3, cx, y1, (RGB){85, 85, 85});
            bool down = b->hm >= 1440;
            int by = down ? y1 - 4 : y0 + 1;
            box(ctx, cx - 1, by, 3, 3, (RGB){170, 170, 170});
            px(ctx, cx, by, WHITE);
            if (down && b->hm < 1440 + 45) {
                int yy, mm, dd;
                civil_from_days(b->night, &yy, &mm, &dd);
                char yr[6];
                snprintf(yr, sizeof(yr), "%d", (yy + 1) % 10000);
                draw_text(ctx, yr, cx - text_width(yr, 1) / 2, y0 + 2, (RGB){255, 255, 85}, 1);
            }
            break;
        }
        case TV_HOOPS: {
            fill_rect(ctx, x0, y0, x1, y1, (RGB){170, 85, 0});
            fill_rect(ctx, x0, y0 + h / 4, x0 + 4, y1 - h / 4, (RGB){85, 0, 0});
            fill_rect(ctx, x1 - 4, y0 + h / 4, x1, y1 - h / 4, (RGB){85, 0, 0});
            fill_rect(ctx, (x0 + x1) / 2, y0, (x0 + x1) / 2, y1, (RGB){255, 170, 85});
            int bx = x0 + 6 + hash3(frame, 1, 3) % (w - 12);
            box(ctx, bx, y0 + 2 + hash3(frame, 2, 3) % (h - 5), 2, 2, (RGB){255, 85, 0});
            break;
        }
        default:               // the game: a field, the lines, the players
            fill_rect(ctx, x0, y0, x1, y1, (RGB){0, 170, 0});
            for (int x = x0 + 3; x <= x1; x += 6) fill_rect(ctx, x, y0, x, y1, (RGB){85, 170, 85});
            for (int i = 0; i < 8; i++) {
                int x = x0 + hash3(i, frame, 11) % w, y = y0 + 1 + hash3(i, frame, 12) % (h - 2);
                px(ctx, x, y, (i & 1) ? (RGB){255, 0, 0} : WHITE);
            }
            break;
    }
}

// Pennants across the strip between the clock and the sign, and lights along
// the top shelf. Decoration goes above the sign or on the shelves, never on
// the sign: the sign is what has to be read.
static void draw_pennants(GContext *ctx, const RGB *cols, int n) {
    for (int i = 0, x = 0; x < SCREEN_W; i++, x += 6) {
        RGB c = cols[i % n];
        box(ctx, x, PENNANT_Y, 5, 1, c);
        box(ctx, x + 1, PENNANT_Y + 1, 3, 1, c);
        px(ctx, x + 2, PENNANT_Y + 2, c);
    }
}

static void draw_string_lights(GContext *ctx, int y, int frame) {
    static const RGB L[] = {{255, 0, 0}, {255, 255, 0}, {85, 170, 255}, {0, 255, 0}};
    fill_rect(ctx, 0, y, SCREEN_W - 1, y, (RGB){0, 85, 0});
    for (int x = 2; x < SCREEN_W; x += 5) px(ctx, x, y + 1, L[(x / 5 + frame) % 4]);
}

static void draw_shelf_motifs(GContext *ctx, int kind, Holiday hol) {
    int y = SHELF1_Y;
    for (int x = 14; x < SCREEN_W - 10; x += 46) {
        if (kind == NIGHT_STPAT) {
            RGB g = {85, 255, 85};
            fill_rect(ctx, x, y - 7, x + 6, y - 1, GLOW);
            px(ctx, x + 2, y - 5, g); px(ctx, x + 4, y - 5, g); px(ctx, x + 3, y - 6, g);
            px(ctx, x + 3, y - 4, g); px(ctx, x + 3, y - 3, (RGB){0, 170, 0}); px(ctx, x + 3, y - 2, (RGB){0, 170, 0});
        } else if (hol == HOL_HALLOWEEN || kind == NIGHT_HALLOWEEN) {
            fill_rect(ctx, x, y - 7, x + 6, y - 1, GLOW);
            box(ctx, x + 1, y - 5, 5, 4, (RGB){255, 85, 0});
            px(ctx, x + 3, y - 6, (RGB){0, 85, 0});
            px(ctx, x + 2, y - 4, BLACK); px(ctx, x + 4, y - 4, BLACK);
        } else if (hol == HOL_VALENTINES) {
            RGB r = {255, 0, 85};
            fill_rect(ctx, x, y - 7, x + 6, y - 1, GLOW);
            box(ctx, x + 1, y - 6, 2, 1, r); box(ctx, x + 4, y - 6, 2, 1, r);
            box(ctx, x + 1, y - 5, 5, 1, r); box(ctx, x + 2, y - 4, 3, 1, r); px(ctx, x + 3, y - 3, r);
        }
    }
}

static void draw_decorations(GContext *ctx, const BarState *b, int frame) {
    if (!s_show_holidays) return;
    static const RGB P_STPAT[] = {{0, 170, 85}, {255, 255, 255}, {255, 85, 0}};
    static const RGB P_GOLD[]  = {{255, 255, 85}, {170, 170, 170}};
    static const RGB P_SPOOK[] = {{255, 85, 0}, {85, 0, 85}};
    static const RGB P_FALL[]  = {{170, 85, 0}, {255, 170, 0}, {85, 0, 0}};
    static const RGB P_USA[]   = {{255, 0, 0}, {255, 255, 255}, {0, 0, 170}};
    static const RGB P_CINCO[] = {{255, 85, 255}, {85, 255, 85}, {255, 255, 85}, {85, 170, 255}, {255, 85, 0}};
    static const RGB P_MARDI[] = {{170, 0, 255}, {0, 170, 0}, {255, 170, 0}};
    static const RGB P_LOVE[]  = {{255, 0, 85}, {255, 255, 255}};

    // The bar's own big night takes the pennants; otherwise Pixel Town's
    // calendar does. December's lights stay up under both.
    switch (b->kind) {
        case NIGHT_STPAT:     draw_pennants(ctx, P_STPAT, 3); break;
        case NIGHT_NYE:       draw_pennants(ctx, P_GOLD, 2);  break;
        case NIGHT_HALLOWEEN: draw_pennants(ctx, P_SPOOK, 2); break;
        case NIGHT_THANKS:    draw_pennants(ctx, P_FALL, 3);  break;
        case NIGHT_USA:       draw_pennants(ctx, P_USA, 3);   break;
        case NIGHT_CINCO:     draw_pennants(ctx, P_CINCO, 5); break;
        case NIGHT_MARDIGRAS: draw_pennants(ctx, P_MARDI, 3); break;
        default:
            switch (s_holiday) {
                case HOL_VALENTINES:   draw_pennants(ctx, P_LOVE, 2);  break;
                case HOL_MEMORIAL: case HOL_JULY4: case HOL_LABOR: draw_pennants(ctx, P_USA, 3); break;
                case HOL_HALLOWEEN:    draw_pennants(ctx, P_SPOOK, 2); break;
                case HOL_THANKSGIVING: draw_pennants(ctx, P_FALL, 3);  break;
                case HOL_NEW_YEAR:     draw_pennants(ctx, P_GOLD, 2);  break;
                default: break;
            }
    }
    if (s_holiday == HOL_CHRISTMAS || s_holiday == HOL_NEW_YEAR ||
        b->kind == NIGHT_SANTACON || b->kind == NIGHT_XMAS) {
        draw_string_lights(ctx, SHELF1_Y + 2, frame);
    }
    draw_shelf_motifs(ctx, b->kind, s_holiday);
}

static void draw_confetti(GContext *ctx, int frame) {
    static const RGB C[] = {{255, 255, 85}, {255, 85, 85}, {85, 170, 255}, {255, 255, 255}, {85, 255, 85}};
    for (int i = 0; i < SCREEN_W / 3; i++) {
        int x = hash3(i, 1, 99) * SCREEN_W / 256;
        int y = PENNANT_Y + (hash3(i, 2, 99) * (SCREEN_H - PENNANT_Y) / 256 + frame * 7) % (SCREEN_H - PENNANT_Y);
        px(ctx, x, y, C[i % 5]);
    }
}

static void draw_room(GContext *ctx, const BarState *b, int frame) {
    int seed = (int)b->night;
    fill_rect(ctx, 0, 0, SCREEN_W - 1, COUNTER_Y - 1, WALL);
    draw_shelf(ctx, SHELF1_Y, seed);
    draw_shelf(ctx, SHELF2_Y, seed + 1);
    for (int x = SCREEN_W - 2; x > TV_X0 - 4 && x > 0; x -= 4) {    // clean glasses under the TV
        box(ctx, x - 2, SHELF1_Y - 3, 2, 3, (RGB){170, 255, 255});
    }

    const char *msg, *alt = NULL;
    bool last_call = b->open && b->hm >= 25 * 60 + 30 && b->curve != CURVE_NYE;
    if (!b->open) msg = "CLOSED";
    else if (last_call) msg = "LAST CALL";
    else if (b->sign) { msg = b->sign; alt = b->sign_short; }
    else msg = b->level >= 85 ? "PACKED" : "OPEN";
    bool keep = s_lights_down;
    s_lights_down = false;                       // the sign never dims
    draw_sign(ctx, msg, alt, b->open ? neon_for(b->kind) : (RGB){255, 0, 0}, true);
    s_lights_down = keep;

    TvShow show = b->kind == NIGHT_NYE ? TV_BALL_DROP
                : b->curve == CURVE_QUIET || b->kind == NIGHT_XMAS ? TV_FIRE
                : b->kind == NIGHT_MADNESS ? TV_HOOPS : TV_GAME;
    draw_tv(ctx, show, b->open, b, frame);

    if (b->open) {
        int span = BARTENDER_MAX - BARTENDER_MIN;
        draw_bartender(ctx, BARTENDER_MIN + hash3(frame, 3, seed) * span / 256, b->level > 45, frame);
    }

    // The counter, its brass foot rail, and the floorboards.
    fill_rect(ctx, 0, COUNTER_Y, SCREEN_W - 1, COUNTER_Y + 2, BAR_TOP);
    fill_rect(ctx, 0, COUNTER_Y, SCREEN_W - 1, COUNTER_Y, SHELF_HI);
    fill_rect(ctx, 0, COUNTER_Y + 3, SCREEN_W - 1, FLOOR_Y - 1, BAR_FRONT);
    for (int x = 0; x < SCREEN_W; x += 10) {
        fill_rect(ctx, x, COUNTER_Y + 5, x, FLOOR_Y - 6, BLACK);
        fill_rect(ctx, x + 1, COUNTER_Y + 5, x + 8, COUNTER_Y + 5, SHELF);
    }
    fill_rect(ctx, 0, FLOOR_Y - 4, SCREEN_W - 1, FLOOR_Y - 4, RAIL);
    for (int y = FLOOR_Y; y < SCREEN_H; y += 4) {
        fill_rect(ctx, 0, y, SCREEN_W - 1, y + 3, ((y - FLOOR_Y) / 4) & 1 ? FLOOR_A : FLOOR_B);
        for (int x = (y * 7) % 23; x < SCREEN_W; x += 23) px(ctx, x, y + 1, BLACK);
    }

    for (int i = 0; i < STOOL_N; i++) {
        int cx = STOOL_X0 + i * STOOL_STEP;
        box(ctx, cx - 3, SEAT_Y, 7, 2, (RGB){170, 0, 0});
        box(ctx, cx - 3, SEAT_Y, 7, 1, (RGB){255, 85, 85});
        box(ctx, cx, SEAT_Y + 2, 1, STOOL_BASE_Y - SEAT_Y - 2, (RGB){170, 170, 170});
        box(ctx, cx - 2, SEAT_Y + 10, 5, 1, (RGB){170, 170, 170});
        box(ctx, cx - 2, STOOL_BASE_Y, 5, 1, (RGB){85, 85, 85});
    }
}

static void draw_crowd(GContext *ctx, const BarState *b, int frame) {
    deal_crowd(b->night, b->kind);
    int n = b->open ? crowd_count(b->level) : 0;
    bool midnight = b->kind == NIGHT_NYE && b->hm >= 1439 && b->hm < 1440 + 15;
    // Up to one in five raise a glass on a packed night, one in fifteen on a
    // quiet one; a different handful every minute. At midnight on NYE, all.
    int cheer_cut = 4 + b->level * 48 / 100;
    for (int row = 0; row <= STAND_ROW_COUNT; row++) {
        for (int i = 0; i < n; i++) {
            const Patron *p = &s_crowd[i];
            if (p->row != row) continue;
            bool cheer = midnight || hash3(i, frame, 21) < cheer_cut;
            if (p->seat) {
                if (!cheer) {
                    box(ctx, p->x + 7, COUNTER_Y - 4, 2, 4, BEER);
                    box(ctx, p->x + 7, COUNTER_Y - 4, 2, 1, FOAM);
                }
                draw_person(ctx, p, p->x, SEATED_HY, 0, cheer);
            } else {
                int bob = b->level > 65 && hash3(i, frame, 22) < 90 ? 1 : 0;
                draw_person(ctx, p, p->x, p->fy - 35 - bob, p->fy - bob, cheer);
            }
        }
    }
    if (midnight && s_show_holidays) draw_confetti(ctx, frame);
}

// ============================================================================
// DRAWING: UI TEXT (time / battery / weather / crowd)
// ============================================================================


static void draw_label_outlined(GContext *ctx, const char *text, GFont font, GRect rect,
                                GTextAlignment align, GColor color, int r) {
    graphics_context_set_text_color(ctx, GColorBlack);
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if ((dx == 0 && dy == 0) || (dx * dx + dy * dy) > r * r) continue;
            GRect o = rect;
            o.origin.x += dx;
            o.origin.y += dy;
            graphics_draw_text(ctx, text, font, o, GTextOverflowModeTrailingEllipsis, align, NULL);
        }
    }
    graphics_context_set_text_color(ctx, color);
    graphics_draw_text(ctx, text, font, rect, GTextOverflowModeTrailingEllipsis, align, NULL);
}

static void draw_label(GContext *ctx, const char *text, GFont font, GRect rect,
                       GTextAlignment align, GColor color) {
    GRect shadow = rect;
    shadow.origin.x += 1;
    shadow.origin.y += 1;
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, text, font, shadow, GTextOverflowModeTrailingEllipsis, align, NULL);
    graphics_context_set_text_color(ctx, color);
    graphics_draw_text(ctx, text, font, rect, GTextOverflowModeTrailingEllipsis, align, NULL);
}

static void draw_battery_icon(GContext *ctx, GPoint origin) {
    GColor c = GColorGreen;
    if (s_battery_level <= 20) c = GColorRed;
    else if (s_battery_level <= 40) c = GColorYellow;

    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_draw_rect(ctx, GRect(origin.x, origin.y, 16, 8));
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_rect(ctx, GRect(origin.x + 16, origin.y + 2, 2, 4), 0, GCornerNone);

    int fill_w = (14 * s_battery_level) / 100;
    graphics_context_set_fill_color(ctx, c);
    graphics_fill_rect(ctx, GRect(origin.x + 1, origin.y + 1, fill_w, 6), 0, GCornerNone);
}

// The crowd row's mark: a pint glass filled to the current level. It takes
// the place of Pixel Town's sun glyph, at the same spot.
static void draw_pint_glyph(GContext *ctx, GPoint c, int level) {
    int x = c.x - 4, y = c.y - 6;
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_rect(ctx, GRect(x - 1, y - 1, 11, 15), 0, GCornerNone);
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_rect(ctx, GRect(x, y, 1, 13), 0, GCornerNone);
    graphics_fill_rect(ctx, GRect(x + 8, y, 1, 13), 0, GCornerNone);
    graphics_fill_rect(ctx, GRect(x, y + 12, 9, 1), 0, GCornerNone);
    int fill = (level * 11 + 50) / 100;
    if (fill > 0) {
        graphics_context_set_fill_color(ctx, GColorChromeYellow);
        graphics_fill_rect(ctx, GRect(x + 1, y + 12 - fill, 7, fill), 0, GCornerNone);
        graphics_context_set_fill_color(ctx, GColorPastelYellow);
        graphics_fill_rect(ctx, GRect(x + 1, y + 12 - fill, 7, 1), 0, GCornerNone);
    }
}

static void format_hour(int minutes, char *out, size_t n) {
    int h = (minutes / 60) % 24, m = minutes % 60;
    if (use_24h_clock()) { snprintf(out, n, "%02d:%02d", h, m); return; }
    int h12 = h % 12 ? h % 12 : 12;
    if (m) snprintf(out, n, "%d:%02d%s", h12, m, h < 12 ? "am" : "pm");
    else snprintf(out, n, "%d%s", h12, h < 12 ? "am" : "pm");
}

static void draw_ui(GContext *ctx, GRect bounds, const BarState *b, int32_t today, WeatherCat cat) {
    int w = bounds.size.w;

    {
        GRect plate = GRect(STATUS_PLATE_X, STATUS_Y - 1, w - 2 * STATUS_PLATE_X, 18);
        graphics_context_set_fill_color(ctx, GColorBlack);
        graphics_fill_rect(ctx, plate, 3, GCornersAll);
        graphics_context_set_stroke_color(ctx, GColorFromRGB(170, 170, 170));
        graphics_draw_round_rect(ctx, plate, 3);
    }

    if (s_show_battery) {
        draw_battery_icon(ctx, GPoint(STATUS_INSET, STATUS_Y + 4));
        static char batt_buf[6];
        snprintf(batt_buf, sizeof(batt_buf), "%d%%", s_battery_level);
        draw_label(ctx, batt_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                   GRect(STATUS_INSET + 22, STATUS_Y, 40, 16), GTextAlignmentLeft, GColorWhite);
    }

    if (s_show_weather) {
        static char weather_buf[24];
        char unit = s_temp_unit ? 'F' : 'C';
        if (s_have_weather) {
            snprintf(weather_buf, sizeof(weather_buf), "%d°%c", s_temperature, unit);
        } else {
            snprintf(weather_buf, sizeof(weather_buf), "--°%c", unit);
        }
        draw_label(ctx, weather_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                   GRect(w - WEATHER_RECT_W - STATUS_INSET, STATUS_Y, WEATHER_RECT_W, 16),
                   GTextAlignmentRight, GColorWhite);
    }

    {
        time_t dn = time(NULL);
        struct tm *dt = localtime(&dn);
        static char date_buf[16];
        if (dt) strftime(date_buf, sizeof(date_buf), DATE_FORMAT, dt);
        draw_label(ctx, date_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                   GRect(0, STATUS_Y, w, 16), GTextAlignmentCenter, GColorWhite);
    }

    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    static char time_buf[8];
    if (t) format_clock_time(t->tm_hour * 60 + t->tm_min, time_buf, sizeof(time_buf));
    draw_label_outlined(ctx, time_buf, fonts_get_system_font(CLOCK_FONT),
                        GRect(0, CLOCK_RECT_Y, w, CLOCK_RECT_H), GTextAlignmentCenter,
                        GColorWhite, 2);

    if (s_show_crowd) {
        // Left: how full it is now. Right: when tonight peaks — or, with the
        // doors shut, when they open; and in the last half hour, last call.
        static char now_buf[8], when_buf[20], hr[10];
        if (b->open) snprintf(now_buf, sizeof(now_buf), "%d%%", b->level);
        else snprintf(now_buf, sizeof(now_buf), "--");
        int peak_level;
        if (!b->open) {
            format_hour(opening_minute(b->hm >= 1440 ? today : b->night), hr, sizeof(hr));
            snprintf(when_buf, sizeof(when_buf), "opens %s", hr);
        } else if (b->hm >= 25 * 60 + 30 && b->curve != CURVE_NYE) {
            snprintf(when_buf, sizeof(when_buf), "last call");
        } else {
            format_hour(night_peak_minute(b->night, cat, &peak_level), hr, sizeof(hr));
            snprintf(when_buf, sizeof(when_buf), "peak %s", hr);
        }
        int row_y = CROWDROW_Y;
        draw_pint_glyph(ctx, GPoint(CROWD_GLYPH_INSET, row_y + 9), b->level);
        draw_label_outlined(ctx, now_buf, fonts_get_system_font(CROWDROW_FONT),
                            GRect(CROWD_TEXT_INSET, row_y, CROWDROW_TEXT_W, CROWDROW_TEXT_H),
                            GTextAlignmentLeft, GColorWhite, 1);
        draw_label_outlined(ctx, when_buf, fonts_get_system_font(CROWDROW_FONT),
                            GRect(w - CROWD_GLYPH_INSET + 4 - CROWDROW_TEXT_W, row_y,
                                  CROWDROW_TEXT_W, CROWDROW_TEXT_H),
                            GTextAlignmentRight, GColorWhite, 1);
    }
}

// ============================================================================
// MAIN CANVAS UPDATE
// ============================================================================


static void canvas_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);

    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    int cur_min = t ? (t->tm_hour * 60 + t->tm_min) : 0;
    int32_t today = t ? days_from_civil(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday) : 0;

    WeatherCat cat = weather_category(s_weather_code);   // -1 (no data yet) is clear
    update_holiday(cur_min, s_sunrise_min, s_sunset_min);

    BarState b;
    bar_state(today, cur_min, cat, &b);

    s_lights_down = !b.open;
    draw_room(ctx, &b, s_frame);
    draw_decorations(ctx, &b, s_frame);
    draw_crowd(ctx, &b, s_frame);
    s_lights_down = false;

    draw_ui(ctx, bounds, &b, today, cat);
}

// ============================================================================
// TIME / TICK
// ============================================================================


static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
    s_frame++;

    if (tick_time->tm_min % 30 == 0) {
        DictionaryIterator *iter;
        if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
            dict_write_uint8(iter, MESSAGE_KEY_REQUEST_WEATHER, 1);
            app_message_outbox_send();
        }
    }

    if (s_canvas_layer) layer_mark_dirty(s_canvas_layer);
}

// ============================================================================
// APPMESSAGE (weather + sunrise/sunset + settings)
// ============================================================================


static bool read_setting_int(DictionaryIterator *it, uint32_t key, int *out, int lo, int hi) {
    Tuple *t = dict_find(it, key);
    if (!t) return false;
    int v;
    if (t->type == TUPLE_CSTRING) {
        const char *s = t->value->cstring;
        v = (s && *s) ? (*s - '0') : lo;
    } else {
        v = (int)t->value->int32;
    }
    if (v < lo || v > hi) v = lo;
    *out = v;
    return true;
}

static bool read_setting_bool(DictionaryIterator *it, uint32_t key, bool *out) {
    int v = 0;
    if (!read_setting_int(it, key, &v, 0, 1)) return false;
    *out = (v != 0);
    return true;
}

static void inbox_received_callback(DictionaryIterator *iterator, void *context) {
    Tuple *temp_tuple = dict_find(iterator, MESSAGE_KEY_TEMPERATURE);
    Tuple *cond_tuple = dict_find(iterator, MESSAGE_KEY_CONDITIONS);
    Tuple *code_tuple = dict_find(iterator, MESSAGE_KEY_WEATHER_CODE);
    Tuple *cover_tuple = dict_find(iterator, MESSAGE_KEY_CLOUD_COVER);
    Tuple *sunrise_tuple = dict_find(iterator, MESSAGE_KEY_SUNRISE);
    Tuple *sunset_tuple = dict_find(iterator, MESSAGE_KEY_SUNSET);

    if (temp_tuple) s_temperature = (int)temp_tuple->value->int32;
    if (cond_tuple) {
        strncpy(s_conditions, cond_tuple->value->cstring, sizeof(s_conditions) - 1);
        s_conditions[sizeof(s_conditions) - 1] = '\0';
    }
    if (code_tuple) s_weather_code = (int)code_tuple->value->int32;
    if (cover_tuple) {
        int c = (int)cover_tuple->value->int32;
        s_cloud_cover = (c < 0) ? 0 : (c > 100 ? 100 : c);
    }
    if (temp_tuple || cond_tuple) s_have_weather = true;

    if (sunrise_tuple) {
        strncpy(s_sunrise_str, sunrise_tuple->value->cstring, sizeof(s_sunrise_str) - 1);
        s_sunrise_str[sizeof(s_sunrise_str) - 1] = '\0';
        int mins = parse_hhmm_to_minutes(s_sunrise_str);
        if (mins >= 0) s_sunrise_min = mins;
    }
    if (sunset_tuple) {
        strncpy(s_sunset_str, sunset_tuple->value->cstring, sizeof(s_sunset_str) - 1);
        s_sunset_str[sizeof(s_sunset_str) - 1] = '\0';
        int mins = parse_hhmm_to_minutes(s_sunset_str);
        if (mins >= 0) s_sunset_min = mins;
    }

    // Clay sends toggles as ints but selects as strings, so accept either.
    bool settings_changed = false;
    bool holidays_before = s_show_holidays;
    settings_changed |= read_setting_int(iterator, MESSAGE_KEY_TempUnit, &s_temp_unit, 0, 1);
    settings_changed |= read_setting_int(iterator, MESSAGE_KEY_TimeFormat, &s_time_format, 0, 2);
    settings_changed |= read_setting_bool(iterator, MESSAGE_KEY_ShowBattery, &s_show_battery);
    settings_changed |= read_setting_bool(iterator, MESSAGE_KEY_ShowCrowd, &s_show_crowd);
    settings_changed |= read_setting_bool(iterator, MESSAGE_KEY_ShowWeather, &s_show_weather);
    settings_changed |= read_setting_bool(iterator, MESSAGE_KEY_ShowHolidays, &s_show_holidays);
    if (settings_changed) save_settings();
    // Hats are dealt with the crowd, so a changed toggle has to re-deal it.
    if (holidays_before != s_show_holidays) s_crowd_key = 0xFFFFFFFFu;
    if (temp_tuple || cond_tuple || code_tuple || cover_tuple ||
        sunrise_tuple || sunset_tuple) {
        save_weather();
    }

    if (s_canvas_layer) layer_mark_dirty(s_canvas_layer);
}

static void inbox_dropped_callback(AppMessageResult reason, void *context) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Message dropped: %d", reason);
}

static void outbox_failed_callback(DictionaryIterator *iterator, AppMessageResult reason, void *context) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Outbox send failed: %d", reason);
}

static void outbox_sent_callback(DictionaryIterator *iterator, void *context) {}

// ============================================================================
// BATTERY
// ============================================================================


static void battery_callback(BatteryChargeState state) {
    s_battery_level = state.charge_percent;
    if (s_canvas_layer) layer_mark_dirty(s_canvas_layer);
}

// ============================================================================
// WINDOW LIFECYCLE
// ============================================================================


static void main_window_load(Window *window) {
    Layer *window_layer = window_get_root_layer(window);
    GRect bounds = layer_get_bounds(window_layer);

    s_canvas_layer = layer_create(bounds);
    layer_set_update_proc(s_canvas_layer, canvas_update_proc);
    layer_add_child(window_layer, s_canvas_layer);
}

static void main_window_unload(Window *window) {
    layer_destroy(s_canvas_layer);
    // The tick handler guards on this pointer, so it has to actually become
    // null — otherwise a tick landing between unload and deinit marks a freed
    // layer dirty.
    s_canvas_layer = NULL;
}

// ============================================================================
// APP LIFECYCLE
// ============================================================================


static void init(void) {
    load_settings();
    load_weather();
    s_frame = (int)(time(NULL) / 60);

    s_main_window = window_create();
    window_set_background_color(s_main_window, GColorBlack);
    window_set_window_handlers(s_main_window, (WindowHandlers) {
        .load = main_window_load,
        .unload = main_window_unload,
    });
    window_stack_push(s_main_window, true);

    tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
    battery_state_service_subscribe(battery_callback);
    battery_callback(battery_state_service_peek());

    app_message_register_inbox_received(inbox_received_callback);
    app_message_register_inbox_dropped(inbox_dropped_callback);
    app_message_register_outbox_failed(outbox_failed_callback);
    app_message_register_outbox_sent(outbox_sent_callback);
    app_message_open(256, 256);
}

static void deinit(void) {
    tick_timer_service_unsubscribe();
    battery_state_service_unsubscribe();
    window_destroy(s_main_window);
}

int main(void) {
    init();
    app_event_loop();
    deinit();
    return 0;
}
