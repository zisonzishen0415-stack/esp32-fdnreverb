#pragma once
#include <stdint.h>

typedef struct {
    uint16_t delay_lengths[8];
    float feedback;
    float wet_dry;
} reverb_params_t;

const reverb_params_t* presets_get(void);