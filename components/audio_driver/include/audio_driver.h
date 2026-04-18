#pragma once
#include <stdint.h>
#include <esp_err.h>

#define AUDIO_BUF_SAMPLES 512

esp_err_t audio_driver_init(void);
esp_err_t audio_driver_start(void);
esp_err_t audio_driver_read(int16_t *data, size_t samples);
esp_err_t audio_driver_write(int16_t *data, size_t samples);