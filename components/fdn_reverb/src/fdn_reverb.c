#include "fdn_reverb.h"
#include "presets.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define FDN_LINES 6
#define SAMPLE_RATE 44100

static float *delay_buffers[FDN_LINES];
static uint16_t delay_lengths[FDN_LINES];
static uint16_t write_pos[FDN_LINES];
static float feedback;
static float wet_dry;

esp_err_t fdn_init(reverb_preset_t preset) {
    const reverb_params_t *params = presets_get(preset);
    feedback = params->feedback;
    wet_dry = params->wet_dry;

    for (int i = 0; i < FDN_LINES; i++) {
        delay_lengths[i] = params->delay_lengths[i];
        delay_buffers[i] = (float*)calloc(delay_lengths[i], sizeof(float));
        if (!delay_buffers[i]) return ESP_ERR_NO_MEM;
        write_pos[i] = 0;
    }
    return ESP_OK;
}

void fdn_deinit(void) {
    for (int i = 0; i < FDN_LINES; i++) {
        free(delay_buffers[i]);
        delay_buffers[i] = NULL;
    }
}

void fdn_set_preset(reverb_preset_t preset) {
    const reverb_params_t *params = presets_get(preset);
    feedback = params->feedback;
    wet_dry = params->wet_dry;

    for (int i = 0; i < FDN_LINES; i++) {
        if (delay_lengths[i] != params->delay_lengths[i]) {
            free(delay_buffers[i]);
            delay_lengths[i] = params->delay_lengths[i];
            delay_buffers[i] = (float*)calloc(delay_lengths[i], sizeof(float));
            write_pos[i] = 0;
        }
    }
}

void fdn_process(int16_t *input, int16_t *output, size_t samples) {
    for (size_t n = 0; n < samples; n++) {
        float in_sample = input[n] / 32768.0f;
        float sum = 0.0f;
        float delay_out[FDN_LINES];

        // 从延迟线读取
        for (int i = 0; i < FDN_LINES; i++) {
            uint16_t read_pos = (write_pos[i] + 1) % delay_lengths[i];
            delay_out[i] = delay_buffers[i][read_pos];
            sum += delay_out[i];
        }

        // Householder反馈矩阵 (简化)
        float feedback_sum = 0.0f;
        for (int i = 0; i < FDN_LINES; i++) {
            float fb = 0.5f * (sum - delay_out[i]) * feedback;
            delay_buffers[i][write_pos[i]] = in_sample + fb;
            feedback_sum += delay_out[i];
            write_pos[i] = (write_pos[i] + 1) % delay_lengths[i];
        }

        // 混合输出
        float out_sample = in_sample * (1.0f - wet_dry) + feedback_sum * wet_dry / FDN_LINES;
        output[n] = (int16_t)(out_sample * 32767.0f);
    }
}