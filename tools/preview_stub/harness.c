/* Renders one frame of src/c/main.c on the host. See tools/preview.py. */
#include <stdlib.h>
#include "pebble.h"
uint8_t preview_fb[PBL_DISPLAY_WIDTH * PBL_DISPLAY_HEIGHT];
FILE *preview_text_log;
time_t preview_now;
#define main pebble_main
#include "main.c"
#undef main

int main(int argc, char **argv) {
    // argv: epoch frame weather_code temp holidays(0/1) out.ppm out.txt
    preview_now = (time_t)atoll(argv[1]);
    s_frame = atoi(argv[2]);
    s_weather_code = atoi(argv[3]);
    s_temperature = atoi(argv[4]);
    s_have_weather = true;
    s_show_holidays = atoi(argv[5]) != 0;
    s_battery_level = 80;
    s_sunrise_min = 7 * 60 + 15;
    s_sunset_min = 16 * 60 + 35;
    preview_text_log = fopen(argv[7], "w");
    memset(preview_fb, 0xC0, sizeof(preview_fb));
    canvas_update_proc(NULL, NULL);
    fclose(preview_text_log);
    FILE *f = fopen(argv[6], "wb");
    fprintf(f, "P6 %d %d 255\n", PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT);
    for (int i = 0; i < PBL_DISPLAY_WIDTH * PBL_DISPLAY_HEIGHT; i++) {
        uint8_t c = preview_fb[i];
        unsigned char rgb[3] = {((c >> 4) & 3) * 85, ((c >> 2) & 3) * 85, (c & 3) * 85};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}
