#include "presets.h"

static const reverb_params_t preset_data[REVERB_COUNT] = {
    // 房间混响
    {
        .delay_lengths = {929, 1151, 1409, 1619, 1861, 2063},
        .feedback = 0.35f,
        .wet_dry = 0.7f
    },
    // 板式混响
    {
        .delay_lengths = {1657, 2053, 2521, 2903, 3313, 3677},
        .feedback = 0.55f,
        .wet_dry = 0.7f
    },
    // 大厅混响
    {
        .delay_lengths = {2969, 3677, 4523, 5209, 5927, 6577},
        .feedback = 0.78f,
        .wet_dry = 0.7f
    }
};

const reverb_params_t* presets_get(reverb_preset_t preset) {
    if (preset >= REVERB_COUNT) return &preset_data[0];
    return &preset_data[preset];
}