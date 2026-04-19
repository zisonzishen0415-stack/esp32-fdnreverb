#include "presets.h"

static const reverb_params_t preset = {
    .delay_lengths = {1499, 1721, 1987, 2239, 2503, 2789, 3061, 3359},
    .feedback = 0.85f,
    .wet_dry = 0.35f
};

const reverb_params_t* presets_get(void) {
    return &preset;
}