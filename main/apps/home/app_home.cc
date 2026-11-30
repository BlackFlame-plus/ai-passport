// Illustrated home: JPEG terrace, one character sprite, LVGL text.
// stop() deletes the screen and frees the frame buffer. This chip cannot keep
// two app UIs in the internal heap. Network and PNG decode stay off the LVGL lock.
#include "apps/home/app_home.h"

#include "apps/home/character/character_embed.h"
#include "apps/home/character/character_player.h"
#include "apps/home/character/character_png.h"
#include "apps/home/character/home_triggers.h"
#include "apps/home/home_clock.h"
#include "apps/home/home_profile.h"
#include "apps/home/home_upload.h"
#include "apps/home/home_weather.h"
#include "apps/voice/time_sync.h"
#include "launcher/app_registry.h"
#include "bsp_display.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "src/libs/tjpgd/tjpgd.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include "fonts/app_fonts.h"   // buddy_font_16:首页中文动态文本全靠它
#include "ui_pixel.h"
#include "ui/pixel_scene.h"
#include "wifi_manager.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

extern "C" {
#include "bsp_battery.h"
}

#include <ctime>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr char kTag[] = "app_home";

#define kPhos HOME_INK
#define kPhosDim HOME_INK_DIM

constexpr int64_t kWeatherFirstDelayMs = 15000;
// 亮屏时天气每 15 分钟自动刷新(Open-Meteo 当前值本身按 15 分钟更新);
// 空气质量模型更新慢,保持 30 分钟,不增加 TLS 请求次数。
constexpr int64_t kWeatherPeriodMs = 900000;
constexpr int64_t kAirPeriodMs = 1800000;
// 失败(信号差/热点刚连上)后 2 分钟再试,而不是干等 30 分钟。
constexpr int64_t kWeatherRetryMs = 120000;
// 超过 2 小时的天气在风级行改为显示"几小时前更新",户外断网时不把旧数据当实时。
constexpr int64_t kWeatherStaleSec = 7200;
constexpr int64_t kUploadTimeoutMs = 600000;

// Only the Home worker owns this state. Keep deadlines across app visits so a
// fresh sample does not cause another pair of TLS requests on every return.
struct WeatherSchedule {
    static constexpr unsigned Weather = 1, Air = 2, Both = Weather | Air;
    int64_t weather_due_ms = -1, air_due_ms = -1;
    char lat[HOME_COORD_MAX]{}, lon[HOME_COORD_MAX]{};

    unsigned due(int64_t now, int64_t entered, bool force, const home_profile_t &profile) const {
        if (!profile.lat[0] || !profile.lon[0]) return 0;
        if (force || (lat[0] && (std::strcmp(lat, profile.lat) || std::strcmp(lon, profile.lon)))) return Both;
        if (weather_due_ms < 0 && air_due_ms < 0) return now - entered >= kWeatherFirstDelayMs ? Both : 0;
        return (weather_due_ms <= now ? Weather : 0u) | (air_due_ms <= now ? Air : 0u);
    }

    void begin(unsigned requests, int64_t now, const home_profile_t &profile) {
        std::snprintf(lat, sizeof(lat), "%s", profile.lat);
        std::snprintf(lon, sizeof(lon), "%s", profile.lon);
        // An interrupted request stays due when the next Home worker starts.
        if (requests & Weather) weather_due_ms = now;
        if (requests & Air) air_due_ms = now;
    }

    void finish(unsigned request, int64_t now, esp_err_t result) {
        const int64_t next = now + (request == Air ? kAirPeriodMs
                                    : result != ESP_OK ? kWeatherRetryMs : kWeatherPeriodMs);
        if (request == Weather) weather_due_ms = next;
        else air_due_ms = next;
    }
};
WeatherSchedule s_weather_schedule;

character_pack_t s_pack;
character_player_t s_player;
home_trigger_t s_trigger;
bool s_pack_ready = false;
uint8_t *s_frame = nullptr;
lv_image_dsc_t s_frame_dsc;
lv_obj_t *s_character = nullptr;

std::atomic<bool> s_home_active{false};
// 界面存活开关:home_task 每轮持锁刷新前检查,stop() 删屏前置 false。
// 解决"stop 超时后任务仍活着却去写已删除 label"这一类的 use-after-free。
std::atomic<bool> s_ui_alive{false};
std::atomic<bool> s_force_weather{false};
TaskHandle_t s_task_handle = nullptr;
std::atomic<bool> s_worker_running{false};

lv_obj_t *s_screen = nullptr;
lv_obj_t *s_lbl_clock = nullptr;
lv_obj_t *s_lbl_date = nullptr;
lv_obj_t *s_wifi_bars[3] = {nullptr, nullptr, nullptr};
ui_pixel_battery_t s_batt = {nullptr, nullptr};
bool s_share_visible = false;
uint8_t s_share_index = 0;
char s_clock_text[8] = {};
char s_date_text[32] = {};
bool s_clock_synced = false;
int s_batt_soc = -999;
int s_wifi_level = -1;

lv_obj_t *s_lbl_name = nullptr;
lv_obj_t *s_wicon_zone = nullptr;
lv_obj_t *s_lbl_city = nullptr;
lv_obj_t *s_lbl_wtext = nullptr;
lv_obj_t *s_lbl_temp = nullptr;
lv_obj_t *s_lbl_wind = nullptr;

// Weather artwork is drawn in the existing zone; no retained blocks or bitmap.
uint16_t s_wicon_code = 0;
bool s_wicon_visible = false;
uint8_t s_spin_phase = 0;
bool s_wicon_spinning = false;
bool s_weather_fetching = false;

void character_hide_locked(void) {
    if (s_character) {
        lv_image_set_src(s_character, nullptr);
        lv_obj_add_flag(s_character, LV_OBJ_FLAG_HIDDEN);
    }
    lv_image_cache_drop(&s_frame_dsc);
}

