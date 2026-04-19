#include "fdn_reverb.h"
#include "presets.h"
#include <stdlib.h>
#include <esp_heap_caps.h>

#define FDN_LINES 8

static float *delay_buf_l[FDN_LINES];
static float *delay_buf_r[FDN_LINES];
static int delay_len[FDN_LINES];
static int write_pos_l[FDN_LINES];
static int write_pos_r[FDN_LINES];

// Biquad filter coefficients (pre-computed for 44100Hz sample rate)
// High-pass 50Hz, Q=0.707
#define HP_B0 0.9975f
#define HP_B1 -1.995f
#define HP_B2 0.9975f
#define HP_A1 -1.99f
#define HP_A2 0.99f

// Low-pass 12kHz, Q=0.707 (input filter)
#define LP_B0 0.333f
#define LP_B1 0.667f
#define LP_B2 0.333f
#define LP_A1 0.157f
#define LP_A2 0.175f

// Low-pass 8kHz, Q=0.707 (wet output filter for sibilance reduction)
#define LP8_B0 0.1772f
#define LP8_B1 0.3545f
#define LP8_B2 0.1772f
#define LP8_A1 -0.5087f
#define LP8_A2 0.2176f

// Filter states for each channel
static float hp_x1_l, hp_x2_l, hp_y1_l, hp_y2_l;
static float hp_x1_r, hp_x2_r, hp_y1_r, hp_y2_r;
static float lp_x1_l, lp_x2_l, lp_y1_l, lp_y2_l;
static float lp_x1_r, lp_x2_r, lp_y1_r, lp_y2_r;
// 8kHz LPF states for wet signal
static float lp8_x1_l, lp8_x2_l, lp8_y1_l, lp8_y2_l;
static float lp8_x1_r, lp8_x2_r, lp8_y1_r, lp8_y2_r;

esp_err_t fdn_init(void) {
    const reverb_params_t *p = presets_get();

    for (int i = 0; i < FDN_LINES; i++) {
        delay_len[i] = p->delay_lengths[i];
        delay_buf_l[i] = (float*)heap_caps_malloc(delay_len[i] * sizeof(float), MALLOC_CAP_SPIRAM);
        delay_buf_r[i] = (float*)heap_caps_malloc(delay_len[i] * sizeof(float), MALLOC_CAP_SPIRAM);
        if (!delay_buf_l[i] || !delay_buf_r[i]) return ESP_ERR_NO_MEM;
        for (int k = 0; k < delay_len[i]; k++) {
            delay_buf_l[i][k] = 0.0f;
            delay_buf_r[i][k] = 0.0f;
        }
        write_pos_l[i] = 0;
        write_pos_r[i] = 0;
    }

    // Initialize filter states to zero
    hp_x1_l = hp_x2_l = hp_y1_l = hp_y2_l = 0.0f;
    hp_x1_r = hp_x2_r = hp_y1_r = hp_y2_r = 0.0f;
    lp_x1_l = lp_x2_l = lp_y1_l = lp_y2_l = 0.0f;
    lp_x1_r = lp_x2_r = lp_y1_r = lp_y2_r = 0.0f;
    lp8_x1_l = lp8_x2_l = lp8_y1_l = lp8_y2_l = 0.0f;
    lp8_x1_r = lp8_x2_r = lp8_y1_r = lp8_y2_r = 0.0f;

    return ESP_OK;
}

void fdn_deinit(void) {
    for (int i = 0; i < FDN_LINES; i++) {
        free(delay_buf_l[i]);
        free(delay_buf_r[i]);
    }
}

static float biquad_filter(float input, float b0, float b1, float b2,
                           float a1, float a2,
                           float *x1, float *x2, float *y1, float *y2) {
    float output = b0 * input + b1 * (*x1) + b2 * (*x2)
                   - a1 * (*y1) - a2 * (*y2);
    *x2 = *x1;
    *x1 = input;
    *y2 = *y1;
    *y1 = output;
    return output;
}

void fdn_process_stereo(int16_t *in, int16_t *out, size_t n) {
    const reverb_params_t *p = presets_get();
    float fb = p->feedback;
    float wd = p->wet_dry;
    float scale = 1.0f / FDN_LINES;

    for (size_t i = 0; i < n; i += 2) {
        float l_in = in[i] / 32768.0f;
        float r_in = in[i+1] / 32768.0f;

        // Apply high-pass filter (50Hz cutoff)
        l_in = biquad_filter(l_in, HP_B0, HP_B1, HP_B2, HP_A1, HP_A2,
                             &hp_x1_l, &hp_x2_l, &hp_y1_l, &hp_y2_l);
        r_in = biquad_filter(r_in, HP_B0, HP_B1, HP_B2, HP_A1, HP_A2,
                             &hp_x1_r, &hp_x2_r, &hp_y1_r, &hp_y2_r);

        // Apply low-pass filter (12kHz cutoff)
        l_in = biquad_filter(l_in, LP_B0, LP_B1, LP_B2, LP_A1, LP_A2,
                             &lp_x1_l, &lp_x2_l, &lp_y1_l, &lp_y2_l);
        r_in = biquad_filter(r_in, LP_B0, LP_B1, LP_B2, LP_A1, LP_A2,
                             &lp_x1_r, &lp_x2_r, &lp_y1_r, &lp_y2_r);

        float l_sum = 0.0f, r_sum = 0.0f;

        for (int j = 0; j < FDN_LINES; j++) {
            int rpos = (write_pos_l[j] + 1) % delay_len[j];
            l_sum += delay_buf_l[j][rpos];
            r_sum += delay_buf_r[j][rpos];
        }

        float l_avg = l_sum * scale;
        float r_avg = r_sum * scale;

        for (int j = 0; j < FDN_LINES; j++) {
            int rpos = (write_pos_l[j] + 1) % delay_len[j];
            float l_del = delay_buf_l[j][rpos];
            float r_del = delay_buf_r[j][rpos];

            float l_fb = (l_avg - l_del) * fb;
            float r_fb = (r_avg - r_del) * fb;

            delay_buf_l[j][write_pos_l[j]] = l_in * 0.5f + l_fb;
            delay_buf_r[j][write_pos_r[j]] = r_in * 0.5f + r_fb;
            write_pos_l[j] = (write_pos_l[j] + 1) % delay_len[j];
            write_pos_r[j] = (write_pos_r[j] + 1) % delay_len[j];
        }

        float l_fdn = l_sum * 0.5f;
        float r_fdn = r_sum * 0.5f;

        float l_wet = l_fdn * wd;
        float r_wet = r_fdn * wd;

        // Apply 8kHz LPF to wet signal for sibilance reduction
        l_wet = biquad_filter(l_wet, LP8_B0, LP8_B1, LP8_B2, LP8_A1, LP8_A2,
                              &lp8_x1_l, &lp8_x2_l, &lp8_y1_l, &lp8_y2_l);
        r_wet = biquad_filter(r_wet, LP8_B0, LP8_B1, LP8_B2, LP8_A1, LP8_A2,
                              &lp8_x1_r, &lp8_x2_r, &lp8_y1_r, &lp8_y2_r);

        float l_out = l_in * (1.0f - wd * 0.5f) + l_wet;
        float r_out = r_in * (1.0f - wd * 0.5f) + r_wet;

        if (l_out > 1.0f) l_out = 1.0f;
        if (l_out < -1.0f) l_out = -1.0f;
        if (r_out > 1.0f) r_out = 1.0f;
        if (r_out < -1.0f) r_out = -1.0f;

        out[i] = (int16_t)(l_out * 32767.0f);
        out[i+1] = (int16_t)(r_out * 32767.0f);
    }
}