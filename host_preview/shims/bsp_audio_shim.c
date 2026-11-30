#include "bsp_audio.h"
#include <string.h>

static uint8_t s_master = 80;

esp_err_t bsp_audio_init(void) { return ESP_OK; }
esp_err_t bsp_audio_init_capture(void) { return ESP_OK; }
esp_err_t bsp_audio_init_playback(void) { return ESP_OK; }
esp_err_t bsp_audio_init_feedback(void) { return ESP_OK; }
void bsp_audio_deinit(void) {}
void bsp_audio_prepare_sleep(void) {}
esp_err_t bsp_audio_set_format(uint32_t, uint8_t, uint8_t) { return ESP_OK; }
esp_err_t bsp_audio_write(const void *, size_t) { return ESP_OK; }
esp_err_t bsp_audio_read(void *pcm, size_t bytes)
{
    if (pcm && bytes) memset(pcm, 0, bytes);
    return ESP_OK;
}
void bsp_audio_set_volume(uint8_t) {}
void bsp_audio_set_alert_volume(uint8_t) {}
void bsp_audio_set_master_volume(uint8_t percent) { s_master = percent; }
uint8_t bsp_audio_get_master_volume(void) { return s_master; }