bool character_prepare(uint16_t *width, uint16_t *height, const uint8_t **pixels) {
    for (int attempt = 0; attempt < 4; ++attempt) {
        const character_frame_t *frame = character_player_frame(&s_player);
        if (!frame) return false;
        if (frame->raw && frame->width && frame->height) {
            *width = frame->width;
            *height = frame->height;
            *pixels = frame->raw;
            return true;
        }
        if (frame->png) {
            if (!s_frame) s_frame = static_cast<uint8_t *>(malloc(CHARACTER_FRAME_BYTES));
            if (s_frame &&
                character_png_decode(frame->png, frame->png_size, s_frame, CHARACTER_FRAME_BYTES,
                                     width, height) == 0) {
                *pixels = s_frame;
                return true;
            }
        }
        character_player_reject_shown(&s_player);
    }
    return false;
}

void character_commit_locked(uint16_t width, uint16_t height, const uint8_t *pixels) {
    s_frame_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_frame_dsc.header.cf = LV_COLOR_FORMAT_RGB565A8;
    s_frame_dsc.header.flags = 0;
    s_frame_dsc.header.w = width;
    s_frame_dsc.header.h = height;
    s_frame_dsc.header.stride = width * 2;
    s_frame_dsc.data_size = static_cast<uint32_t>(width) * height * 3;
    s_frame_dsc.data = pixels;
    if (!s_character) return;
    int x = 0, y = 0;
    character_player_placement(&s_player, &x, &y);
    lv_image_set_src(s_character, &s_frame_dsc);
    lv_obj_set_pos(s_character, x, y);
    lv_obj_set_size(s_character, width, height);
    lv_obj_clear_flag(s_character, LV_OBJ_FLAG_HIDDEN);
}

void character_release(void) {
    free(s_frame);
    s_frame = nullptr;
    s_frame_dsc.data = nullptr;
}

// ---- 天气像素图标:WMO 码 → 方块拼画,与整机"积木"图标语言同源 ----
void update_weather_labels(const home_profile_t *prof);  // 定义在本段之后

lv_obj_t *px_container(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}

// Stepped contours share a one-pixel edge and two-pixel accents at native size.
void wicon_cloud(pixel_scene::Ink &ink, int x, int y) {
    const uint32_t edge = kPhos;
    ink.box(x + 8, y, 5, 1, edge);
    ink.box(x + 6, y + 1, 2, 2, edge);
    ink.box(x + 13, y + 1, 2, 2, edge);
    ink.box(x + 3, y + 3, 4, 1, edge);
    ink.box(x + 15, y + 3, 2, 1, edge);
    ink.box(x + 1, y + 4, 2, 1, edge);
    ink.box(x + 17, y + 4, 2, 1, edge);
    ink.box(x, y + 5, 1, 4, edge);
    ink.box(x + 19, y + 5, 1, 4, edge);
    ink.box(x + 1, y + 9, 2, 1, edge);
    ink.box(x + 17, y + 9, 2, 1, edge);
    ink.box(x + 3, y + 10, 14, 1, edge);
    ink.box(x + 4, y + 8, 12, 1, kPhosDim);
}

void draw_weather_icon_event(lv_event_t *event) {
    if (!s_wicon_visible) return;
    pixel_scene::Ink ink(event);
    if (s_wicon_spinning) {
        static constexpr int dots[4][2] = {{10, 3}, {16, 9}, {10, 15}, {4, 9}};
        for (int i = 0; i < 4; ++i)
            ink.box(dots[i][0], dots[i][1], 3, 3, i == s_spin_phase ? kPhos : kPhosDim);
        return;
    }
    const uint32_t sun = HOME_SUN;
    const uint32_t water = HOME_INK;
    const uint16_t code = s_wicon_code;
    if (code == 0) {
        // Open solar disc with eight short, balanced rays.
        ink.box(8, 6, 6, 2, sun); ink.box(8, 14, 6, 2, sun);
        ink.box(6, 8, 2, 6, sun); ink.box(14, 8, 2, 6, sun);
        ink.box(10, 1, 2, 3, sun); ink.box(10, 18, 2, 3, sun);
        ink.box(1, 10, 3, 2, sun); ink.box(18, 10, 3, 2, sun);
        ink.box(3, 3, 2, 2, sun); ink.box(17, 3, 2, 2, sun);
        ink.box(3, 17, 2, 2, sun); ink.box(17, 17, 2, 2, sun);
        return;
    }
    if (code == 1 || code == 2) {
        // The sun peeks above the cloud; keep the foreground outline clear.
        ink.box(14, 3, 4, 1, sun); ink.box(13, 4, 1, 2, sun);
        ink.box(18, 4, 1, 3, sun); ink.box(16, 0, 1, 2, sun);
        ink.box(20, 2, 2, 1, sun); ink.box(20, 6, 2, 1, sun);
        wicon_cloud(ink, 1, 8);
        return;
    }
    const bool fog = code == 45 || code == 48;
    const bool rain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    const bool thunder = code >= 95;
    wicon_cloud(ink, 1, fog || rain || snow || thunder ? 2 : 5);
    if (fog) {
        ink.box(3, 16, 11, 1, kPhosDim); ink.box(16, 16, 3, 1, kPhosDim);
        ink.box(5, 19, 13, 1, kPhosDim);
    } else if (rain) {
        for (int x : {5, 11, 17}) {
            ink.box(x, 16, 1, 2, water); ink.box(x - 1, 18, 1, 2, water);
        }
    } else if (snow) {
        for (int x : {6, 15}) {
            ink.box(x, 16, 1, 5, water); ink.box(x - 2, 18, 5, 1, water);
        }
    } else if (thunder) {
        ink.box(11, 14, 3, 2, sun); ink.box(9, 16, 4, 2, sun);
        ink.box(11, 18, 2, 1, sun); ink.box(10, 19, 2, 2, sun);
    }
}

void wicon_clear(void) {
    s_wicon_visible = false;
    s_wicon_spinning = false;
    if (s_ui_alive.load() && s_wicon_zone) lv_obj_invalidate(s_wicon_zone);
}

void weather_icon_draw(uint16_t code) {
    s_wicon_code = code;
    s_wicon_visible = true;
    s_wicon_spinning = false;
    if (s_wicon_zone) lv_obj_invalidate(s_wicon_zone);
}

void weather_spinner_draw(void) {
    s_spin_phase = 0;
    s_wicon_visible = true;
    s_wicon_spinning = true;
    if (s_wicon_zone) lv_obj_invalidate(s_wicon_zone);
}

void weather_icon_spin_tick(void) {
    if (!s_wicon_spinning || !s_ui_alive.load() || !s_wicon_zone) return;
    s_spin_phase = (s_spin_phase + 1) & 3;
    lv_obj_invalidate(s_wicon_zone);
}

