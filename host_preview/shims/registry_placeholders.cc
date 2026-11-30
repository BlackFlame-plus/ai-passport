/* Host-preview placeholders for apps not yet listed in passport_host_preview.cmake.
 * Owned by this project — not by DevTools. */
#include "apps/app_base.h"
#include "app_fonts.h"
#include "bsp_display.h"
#include "lvgl.h"
#include "ui_pixel.h"

namespace {

struct Place {
    lv_obj_t *screen = nullptr;
};

void start_place(Place *p, const char *title)
{
    if (p->screen) return;
    if (!bsp_lvgl_lock(1000)) return;
    p->screen = ui_pixel_screen_create(title);
    lv_obj_t *panel = ui_pixel_panel_create(p->screen, 18, 70, 204, 140, UI_SURFACE);
    lv_obj_t *line = ui_pixel_label(panel, "host_preview 未编入此应用源码", &buddy_font_16, UI_TEXT);
    lv_obj_align(line, LV_ALIGN_CENTER, 0, 0);
    lv_screen_load(p->screen);
    bsp_lvgl_unlock();
}

void stop_place(Place *p)
{
    if (!p->screen) return;
    if (!bsp_lvgl_lock(1000)) return;
    lv_obj_delete(p->screen);
    p->screen = nullptr;
    bsp_lvgl_unlock();
}

}  // namespace

#define PLACE_APP(symbol, id_enum, cname, en, tag_text, color)            \
    static Place s_##symbol;                                              \
    static void symbol##_start(void) { start_place(&s_##symbol, cname); } \
    static void symbol##_stop(void) { stop_place(&s_##symbol); }          \
    static void symbol##_key(uint8_t, app_btn_event_t, uint16_t) {}       \
    extern const passport_app_t symbol;                                   \
    const passport_app_t symbol = {                                       \
        .id = id_enum,                                                    \
        .name = cname,                                                    \
        .en_name = en,                                                    \
        .desc = "host_preview placeholder",                               \
        .tag = tag_text,                                                  \
        .theme_color = color,                                             \
        .init = nullptr,                                                  \
        .start = symbol##_start,                                          \
        .stop = symbol##_stop,                                            \
        .on_key = symbol##_key,                                            \
        .prepare_stop = nullptr,                                          \
        .on_back = nullptr,                                               \
    }

PLACE_APP(g_radio_app, APP_ID_RADIO, "城市收音机", "RADIO", "Wi-Fi", 0x5BA3A0);
PLACE_APP(g_voice_app, APP_ID_VOICE, "随身 AI 语音", "VOICE", "BLE", 0xDDB36C);
PLACE_APP(g_xiaozhi_app, APP_ID_XIAOZHI, "小智 AI", "GROK", "云", 0x7CB342);
PLACE_APP(g_muse_app, APP_ID_MUSE, "Muse", "MUSE", "BLE", 0xEC407A);
PLACE_APP(g_netease_app, APP_ID_NETEASE, "音乐播放器", "MUSIC", "Wi-Fi", 0x66BB6A);

extern "C" void xiaozhi_app_request_conversation(void) {}
