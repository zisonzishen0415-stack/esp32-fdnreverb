#pragma once
#include <stdint.h>

typedef enum {
    REVERB_ROOM,
    REVERB_PLATE,
    REVERB_HALL,
    REVERB_COUNT
} reverb_preset_t;

typedef struct {
    uint16_t delay_lengths[6];
    float feedback;
    float wet_dry;
} reverb_params_t;

const reverb_params_t* presets_get(reverb_preset_t preset);