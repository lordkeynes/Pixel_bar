/* Host stand-in for <pebble.h>, used only by tools/preview.py.
 *
 * Just enough of the SDK for src/c/main.c to compile natively: fills land in
 * a 64-colour frame buffer, text calls are logged for preview.py to letter,
 * and time() reads a settable global so any date and minute can be drawn. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

typedef struct { uint8_t argb; } GColor;
typedef struct { int16_t x, y; } GPoint;
typedef struct { int16_t w, h; } GSize;
typedef struct { GPoint origin; GSize size; } GRect;
typedef struct GContext GContext;
typedef struct Layer Layer;
typedef struct Window Window;
typedef struct DictionaryIterator DictionaryIterator;
typedef const char *GFont;
typedef int GTextAlignment, GTextOverflowMode, GCornerMask, TimeUnits, AppMessageResult;
typedef struct { uint8_t charge_percent; } BatteryChargeState;
typedef struct { void (*load)(Window *); void (*unload)(Window *); } WindowHandlers;
typedef struct { int type; union { int32_t int32; char cstring[1]; } *value; } Tuple;

#define GRect(x, y, w, h) ((GRect){{(x), (y)}, {(w), (h)}})
#define GPoint(x, y) ((GPoint){(x), (y)})
#define GColorFromRGB(r, g, b) ((GColor){(uint8_t)(0xC0 | (((r) / 85) << 4) | (((g) / 85) << 2) | ((b) / 85))})
#define GColorBlack        GColorFromRGB(0, 0, 0)
#define GColorWhite        GColorFromRGB(255, 255, 255)
#define GColorGreen        GColorFromRGB(0, 255, 0)
#define GColorRed          GColorFromRGB(255, 0, 0)
#define GColorYellow       GColorFromRGB(255, 255, 0)
#define GColorChromeYellow GColorFromRGB(255, 170, 0)
#define GColorPastelYellow GColorFromRGB(255, 255, 170)
#define GCornerNone 0
#define GCornersAll 15
#define GTextAlignmentLeft 0
#define GTextAlignmentCenter 1
#define GTextAlignmentRight 2
#define GTextOverflowModeTrailingEllipsis 0
#define TUPLE_CSTRING 1
#define MINUTE_UNIT 2
#define APP_MSG_OK 0
#define APP_LOG(...) do {} while (0)
#define FONT_KEY_LECO_42_NUMBERS "LECO_42"
#define FONT_KEY_LECO_32_BOLD_NUMBERS "LECO_32"
#define FONT_KEY_GOTHIC_14 "GOTHIC_14"
#define FONT_KEY_GOTHIC_14_BOLD "GOTHIC_14_BOLD"
#define FONT_KEY_GOTHIC_18_BOLD "GOTHIC_18_BOLD"
enum { MESSAGE_KEY_TEMPERATURE, MESSAGE_KEY_CONDITIONS, MESSAGE_KEY_WEATHER_CODE, MESSAGE_KEY_CLOUD_COVER,
       MESSAGE_KEY_SUNRISE, MESSAGE_KEY_SUNSET, MESSAGE_KEY_REQUEST_WEATHER, MESSAGE_KEY_TempUnit,
       MESSAGE_KEY_TimeFormat, MESSAGE_KEY_UseGPS, MESSAGE_KEY_ZipCode, MESSAGE_KEY_ShowBattery,
       MESSAGE_KEY_ShowCrowd, MESSAGE_KEY_ShowWeather, MESSAGE_KEY_ShowHolidays };

extern uint8_t preview_fb[];
extern FILE *preview_text_log;
extern time_t preview_now;
static GColor pv_fill, pv_text, pv_stroke;

static inline void pv_put(int x, int y, GColor c) {
    if (x >= 0 && y >= 0 && x < PBL_DISPLAY_WIDTH && y < PBL_DISPLAY_HEIGHT) preview_fb[y * PBL_DISPLAY_WIDTH + x] = c.argb;
}
static inline void graphics_context_set_fill_color(GContext *c, GColor k) { pv_fill = k; }
static inline void graphics_context_set_stroke_color(GContext *c, GColor k) { pv_stroke = k; }
static inline void graphics_context_set_text_color(GContext *c, GColor k) { pv_text = k; }
static inline void graphics_fill_rect(GContext *c, GRect r, int rad, int corners) {
    for (int y = r.origin.y; y < r.origin.y + r.size.h; y++)
        for (int x = r.origin.x; x < r.origin.x + r.size.w; x++) pv_put(x, y, pv_fill);
}
static inline void graphics_draw_rect(GContext *c, GRect r) {
    for (int x = r.origin.x; x < r.origin.x + r.size.w; x++) { pv_put(x, r.origin.y, pv_stroke); pv_put(x, r.origin.y + r.size.h - 1, pv_stroke); }
    for (int y = r.origin.y; y < r.origin.y + r.size.h; y++) { pv_put(r.origin.x, y, pv_stroke); pv_put(r.origin.x + r.size.w - 1, y, pv_stroke); }
}
static inline void graphics_draw_round_rect(GContext *c, GRect r, int rad) { graphics_draw_rect(c, r); }
static inline void graphics_draw_text(GContext *c, const char *t, GFont f, GRect r, int o, int a, void *l) {
    fprintf(preview_text_log, "%d\t%s\t%d\t%d\t%d\t%d\t%d\t%s\n", pv_text.argb, f, r.origin.x, r.origin.y, r.size.w, r.size.h, a, t);
}
static inline GFont fonts_get_system_font(const char *k) { return k; }
static inline bool clock_is_24h_style(void) { return false; }
static inline time_t preview_time(time_t *t) { if (t) *t = preview_now; return preview_now; }
#define time(x) preview_time(x)

static inline bool persist_exists(int k) { return false; }
static inline int persist_read_int(int k) { return 0; }
static inline bool persist_read_bool(int k) { return false; }
static inline int persist_read_string(int k, char *b, size_t n) { return 0; }
static inline int persist_write_int(int k, int v) { return 0; }
static inline int persist_write_bool(int k, bool v) { return 0; }
static inline int persist_write_string(int k, const char *v) { return 0; }
static inline Tuple *dict_find(DictionaryIterator *i, uint32_t k) { return NULL; }
static inline int dict_write_uint8(DictionaryIterator *i, uint32_t k, uint8_t v) { return 0; }
static inline int app_message_outbox_begin(DictionaryIterator **i) { return 1; }
static inline int app_message_outbox_send(void) { return 0; }
static inline void layer_mark_dirty(Layer *l) {}
static inline GRect layer_get_bounds(Layer *l) { return GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT); }
static inline Layer *window_get_root_layer(Window *w) { return NULL; }
static inline Layer *layer_create(GRect r) { return NULL; }
static inline void layer_set_update_proc(Layer *l, void (*f)(Layer *, GContext *)) {}
static inline void layer_add_child(Layer *a, Layer *b) {}
static inline void layer_destroy(Layer *l) {}
static inline Window *window_create(void) { return NULL; }
static inline void window_set_background_color(Window *w, GColor c) {}
static inline void window_set_window_handlers(Window *w, WindowHandlers h) {}
static inline void window_stack_push(Window *w, bool a) {}
static inline void window_destroy(Window *w) {}
static inline void tick_timer_service_subscribe(int u, void (*f)(struct tm *, TimeUnits)) {}
static inline void tick_timer_service_unsubscribe(void) {}
static inline void battery_state_service_subscribe(void (*f)(BatteryChargeState)) {}
static inline void battery_state_service_unsubscribe(void) {}
static inline BatteryChargeState battery_state_service_peek(void) { return (BatteryChargeState){80}; }
static inline void app_message_register_inbox_received(void *f) {}
static inline void app_message_register_inbox_dropped(void *f) {}
static inline void app_message_register_outbox_failed(void *f) {}
static inline void app_message_register_outbox_sent(void *f) {}
static inline void app_message_open(int a, int b) {}
static inline void app_event_loop(void) {}
