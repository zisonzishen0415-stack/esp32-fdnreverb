#pragma once
#include "presets.h"
#include <esp_err.h>

esp_err_t input_init(void);
reverb_preset_t input_get_current_preset(void);
bool input_check_switch(void);