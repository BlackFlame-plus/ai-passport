#pragma once
#include "esp_err.h"
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
esp_err_t bsp_audio_init(void);
esp_err_t bsp_audio_init_capture(void);
esp_err_t bsp_audio_init_playback(void);
esp_err_t bsp_audio_init_feedback(void);
void bsp_audio_deinit(void);
void bsp_audio_prepare_sleep(void);
esp_err_t bsp_audio_set_format(uint32_t hz, uint8_t bits, uint8_t ch);
esp_err_t bsp_audio_write(const void *pcm, size_t bytes);
esp_err_t bsp_audio_read(void *pcm, size_t bytes);
void bsp_audio_set_volume(uint8_t percent);
void bsp_audio_set_alert_volume(uint8_t percent);
void bsp_audio_set_master_volume(uint8_t percent);
uint8_t bsp_audio_get_master_volume(void);
#ifdef __cplusplus
}
#endif
