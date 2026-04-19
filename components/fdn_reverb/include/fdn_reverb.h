#pragma once
#include <stdint.h>
#include <esp_err.h>

esp_err_t fdn_init(void);
void fdn_deinit(void);
void fdn_process_stereo(int16_t *input, int16_t *output, size_t samples);