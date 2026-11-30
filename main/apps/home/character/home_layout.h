#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Illustrated home layout on a 240x320 screen. Coordinates are device pixels.
 * Text y values that the design calls a baseline or a midline are converted
 * with the font's real line box; this header does not include LVGL.
 */

#define HOME_SCREEN_W 240
#define HOME_SCREEN_H 320
#define HOME_CREAM 0xF8ECD0
#define HOME_INK 0x482810
#define HOME_INK_DIM 0x8C6844
#define HOME_SUN 0xE2A322

#define HOME_TITLE_MID_Y 14
#define HOME_WIFI_X 16
#define HOME_WIFI_TOP_Y 13
#define HOME_CLOCK_MIDLINE 42
#define HOME_DATE_MIDLINE 43
#define HOME_CLOCK_DATE_GAP 12
#define HOME_NICK_BASELINE 214
#define HOME_WEATHER_X 24
#define HOME_CITY_BASELINE 244
#define HOME_TEMP_BASELINE 274
#define HOME_TEMP_ICON_GAP 10
#define HOME_ICON_TEXT_GAP 4
#define HOME_WIND_BASELINE 300
#define HOME_GREET_MS 1800u

int home_text_top_for_baseline(int baseline, int line_height, int base_line_from_bottom);
int home_text_top_for_midline(int midline, int line_height);

void home_clock_group_place(int clock_w, int clock_h, int date_w, int date_h,
                            int *clock_x, int *clock_y, int *date_x, int *date_y);

int home_weather_icon_x(int temp_x, int temp_w);
int home_weather_phrase_x(int temp_x, int temp_w, int icon_w);

#ifdef __cplusplus
}
#endif
