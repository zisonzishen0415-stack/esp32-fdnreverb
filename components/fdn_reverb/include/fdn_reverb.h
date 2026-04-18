#pragma once
#include "presets.h"
#include <stdint.h>
#include <esp_err.h>

esp_err_t fdn_init(reverb_preset_t preset);
void fdn_deinit(void);
void fdn_process(int16_t *input, int16_t *output, size_t samples);
void fdn_set_preset(reverb_preset_t preset);