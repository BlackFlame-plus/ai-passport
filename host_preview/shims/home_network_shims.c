#include "apps/home/home_upload.h"
#include "apps/home/home_weather.h"

#include <stdio.h>
#include <string.h>

esp_err_t home_upload_start(void) { return ESP_OK; }
void home_upload_stop(void) {}
bool home_upload_active(void) { return false; }
bool home_upload_busy(void) { return false; }
bool home_upload_network_verified(void) { return false; }
bool home_upload_finished(void) { return false; }
const char *home_upload_url(void) { return ""; }

static home_weather_t s_weather = {
    .valid = true,
    .temp_c = 22,
    .code = 1,
    .humidity = 55,
    .wind_kmh = 8,
    .wind_dir = 90,
    .updated_at = 0,
};
static home_air_quality_t s_air = {.valid = true, .pm25_x10 = 120};
static uint32_t s_weather_ver = 1;

void home_weather_allow_requests(void) {}
void home_weather_cancel_requests(void) {}
void home_weather_init(void) {}
bool home_weather_get(home_weather_t *out)
{
    if (!out) return false;
    *out = s_weather;
    return true;
}
bool home_air_quality_get(home_air_quality_t *out)
{
    if (!out) return false;
    *out = s_air;
    return true;
}
esp_err_t home_air_quality_refresh(const char *, const char *) { return ESP_OK; }
void home_air_quality_label(bool connected, char *out, size_t capacity)
{
    if (!out || capacity == 0) return;
    snprintf(out, capacity, connected ? "空气 良" : "--");
}
const char *home_weather_code_text(uint16_t code)
{
    (void)code;
    return "晴间多云";
}
int home_weather_beaufort(uint8_t wind_kmh)
{
    if (wind_kmh < 2) return 0;
    if (wind_kmh < 6) return 1;
    if (wind_kmh < 12) return 2;
    return 3;
}
const char *home_weather_wind_dir_text(uint16_t deg)
{
    (void)deg;
    return "东风";
}
esp_err_t home_weather_refresh(const char *, const char *)
{
    s_weather_ver++;
    return ESP_OK;
}
void home_weather_age_text(uint32_t, int64_t, char *out, size_t capacity)
{
    if (!out || capacity == 0) return;
    snprintf(out, capacity, "刚刚");
}
uint32_t home_weather_version(void) { return s_weather_ver; }