// 天气区整体刷新:文字行 + 左侧图标。调用方需已持 LVGL 锁。
void refresh_weather_ui(void) {
    if (!s_ui_alive.load() || s_screen == nullptr) return;
    home_profile_t prof;
    home_profile_get(&prof);
    update_weather_labels(&prof);
    if (prof.lat[0] == '\0') {
        wicon_clear();                       // 未设城市:只留文字提示
    } else if (s_weather_fetching) {
        weather_spinner_draw();
    } else {
        home_weather_t w;
        if (home_weather_get(&w) && w.valid) {
            weather_icon_draw(w.code);
        } else {
            wicon_clear();                   // 无数据:不画,文字会提示"获取中"
        }
    }
}

void place_text_pair(lv_obj_t *clock, const char *clock_text, const lv_font_t *clock_font,
                     lv_obj_t *date, const char *date_text) {
    lv_point_t clock_size;
    lv_point_t date_size;
    lv_text_get_size(&clock_size, clock_text, clock_font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_text_get_size(&date_size, date_text, &buddy_font_16, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int clock_x = 0, clock_y = 0, date_x = 0, date_y = 0;
    home_clock_group_place(clock_size.x, lv_font_get_line_height(clock_font),
                           date_size.x, lv_font_get_line_height(&buddy_font_16),
                           &clock_x, &clock_y, &date_x, &date_y);
    lv_obj_set_pos(clock, clock_x, clock_y);
    lv_obj_set_pos(date, date_x, date_y);
}

// Clock and date are one centered group. Unsynced time is "--:--" in a dim face
// because the 32px digit font has no dash glyph.
void update_clock_labels() {
    if (!s_lbl_clock || !s_lbl_date) return;
    char time_buf[8];
    char date_buf[32];
    const bool valid = home_clock_valid();
    home_clock_format_time(time_buf, sizeof(time_buf));
    if (valid) {
        char ymd[16];
        char week[8];
        home_clock_format_date(ymd, sizeof(ymd));
        home_clock_format_weekday(week, sizeof(week));
        std::snprintf(date_buf, sizeof(date_buf), "%s %s", ymd, week);
    } else {
        std::snprintf(date_buf, sizeof(date_buf), "等待校时");
    }
    if (valid == s_clock_synced && std::strcmp(time_buf, s_clock_text) == 0 &&
        std::strcmp(date_buf, s_date_text) == 0) {
        return;
    }
    s_clock_synced = valid;
    std::snprintf(s_clock_text, sizeof(s_clock_text), "%s", time_buf);
    std::snprintf(s_date_text, sizeof(s_date_text), "%s", date_buf);
    const lv_font_t *clock_font = valid ? &ui_digits_32 : &lv_font_montserrat_20;
    const uint32_t color = valid ? HOME_INK : HOME_INK_DIM;
    lv_obj_set_style_text_font(s_lbl_clock, clock_font, 0);
    ui_pixel_text_color(s_lbl_clock, color);
    ui_pixel_text_color(s_lbl_date, color);
    ui_pixel_label_set_text(s_lbl_clock, time_buf);
    ui_pixel_label_set_text(s_lbl_date, date_buf);
    place_text_pair(s_lbl_clock, time_buf, clock_font, s_lbl_date, date_buf);
}

// 电量画成一个 24×12 的迷你电池:外框 + 按 SOC 伸缩的内条 + 右侧百分比数字。
// 比单纯的 "78%" 多占了两个对象,但一眼能读出剩余量,是值得的。
// 顶栏电池与 Wi-Fi 信号都用共享像素构件,与 Launcher/AI语音 顶栏一致。
void update_battery_label() {
    if (!s_batt.fill || !s_batt.label) return;
    const int soc = bsp_battery_soc();
    const bool connected = WifiManager::GetInstance().IsConnected();
    int bars = 0;
    if (connected) {
        const int rssi = WifiManager::GetInstance().GetRssi();
        bars = rssi >= -60 ? 3 : (rssi >= -75 ? 2 : 1);
    }
    if (soc == s_batt_soc && bars == s_wifi_level) return;
    s_batt_soc = soc;
    s_wifi_level = bars;
    char text[8];
    uint32_t fill = HOME_INK;
    if (soc >= 0 && soc <= 100) {
        std::snprintf(text, sizeof(text), "%d%%", soc);
        lv_obj_set_width(s_batt.fill, 1 + (17 * soc) / 100);
        lv_obj_clear_flag(s_batt.fill, LV_OBJ_FLAG_HIDDEN);
        fill = soc <= 15 ? 0xA33B2B : (soc <= 35 ? 0xC48A2A : 0x2F6B45);
    } else {
        std::snprintf(text, sizeof(text), "--");
        lv_obj_add_flag(s_batt.fill, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_style_bg_color(s_batt.fill, lv_color_hex(fill), 0);
    ui_pixel_label_set_text(s_batt.label, text);
    ui_pixel_wifi_bars_set(s_wifi_bars, bars, HOME_INK);
}

void place_baseline(lv_obj_t *label, int x, int baseline, const lv_font_t *font) {
    const int top = home_text_top_for_baseline(baseline, lv_font_get_line_height(font), font->base_line);
    lv_obj_set_pos(label, x, top);
}

void layout_temperature_row(const char *temp_text, bool show_icon) {
    if (!s_lbl_temp) return;
    const lv_font_t *font = &lv_font_montserrat_20;
    place_baseline(s_lbl_temp, HOME_WEATHER_X, HOME_TEMP_BASELINE, font);
    lv_point_t size;
    lv_text_get_size(&size, temp_text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int icon_x = home_weather_icon_x(HOME_WEATHER_X, size.x);
    const int phrase_x = home_weather_phrase_x(HOME_WEATHER_X, size.x, 22);
    if (s_wicon_zone) {
        const int temp_top = lv_obj_get_y(s_lbl_temp);
        const int icon_y = temp_top + lv_font_get_line_height(font) / 2 - 11;
        lv_obj_set_pos(s_wicon_zone, icon_x, icon_y);
        if (show_icon) lv_obj_clear_flag(s_wicon_zone, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_wicon_zone, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_lbl_wtext) {
        place_baseline(s_lbl_wtext, phrase_x, HOME_TEMP_BASELINE, &buddy_font_16);
        lv_obj_set_width(s_lbl_wtext, HOME_SCREEN_W - phrase_x - 8);
    }
}

// City, temperature, phenomenon and wind. Age and offline notes stay on the wind line.
void update_weather_labels(const home_profile_t *prof) {
    if (!s_ui_alive.load() || s_lbl_city == nullptr) return;
    if (prof->lat[0] == '\0') {
        ui_pixel_label_set_text(s_lbl_city, "未设城市");
        ui_pixel_label_set_text(s_lbl_wtext, "");
        ui_pixel_label_set_text(s_lbl_temp, "--");
        layout_temperature_row("--", false);
        wicon_clear();
        return;
    }
    ui_pixel_label_set_text(s_lbl_city, prof->city);
    home_weather_t w;
    const bool ok = home_weather_get(&w);
    if (ok && w.valid) {
        ui_pixel_label_set_text(s_lbl_wtext, home_weather_code_text(w.code));
        char t[12];
        std::snprintf(t, sizeof(t), "%d°", static_cast<int>(w.temp_c));
        ui_pixel_label_set_text(s_lbl_temp, t);
        layout_temperature_row(t, true);
    } else {
        ui_pixel_label_set_text(s_lbl_wtext, s_weather_fetching ? "更新" : "");
        ui_pixel_label_set_text(s_lbl_temp, "--");
        layout_temperature_row("--", s_weather_fetching);
    }
}

bool weather_sample_is_stale(const home_weather_t &weather, bool connected) {
    if (!weather.valid) return false;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    const bool unknown_age = weather.updated_at == 0 || !home_clock_valid();
    if (unknown_age) return !connected;
    return now - static_cast<int64_t>(weather.updated_at) >= kWeatherStaleSec;
}

// Wind, or the offline / age note when the sample should not be read as live.
void update_wind_line() {
    if (!s_ui_alive.load() || s_lbl_wind == nullptr) return;
    home_profile_t prof;
    home_profile_get(&prof);
    if (prof.lat[0] == '\0') {
        ui_pixel_label_set_text(s_lbl_wind, "");
        return;
    }
    const bool connected = WifiManager::GetInstance().IsConnected();
    home_weather_t w;
    if (!connected) {
        ui_pixel_label_set_text(s_lbl_wind, "离线数据");
        return;
    }
    if (home_weather_get(&w) && w.valid) {
        char line[40];
        const int64_t now = static_cast<int64_t>(std::time(nullptr));
        const bool unknown_age = w.updated_at == 0 || !home_clock_valid();
        if (weather_sample_is_stale(w, connected)) {
            char age[24];
            home_weather_age_text(w.updated_at, unknown_age ? 0 : now, age, sizeof(age));
            if (unknown_age) std::snprintf(line, sizeof(line), "%s", age);
            else std::snprintf(line, sizeof(line), "%s更新", age);
        } else {
            std::snprintf(line, sizeof(line), "%s %d级",
                          home_weather_wind_dir_text(w.wind_dir),
                          home_weather_beaufort(w.wind_kmh));
        }
        ui_pixel_label_set_text(s_lbl_wind, line);
    } else {
        ui_pixel_label_set_text(s_lbl_wind, "");
    }
}

void apply_profile(const home_profile_t *prof) {
    if (!s_lbl_name) return;
    if (prof->name[0]) {
        ui_pixel_label_set_text(s_lbl_name, prof->name);
        lv_obj_clear_flag(s_lbl_name, LV_OBJ_FLAG_HIDDEN);
    } else {
        ui_pixel_label_set_text(s_lbl_name, "");
        lv_obj_add_flag(s_lbl_name, LV_OBJ_FLAG_HIDDEN);
    }
    refresh_weather_ui();
}

lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color,
                     lv_text_align_t align) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    return label;
}

struct HomeBgJpeg {
    const uint8_t *data;
    size_t size;
    size_t pos;
    uint16_t *stripe;
    uint16_t width;
    int origin_x;
    int origin_y;
    int clip_bottom;
    lv_layer_t *layer;
    bool failed;
};

std::size_t home_bg_input(JDEC *decoder, uint8_t *buffer, std::size_t requested) {
    auto *bg = static_cast<HomeBgJpeg *>(decoder->device);
    if (!bg || bg->pos >= bg->size) return 0;
    const size_t available = bg->size - bg->pos;
    if (requested > available) requested = available;
    if (buffer) std::memcpy(buffer, bg->data + bg->pos, requested);
    bg->pos += requested;
    return requested;
}

int home_bg_output(JDEC *decoder, void *bitmap, JRECT *rectangle) {
    auto *bg = static_cast<HomeBgJpeg *>(decoder->device);
    if (!bg || !bitmap || !rectangle || bg->failed) return 0;
    const int top = bg->origin_y + rectangle->top;
    if (top > bg->clip_bottom) return 0;
    const uint16_t block_w = static_cast<uint16_t>(rectangle->right - rectangle->left + 1);
    const uint16_t block_h = static_cast<uint16_t>(rectangle->bottom - rectangle->top + 1);
    if (rectangle->right >= bg->width || rectangle->bottom >= HOME_SCREEN_H) {
        bg->failed = true;
        return 0;
    }
    const auto *bgr = static_cast<const uint8_t *>(bitmap);
    for (uint16_t y = 0; y < block_h; ++y) {
        uint16_t *row = bg->stripe + static_cast<size_t>(y) * bg->width;
        for (uint16_t x = 0; x < block_w; ++x) {
            const size_t input = (static_cast<size_t>(y) * block_w + x) * 3U;
            const uint16_t color = static_cast<uint16_t>(
                ((bgr[input + 2] & 0xf8U) << 8U) |
                ((bgr[input + 1] & 0xfcU) << 3U) |
                (bgr[input] >> 3U));
            row[rectangle->left + x] = color;
        }
    }
    if (rectangle->right + 1U != bg->width) return 1;
    lv_image_dsc_t image{};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565;
    image.header.w = bg->width;
    image.header.h = block_h;
    image.header.stride = bg->width * 2;
    image.data_size = static_cast<uint32_t>(image.header.stride) * block_h;
    image.data = reinterpret_cast<const uint8_t *>(bg->stripe);
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = &image;
    lv_area_t area;
    area.x1 = bg->origin_x;
    area.y1 = top;
    area.x2 = bg->origin_x + bg->width - 1;
    area.y2 = bg->origin_y + rectangle->bottom;
    lv_draw_image(bg->layer, &dsc, &area);
    return 1;
}

void draw_home_background(lv_event_t *event) {
    size_t jpg_len = 0;
    const uint8_t *jpg = character_home_background_jpg(&jpg_len);
    if (!jpg || !jpg_len) return;
    auto *work = static_cast<uint8_t *>(std::malloc(4096));
    auto *stripe = static_cast<uint16_t *>(std::malloc(HOME_SCREEN_W * 16 * sizeof(uint16_t)));
    if (!work || !stripe) {
        std::free(work);
        std::free(stripe);
        return;
    }
    lv_obj_t *screen = static_cast<lv_obj_t *>(lv_event_get_target(event));
    lv_area_t coords;
    lv_obj_get_coords(screen, &coords);
    lv_layer_t *layer = lv_event_get_layer(event);
    HomeBgJpeg bg{};
    bg.data = jpg;
    bg.size = jpg_len;
    bg.stripe = stripe;
    bg.width = HOME_SCREEN_W;
    bg.origin_x = coords.x1;
    bg.origin_y = coords.y1;
    bg.clip_bottom = layer ? layer->_clip_area.y2 : coords.y1 + HOME_SCREEN_H - 1;
    bg.layer = layer;
    JDEC decoder;
    if (jd_prepare(&decoder, home_bg_input, work, 4096, &bg) == JDR_OK &&
        decoder.width == HOME_SCREEN_W && decoder.height == HOME_SCREEN_H) {
        jd_decomp(&decoder, home_bg_output, 0);
    }
    std::free(work);
    std::free(stripe);
}

void create_ui() {
    s_screen = lv_obj_create(nullptr);
    lv_obj_set_style_pad_all(s_screen, 0, 0);
    lv_obj_clear_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(HOME_CREAM), 0);
    lv_obj_set_style_border_width(s_screen, 0, 0);
    lv_obj_add_event_cb(s_screen, draw_home_background, LV_EVENT_DRAW_MAIN, nullptr);

    ui_pixel_wifi_bars_create(s_screen, HOME_WIFI_X, HOME_WIFI_TOP_Y + 13, s_wifi_bars);
    s_batt = ui_pixel_battery_create(s_screen, 204, 7, HOME_INK, &lv_font_montserrat_14);

    lv_obj_t *title = make_label(s_screen, &lv_font_montserrat_14, HOME_INK, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_text_letter_space(title, 1, 0);
    lv_label_set_text(title, "PASSPORT");
    const int title_h = lv_font_get_line_height(&lv_font_montserrat_14);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, HOME_TITLE_MID_Y - title_h / 2);

    s_lbl_clock = make_label(s_screen, &ui_digits_32, HOME_INK, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(s_lbl_clock, "--:--");
    s_lbl_date = make_label(s_screen, &buddy_font_16, HOME_INK_DIM, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(s_lbl_date, "等待校时");

    s_character = lv_image_create(s_screen);
    lv_obj_add_flag(s_character, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_image_recolor_opa(s_character, LV_OPA_TRANSP, 0);

    s_lbl_name = make_label(s_screen, &buddy_font_16, HOME_INK, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_width(s_lbl_name, 200);
    lv_label_set_long_mode(s_lbl_name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(s_lbl_name, LV_ALIGN_TOP_MID, 0,
                 home_text_top_for_baseline(HOME_NICK_BASELINE, lv_font_get_line_height(&buddy_font_16),
                                            buddy_font_16.base_line));

    s_lbl_city = make_label(s_screen, &buddy_font_16, HOME_INK, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_width(s_lbl_city, HOME_SCREEN_W - HOME_WEATHER_X - 8);
    lv_label_set_long_mode(s_lbl_city, LV_LABEL_LONG_MODE_DOTS);
    place_baseline(s_lbl_city, HOME_WEATHER_X, HOME_CITY_BASELINE, &buddy_font_16);

    s_lbl_temp = make_label(s_screen, &lv_font_montserrat_20, HOME_INK, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(s_lbl_temp, "--");
    s_wicon_zone = px_container(s_screen, HOME_WEATHER_X, 250, 22, 22);
    lv_obj_add_event_cb(s_wicon_zone, draw_weather_icon_event, LV_EVENT_DRAW_MAIN, nullptr);
    s_lbl_wtext = make_label(s_screen, &buddy_font_16, HOME_INK, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(s_lbl_wtext, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(s_lbl_wtext, "");
    layout_temperature_row("--", false);

    s_lbl_wind = make_label(s_screen, &buddy_font_16, HOME_INK_DIM, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_width(s_lbl_wind, HOME_SCREEN_W - HOME_WEATHER_X - 8);
    lv_label_set_long_mode(s_lbl_wind, LV_LABEL_LONG_MODE_DOTS);
    place_baseline(s_lbl_wind, HOME_WEATHER_X, HOME_WIND_BASELINE, &buddy_font_16);
    lv_label_set_text(s_lbl_wind, "");
}


constexpr uint16_t kJpegMcuHeight = 16;
constexpr std::size_t kJpegWorkSize = 4096;

struct ShareJpegContext {
    FILE *fp;
    uint16_t *stripe;
    uint16_t width;
    uint16_t height;
    bool color_pending;
    bool failed;
};

std::size_t share_jpeg_input(JDEC *decoder, uint8_t *buffer, std::size_t requested) {
    auto *context = static_cast<ShareJpegContext *>(decoder->device);
    if (!context || !context->fp) return 0;
    if (buffer) {
        return std::fread(buffer, 1, requested, context->fp);
    } else {
        return std::fseek(context->fp, static_cast<long>(requested), SEEK_CUR) == 0 ? requested : 0;
    }
}

int share_jpeg_output(JDEC *decoder, void *bitmap, JRECT *rectangle) {
    auto *context = static_cast<ShareJpegContext *>(decoder->device);
    if (!context || !bitmap || !rectangle || context->failed) return 0;

    const uint16_t block_width = rectangle->right - rectangle->left + 1;
    const uint16_t block_height = rectangle->bottom - rectangle->top + 1;
    if (rectangle->right >= context->width || rectangle->bottom >= context->height) {
        context->failed = true;
        return 0;
    }

    if (rectangle->left == 0 && context->color_pending) {
        if (bsp_display_io()) {
            esp_lcd_panel_io_tx_param(bsp_display_io(), 0x00, nullptr, 0);
        }
        context->color_pending = false;
    }

    uint16_t *target = context->stripe;
    if (!target) {
        context->failed = true;
        return 0;
    }

    // TJPGD 输出格式为 BGR888
    const auto *bgr = static_cast<const uint8_t *>(bitmap);
    for (uint16_t y = 0; y < block_height; ++y) {
        uint16_t *row = target + static_cast<std::size_t>(y) * context->width;
        for (uint16_t x = 0; x < block_width; ++x) {
            const std::size_t input = (static_cast<std::size_t>(y) * block_width + x) * 3U;
            const uint16_t color = static_cast<uint16_t>(
                ((bgr[input + 2] & 0xf8U) << 8U) |
                ((bgr[input + 1] & 0xfcU) << 3U) |
                (bgr[input] >> 3U));
            row[rectangle->left + x] = __builtin_bswap16(color);
        }
    }

    if (rectangle->right + 1U == context->width) {
        const uint16_t panel_top = rectangle->top;
        const uint16_t panel_bottom = rectangle->bottom + 1U;
        if (esp_lcd_panel_draw_bitmap(bsp_display_panel(), 0, panel_top,
                                      context->width, panel_bottom, target) != ESP_OK) {
            context->failed = true;
            return 0;
        }
        context->color_pending = true;
    }
    return 1;
}

bool home_show_share_image() {
    char path[HOME_SHARE_PATH_MAX];
    if (!home_profile_share_path_at(s_share_index, path, sizeof(path))) return false;
    FILE *fp = std::fopen(path, "rb");
    if (!fp) {
        ESP_LOGW(kTag, "Cannot open share image: %s", path);
        return false;
    }

    auto *work = static_cast<uint8_t *>(std::malloc(kJpegWorkSize));
    auto *stripe = static_cast<uint16_t *>(
        std::malloc(HOME_SHARE_W * kJpegMcuHeight * sizeof(uint16_t)));
    if (!work || !stripe) {
        ESP_LOGE(kTag, "Alloc failed for share JPEG decoding");
        if (work) std::free(work);
        if (stripe) std::free(stripe);
        std::fclose(fp);
        return false;
    }

    ShareJpegContext context = {
        .fp = fp,
        .stripe = stripe,
        .width = HOME_SHARE_W,
        .height = HOME_SHARE_H,
        .color_pending = false,
        .failed = false,
    };

    JDEC decoder;
    JRESULT res = jd_prepare(&decoder, share_jpeg_input, work, kJpegWorkSize, &context);
    if (res != JDR_OK) {
        ESP_LOGW(kTag, "jd_prepare failed: %d", res);
        std::free(work);
        std::free(stripe);
        std::fclose(fp);
        return false;
    }

    if (decoder.width > HOME_SHARE_W || decoder.height > HOME_SHARE_H) {
        ESP_LOGW(kTag, "Share image dimensions (%ux%u) exceed max (%ux%u)",
                 decoder.width, decoder.height, HOME_SHARE_W, HOME_SHARE_H);
        std::free(work);
        std::free(stripe);
        std::fclose(fp);
        return false;
    }
    context.width = decoder.width;
    context.height = decoder.height;

    res = jd_decomp(&decoder, share_jpeg_output, 0);
    std::fclose(fp);

    if (context.color_pending && bsp_display_io()) {
        esp_lcd_panel_io_tx_param(bsp_display_io(), 0x00, nullptr, 0);
    }

    std::free(work);
    std::free(stripe);

    if (res != JDR_OK || context.failed) {
        ESP_LOGW(kTag, "jd_decomp failed: %d (failed=%d)", res, context.failed);
        return false;
    }

    ESP_LOGI(kTag, "Wallet card displayed: %ux%u color JPEG index=%u free=%u largest=%u",
        decoder.width, decoder.height, s_share_index, (unsigned)esp_get_free_heap_size(),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    return true;
}

void toggle_share_view() {
    if (s_share_visible) {
        bsp_lvgl_lock(-1);
        s_share_visible = false;
        lv_display_t *disp = lv_display_get_default();
        if (disp) lv_display_enable_invalidation(disp, true);
        if (s_screen) lv_obj_invalidate(s_screen);
        bsp_lvgl_unlock();
        return;
    }

    if (!home_profile_has_share_image()) {
        ESP_LOGW(kTag, "UP: no valid wallet card file");
        // 尚未上传随身名片时保留原有的手动天气刷新能力。
        s_force_weather.store(true);
        return;
    }

    bsp_lvgl_lock(-1);
    s_share_index = 0;
    s_share_visible = true;
    lv_display_t *disp = lv_display_get_default();
    if (disp) lv_display_enable_invalidation(disp, false);
    bsp_lvgl_unlock();

    // 在锁外执行文件读取与分块直推屏幕
    if (!home_show_share_image()) {
        bsp_lvgl_lock(-1);
        s_share_visible = false;
        if (disp) lv_display_enable_invalidation(disp, true);
        if (s_screen) lv_obj_invalidate(s_screen);
        bsp_lvgl_unlock();
    }
}

void service_character(uint32_t dt_ms) {
    if (!s_pack_ready || !s_ui_alive.load() || s_share_visible || !app_registry_screen_is_on()) return;
    home_profile_t prof;
    home_profile_get(&prof);
    home_weather_t weather{};
    const bool have_weather = home_weather_get(&weather);
    const bool connected = WifiManager::GetInstance().IsConnected();
    home_trigger_input_t input{};
    input.profile_empty = prof.name[0] == '\0';
    input.wifi_connected = connected;
    input.weather_fetching = s_weather_fetching;
    input.weather_offline = connected && have_weather && weather_sample_is_stale(weather, connected);
    const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    const character_action_id_t before_shown = s_player.shown;
    const uint8_t before_frame = s_player.frame;
    const home_trigger_output_t decision = home_trigger_step(&s_trigger, &input, now);
    if (decision.show_silhouette) {
        character_player_set_empty(&s_player, true);
    } else {
        if (s_player.empty) character_player_set_empty(&s_player, false);
        if (decision.notify) character_player_notify(&s_player, decision.event);
        if (decision.animate) character_player_tick(&s_player, dt_ms);
    }
    if (s_player.shown == before_shown && s_player.frame == before_frame) return;
    if (!bsp_lvgl_lock(200)) return;
    character_hide_locked();
    bsp_lvgl_unlock();
    uint16_t width = 0, height = 0;
    const uint8_t *pixels = nullptr;
    const bool ready = character_prepare(&width, &height, &pixels);
    if (!bsp_lvgl_lock(200)) return;
    if (s_ui_alive.load() && ready) character_commit_locked(width, height, pixels);
    else character_hide_locked();
    bsp_lvgl_unlock();
}

void home_task(void *arg) {
    (void)arg;
    const int64_t start_ms = esp_timer_get_time() / 1000;
    int64_t upload_started_ms = 0;
    bool upload_ps_high = false; // 上传模式是否已切 BALANCED 省电档
    bool clock_on = false;
    uint32_t last_profile_ver = home_profile_version();
    home_profile_t prof;
    home_profile_get(&prof);

    while (s_home_active.load()) {
        const int64_t now_ms = esp_timer_get_time() / 1000;

        if (bsp_lvgl_lock(1000)) {
            if (s_ui_alive.load() && app_registry_screen_is_on() && !s_share_visible) {
                update_clock_labels();
                update_battery_label();
                update_wind_line();
                weather_icon_spin_tick();
            }
            bsp_lvgl_unlock();
        }

        // Wi-Fi 就绪才跑 SNTP;断开即停,避免 lwIP 一直重试。
        const bool connected = WifiManager::GetInstance().IsConnected();
        if (connected && !clock_on) {
            home_clock_start();
            clock_on = true;
        } else if (!connected && clock_on) {
            home_clock_stop();
            clock_on = false;
        }

        // 资料(含头像)变化:先在锁外做文件 IO,再持锁更新 UI。
        const uint32_t profile_ver = home_profile_version();
        if (profile_ver != last_profile_ver) {
            last_profile_ver = profile_ver;
            char previous_lat[HOME_COORD_MAX], previous_lon[HOME_COORD_MAX];
            std::snprintf(previous_lat, sizeof(previous_lat), "%s", prof.lat);
            std::snprintf(previous_lon, sizeof(previous_lon), "%s", prof.lon);
            home_profile_get(&prof);
            if (std::strcmp(previous_lat, prof.lat) || std::strcmp(previous_lon, prof.lon))
                s_force_weather.store(true);
            if (bsp_lvgl_lock(1000)) {
                if (s_ui_alive.load()) apply_profile(&prof);
                bsp_lvgl_unlock();
            }
        }

        // 首次进入延迟 15s;跨页面复用样本,到期自动刷新,手动刷新或换城市立即请求。
        // 熄屏期间不发请求(省电);亮屏后若已到期,下一轮循环立即刷新。
        home_profile_get(&prof);
        const unsigned requests = connected && app_registry_screen_is_on()
            ? s_weather_schedule.due(now_ms, start_ms, s_force_weather.load(), prof) : 0;
        if (requests) {
            s_force_weather.store(false);
            s_weather_schedule.begin(requests, now_ms, prof);
            // 拉取期间天气卡左侧转四点 spinner(每秒转一格),结束后按结果换图标
            s_weather_fetching = true;
            if (bsp_lvgl_lock(1000)) {
                refresh_weather_ui();
                bsp_lvgl_unlock();
            }
            if (requests & WeatherSchedule::Weather) {
                const auto result = home_weather_refresh(prof.lat, prof.lon); // 阻塞数秒,不持锁
                if (s_home_active.load()) s_weather_schedule.finish(WeatherSchedule::Weather, esp_timer_get_time() / 1000, result);
            }
            if (s_home_active.load() && (requests & WeatherSchedule::Air)) {
                const auto result = home_air_quality_refresh(prof.lat, prof.lon);
                if (s_home_active.load()) s_weather_schedule.finish(WeatherSchedule::Air, esp_timer_get_time() / 1000, result);
            }
            s_weather_fetching = false;
            if (!s_home_active.load()) break;
            // 无论成败都要刷新一次:成功换天气图标,失败把 spinner 撤下来
            if (bsp_lvgl_lock(1000)) {
                refresh_weather_ui();
                bsp_lvgl_unlock();
            }
        }

        // 上传模式期间恢复即时下行(手机/设备往返都要快),结束时回到待机省电档。
        // 用电平变化检测,按键开启与 10 分钟自动超时两条路径都覆盖。
        const bool upload_active = home_upload_active();
        if (upload_active != upload_ps_high) {
            upload_ps_high = upload_active;
            WifiManager::GetInstance().SetPowerSaveLevel(
                upload_active ? WifiPowerSaveLevel::BALANCED : WifiPowerSaveLevel::LOW_POWER);
        }

        // 上传模式 10 分钟自动关闭,避免 httpd 长期占着内存。
        if (home_upload_active()) {
            if (upload_started_ms == 0) {
                upload_started_ms = now_ms;
            } else if (now_ms - upload_started_ms >= kUploadTimeoutMs) {
                home_upload_stop();
                upload_started_ms = 0;
            }
        } else {
            upload_started_ms = 0;
        }

        // 1s 周期拆成 10×100ms:stop() 后 ≤100ms 内退出任务,应用切换不再
        // 等满一秒 —— 切入小智/收音机时的过渡黑屏时间显著缩短。
        for (int i = 0; i < 10 && s_home_active.load(); ++i) {
            vTaskDelay(pdMS_TO_TICKS(100));
            if (s_home_active.load()) service_character(100);
        }
    }

    s_task_handle = nullptr;
    s_worker_running.store(false);
    vTaskDelete(NULL);
}

void home_init() {
    home_profile_init();
    home_weather_init();
    // 只有 voice 应用调过 time_sync_init();首页自己调一次保证时区已载入(幂等 NVS 读)。
    time_sync_init();
    size_t blob_count = 0;
    size_t json_len = 0;
    const character_blob_t *blobs = character_embedded_blobs(&blob_count);
    const char *json = character_embedded_pack_json(&json_len);
    s_pack_ready = character_pack_parse(json, json_len, blobs, blob_count, &s_pack) == 0;
    if (s_pack_ready) character_embedded_fill_sizes(&s_pack);
    character_player_init(&s_player, s_pack_ready ? &s_pack : nullptr);
    if (!s_pack_ready) ESP_LOGE(kTag, "default character pack failed to parse");
    ESP_LOGI(kTag, "Home app subsystems ready");
}

void home_start() {
    ESP_LOGI(kTag, "Starting Home app");
    home_weather_allow_requests();
    s_home_active.store(true);
    s_ui_alive.store(true);
    s_share_visible = false;
    s_clock_text[0] = '\0';
    s_date_text[0] = '\0';
    s_batt_soc = -999;
    s_wifi_level = -1;

    home_profile_t prof;
    home_profile_get(&prof);
    const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    home_trigger_reset(&s_trigger, prof.name[0] == '\0', now);
    character_player_init(&s_player, s_pack_ready ? &s_pack : nullptr);
    home_trigger_input_t input{};
    input.profile_empty = prof.name[0] == '\0';
    input.wifi_connected = WifiManager::GetInstance().IsConnected();
    const home_trigger_output_t decision = home_trigger_step(&s_trigger, &input, now);
    uint16_t width = 0, height = 0;
    const uint8_t *pixels = nullptr;
    bool character_ok = false;
    if (s_pack_ready) {
        if (decision.show_silhouette) character_player_set_empty(&s_player, true);
        else if (decision.notify) character_player_notify(&s_player, decision.event);
        character_ok = character_prepare(&width, &height, &pixels);
    }

    bsp_lvgl_lock(-1);
    if (!s_screen) create_ui();
    if (character_ok) character_commit_locked(width, height, pixels);
    apply_profile(&prof);
    update_clock_labels();
    update_battery_label();
    update_wind_line();
    lv_scr_load(s_screen);
    bsp_lvgl_unlock();

    // 栈给 8192 而不是文档里的 4096:本任务内会跑 HTTPS(mbedTLS 握手调用链很深),
    // 4KB 栈在证书校验阶段有溢出风险;另外天气图标走 LVGL TJPEG decoder_info
    // (文件源),它把 4KB 的 TJPGD_WORKBUFF_SIZE 放在栈上(lv_tjpgd.c:110),
    // 6144 在换工具链后实测爆栈(Stack protection fault,2026-09-13)。
    s_worker_running.store(true);
    BaseType_t created = xTaskCreate(home_task, "home_app", 8192, NULL, 4, &s_task_handle);
    if (created != pdPASS) {
        s_worker_running.store(false);
        s_task_handle = nullptr;
        ESP_LOGE(kTag, "Failed to create home task; free heap: %u KB",
                 (unsigned)(esp_get_free_heap_size() / 1024));
        return;
    }
    ESP_LOGI(kTag, "Home app started; free heap: %u KB",
             (unsigned)(esp_get_free_heap_size() / 1024));
}

bool home_prepare_stop() {
    s_home_active.store(false);
    s_ui_alive.store(false);
    home_weather_cancel_requests();
    return !s_worker_running.load();
}

void home_stop() {
    ESP_LOGI(kTag, "Stopping Home app");
    s_home_active.store(false);
    home_weather_cancel_requests();
    // 先撤掉 UI 开关:home_task 持锁刷新前会看它,避免"删屏后任务还在写标签"。
    s_ui_alive.store(false);

    // Registry calls this only after prepare_stop reports completion. Never
    // delete a task inside DNS/TLS: it may still own heap or socket locks.
    if (!home_prepare_stop()) return;

    home_upload_stop();
    home_clock_stop();

    bsp_lvgl_lock(-1);
    if (s_screen) {
        lv_obj_delete(s_screen);
    }
    s_screen = nullptr;
    s_character = nullptr;
    s_lbl_clock = nullptr;
    s_lbl_date = nullptr;
    for (lv_obj_t *&bar : s_wifi_bars) bar = nullptr;
    s_batt = {nullptr, nullptr};
    s_lbl_name = nullptr;
    s_wicon_zone = nullptr;
    s_wicon_visible = false;
    s_wicon_spinning = false;
    s_lbl_city = nullptr;
    s_lbl_wtext = nullptr;
    s_lbl_temp = nullptr;
    s_lbl_wind = nullptr;
    if (s_share_visible) {
        lv_display_t *disp = lv_display_get_default();
        if (disp) lv_display_enable_invalidation(disp, true);
        s_share_visible = false;
    }
    lv_image_cache_drop(&s_frame_dsc);
    bsp_lvgl_unlock();
    character_release();
    ESP_LOGI(kTag, "Home app stopped. Free heap: %u KB",
             (unsigned)(esp_get_free_heap_size() / 1024));
}

void home_on_key(uint8_t btn, app_btn_event_t event, uint16_t mv) {
    (void)mv;
    if (event != BTN_EVT_CLICK) return;

    if (s_share_visible && (btn == BSP_BTN_UP || btn == BSP_BTN_DOWN)) {
        home_share_gallery_t gallery;
        if (home_profile_gallery_get(&gallery) == ESP_OK && gallery.count > 1) {
            const uint8_t previous = s_share_index;
            s_share_index = (s_share_index + gallery.count + (btn == BSP_BTN_UP ? -1 : 1)) % gallery.count;
            if (!home_show_share_image()) {
                s_share_index = previous;
                if (!home_show_share_image()) toggle_share_view();
            }
        }
        return;
    }

    if (btn == BSP_BTN_OK) {
        if (s_share_visible) {
            toggle_share_view();
            return;
        }
        ESP_LOGI(kTag, "Opening app drawer from Home");
        app_registry_switch_to(APP_ID_LAUNCHER);
        return;
    }

    if (btn == BSP_BTN_UP) toggle_share_view();
}

}  // namespace

const passport_app_t g_home_app = {
    .id = APP_ID_HOME,
    .name = "首页",
    .en_name = "HOME",
    .desc = "时钟 · 天气 · 形象",
    .tag = "直连",
    .theme_color = 0xDDB36C,
    .init = home_init,
    .start = home_start,
    .stop = home_stop,
    .on_key = home_on_key,
    .prepare_stop = home_prepare_stop,
};
