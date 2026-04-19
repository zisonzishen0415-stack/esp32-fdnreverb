# Input Noise Filtering Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add biquad filters (HPF 50Hz + LPF 12kHz) at input to reduce noise before reverb processing.

**Architecture:** Two second-order IIR filters per channel (4 total) implemented as biquads with pre-computed coefficients. Filters run on normalized float input, before delay line processing.

**Tech Stack:** ESP-IDF C, biquad IIR filters, SPIRAM for delay buffers (unchanged)

---

### Task 1: Add filter state and coefficient constants

**Files:**
- Modify: `components/fdn_reverb/src/fdn_reverb.c:1-14`

- [ ] **Step 1: Add filter state variables and coefficients**

Add after the existing global variables (around line 12):

```c
// Biquad filter coefficients (pre-computed for 44100Hz sample rate)
// High-pass 50Hz, Q=0.707
#define HP_B0 0.9975f
#define HP_B1 -1.995f
#define HP_B2 0.9975f
#define HP_A1 -1.99f
#define HP_A2 0.99f

// Low-pass 12kHz, Q=0.707
#define LP_B0 0.333f
#define LP_B1 0.667f
#define LP_B2 0.333f
#define LP_A1 0.157f
#define LP_A2 0.175f

// Filter states for each channel
static float hp_x1_l, hp_x2_l, hp_y1_l, hp_y2_l;
static float hp_x1_r, hp_x2_r, hp_y1_r, hp_y2_r;
static float lp_x1_l, lp_x2_l, lp_y1_l, lp_y2_l;
static float lp_x1_r, lp_x2_r, lp_y1_r, lp_y2_r;
```

- [ ] **Step 2: Build to verify syntax**

Run: `idf.py build`
Expected: Build succeeds, no syntax errors

- [ ] **Step 3: Commit**

```bash
git add components/fdn_reverb/src/fdn_reverb.c
git commit -m "feat: add biquad filter coefficients and state variables"
```

---

### Task 2: Initialize filter states in fdn_init

**Files:**
- Modify: `components/fdn_reverb/src/fdn_reverb.c:14-31`

- [ ] **Step 1: Add filter state initialization**

Modify `fdn_init()` to clear filter states after the delay buffer initialization (around line 28, before `return ESP_OK;`):

```c
    // Initialize filter states to zero
    hp_x1_l = hp_x2_l = hp_y1_l = hp_y2_l = 0.0f;
    hp_x1_r = hp_x2_r = hp_y1_r = hp_y2_r = 0.0f;
    lp_x1_l = lp_x2_l = lp_y1_l = lp_y2_l = 0.0f;
    lp_x1_r = lp_x2_r = lp_y1_r = lp_y2_r = 0.0f;

    return ESP_OK;
```

- [ ] **Step 2: Build to verify**

Run: `idf.py build`
Expected: Build succeeds

- [ ] **Step 3: Commit**

```bash
git add components/fdn_reverb/src/fdn_reverb.c
git commit -m "feat: initialize biquad filter states in fdn_init"
```

---

### Task 3: Implement biquad filter helper function

**Files:**
- Modify: `components/fdn_reverb/src/fdn_reverb.c:39-92`

- [ ] **Step 1: Add biquad filter function**

Add a static helper function before `fdn_process_stereo()` (around line 39):

```c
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
```

- [ ] **Step 2: Build to verify**

Run: `idf.py build`
Expected: Build succeeds

- [ ] **Step 3: Commit**

```bash
git add components/fdn_reverb/src/fdn_reverb.c
git commit -m "feat: add biquad filter helper function"
```

---

### Task 4: Apply filters in fdn_process_stereo

**Files:**
- Modify: `components/fdn_reverb/src/fdn_reverb.c:46-73`

- [ ] **Step 1: Apply high-pass and low-pass filters to input**

Modify the input processing section in `fdn_process_stereo()`. After the input normalization (around line 47-48), add filtering:

```c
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
```

- [ ] **Step 2: Build to verify**

Run: `idf.py build`
Expected: Build succeeds

- [ ] **Step 3: Flash and test**

Run: `idf.py -p /dev/ttyUSB0 flash monitor`
Expected: Audio output plays, listen for reduced noise, no distortion or artifacts

- [ ] **Step 4: Commit**

```bash
git add components/fdn_reverb/src/fdn_reverb.c
git commit -m "feat: apply biquad HPF and LPF filters at input before reverb"
```

---

### Task 5: Final verification and integration commit

**Files:**
- None (verification only)

- [ ] **Step 1: Run full build**

Run: `idf.py build`
Expected: Clean build with no warnings

- [ ] **Step 2: Flash and audio test**

Run: `idf.py -p /dev/ttyUSB0 flash monitor`
Listen for:
- Low-frequency rumble (< 50Hz) should be reduced
- High-frequency hiss (> 12kHz) should be reduced
- Mid-range audio (vocals, instruments) should sound natural
- No clipping or distortion

- [ ] **Step 3: Check git status**

Run: `git status`
Expected: All changes committed

- [ ] **Step 4: Log completion**

If all tests pass, the implementation is complete. The input signal now passes through HPF (50Hz) → LPF (12kHz) before entering the FDN reverb.