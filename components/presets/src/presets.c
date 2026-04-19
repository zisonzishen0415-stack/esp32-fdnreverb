#include "presets.h"

static const reverb_params_t preset = {
    .delay_lengths = {4423, 5297, 6173, 7057, 7919, 8821, 9697, 11027},
    .feedback = 0.96f,
    .wet_dry = 0.50f
};

const reverb_params_t* presets_get(void) {
    return &preset;
}