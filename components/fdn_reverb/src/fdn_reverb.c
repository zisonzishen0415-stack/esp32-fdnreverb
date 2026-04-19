#include "fdn_reverb.h"
#include "presets.h"
#include <stdlib.h>

#define FDN_LINES 8
#define DAMPING_FACTOR 0.85f
#define FB_DAMPING_FACTOR 0.90f
#define POST_DELAY_LEN 13229
#define POST_DAMP 0.6f

static float *delay_buf_l[FDN_LINES];
static float *delay_buf_r[FDN_LINES];
static int delay_len[FDN_LINES];
static int write_pos_l[FDN_LINES];
static int write_pos_r[FDN_LINES];
static float damp_state_l[FDN_LINES];
static float damp_state_r[FDN_LINES];
static float fb_damp_l[FDN_LINES];
static float fb_damp_r[FDN_LINES];

static float post_delay_l[POST_DELAY_LEN];
static float post_delay_r[POST_DELAY_LEN];
static int post_pos_l = 0;
static int post_pos_r = 0;
static float post_damp_state_l = 0.0f;
static float post_damp_state_r = 0.0f;

esp_err_t fdn_init(void) {
    const reverb_params_t *p = presets_get();
    
    for (int i = 0; i < FDN_LINES; i++) {
        delay_len[i] = p->delay_lengths[i];
        delay_buf_l[i] = (float*)calloc(delay_len[i], sizeof(float));
        delay_buf_r[i] = (float*)calloc(delay_len[i], sizeof(float));
        if (!delay_buf_l[i] || !delay_buf_r[i]) return ESP_ERR_NO_MEM;
        write_pos_l[i] = 0;
        write_pos_r[i] = 0;
        damp_state_l[i] = 0.0f;
        damp_state_r[i] = 0.0f;
        fb_damp_l[i] = 0.0f;
        fb_damp_r[i] = 0.0f;
    }
    
    for (int i = 0; i < POST_DELAY_LEN; i++) {
        post_delay_l[i] = 0.0f;
        post_delay_r[i] = 0.0f;
    }
    
    return ESP_OK;
}

void fdn_deinit(void) {
    for (int i = 0; i < FDN_LINES; i++) {
        free(delay_buf_l[i]);
        free(delay_buf_r[i]);
    }
}

static inline float lpf(float in, float *state, float coeff) {
    *state = *state * coeff + in * (1.0f - coeff);
    return *state;
}

void fdn_process_stereo(int16_t *in, int16_t *out, size_t n) {
    const reverb_params_t *p = presets_get();
    float fb = p->feedback;
    float wd = p->wet_dry;
    
    for (size_t i = 0; i < n; i += 2) {
        float l_in = in[i] / 32768.0f;
        float r_in = in[i+1] / 32768.0f;
        
        float l_sum = 0.0f, r_sum = 0.0f;
        float l_del[FDN_LINES], r_del[FDN_LINES];
        
        for (int j = 0; j < FDN_LINES; j++) {
            int rpos = (write_pos_l[j] + 1) % delay_len[j];
            l_del[j] = lpf(delay_buf_l[j][rpos], &damp_state_l[j], DAMPING_FACTOR);
            r_del[j] = lpf(delay_buf_r[j][rpos], &damp_state_r[j], DAMPING_FACTOR);
            l_sum += l_del[j];
            r_sum += r_del[j];
        }
        
        float l_avg = l_sum / FDN_LINES;
        float r_avg = r_sum / FDN_LINES;
        
        for (int j = 0; j < FDN_LINES; j++) {
            float l_fb_raw = (l_avg - l_del[j] * 0.125f) * fb;
            float r_fb_raw = (r_avg - r_del[j] * 0.125f) * fb;
            float l_fb = lpf(l_fb_raw, &fb_damp_l[j], FB_DAMPING_FACTOR);
            float r_fb = lpf(r_fb_raw, &fb_damp_r[j], FB_DAMPING_FACTOR);
            delay_buf_l[j][write_pos_l[j]] = l_in + l_fb;
            delay_buf_r[j][write_pos_r[j]] = r_in + r_fb;
            write_pos_l[j] = (write_pos_l[j] + 1) % delay_len[j];
            write_pos_r[j] = (write_pos_r[j] + 1) % delay_len[j];
        }
        
        float l_wet_raw = l_sum * wd * 0.25f;
        float r_wet_raw = r_sum * wd * 0.25f;
        
        int post_rpos_l = (post_pos_l + POST_DELAY_LEN - 1) % POST_DELAY_LEN;
        int post_rpos_r = (post_pos_r + POST_DELAY_LEN - 1) % POST_DELAY_LEN;
        float post_l = lpf(post_delay_l[post_rpos_l], &post_damp_state_l, POST_DAMP);
        float post_r = lpf(post_delay_r[post_rpos_r], &post_damp_state_r, POST_DAMP);
        
        post_delay_l[post_pos_l] = l_wet_raw + post_l * 0.5f;
        post_delay_r[post_pos_r] = r_wet_raw + post_r * 0.5f;
        post_pos_l = (post_pos_l + 1) % POST_DELAY_LEN;
        post_pos_r = (post_pos_r + 1) % POST_DELAY_LEN;
        
        float l_wet = l_wet_raw + post_l * 0.45f;
        float r_wet = r_wet_raw + post_r * 0.45f;
        
        float l_out = l_in * (1.0f - wd) + l_wet;
        float r_out = r_in * (1.0f - wd) + r_wet;
        
        if (l_out > 1.0f) l_out = 1.0f;
        if (l_out < -1.0f) l_out = -1.0f;
        if (r_out > 1.0f) r_out = 1.0f;
        if (r_out < -1.0f) r_out = -1.0f;
        
        out[i] = (int16_t)(l_out * 32767.0f);
        out[i+1] = (int16_t)(r_out * 32767.0f);
    }
}