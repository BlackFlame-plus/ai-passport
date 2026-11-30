#include "home_layout.h"

int home_text_top_for_baseline(int baseline, int line_height, int base_line_from_bottom)
{
    return baseline - (line_height - base_line_from_bottom);
}

int home_text_top_for_midline(int midline, int line_height)
{
    return midline - line_height / 2;
}

void home_clock_group_place(int clock_w, int clock_h, int date_w, int date_h,
                            int *clock_x, int *clock_y, int *date_x, int *date_y)
{
    int total = clock_w + HOME_CLOCK_DATE_GAP + date_w;
    int x = (HOME_SCREEN_W - total) / 2;
    if (x < 0) x = 0;
    *clock_x = x;
    *date_x = x + clock_w + HOME_CLOCK_DATE_GAP;
    *clock_y = home_text_top_for_midline(HOME_CLOCK_MIDLINE, clock_h);
    *date_y = home_text_top_for_midline(HOME_DATE_MIDLINE, date_h);
}

int home_weather_icon_x(int temp_x, int temp_w)
{
    return temp_x + temp_w + HOME_TEMP_ICON_GAP;
}

int home_weather_phrase_x(int temp_x, int temp_w, int icon_w)
{
    return home_weather_icon_x(temp_x, temp_w) + icon_w + HOME_ICON_TEXT_GAP;
}
