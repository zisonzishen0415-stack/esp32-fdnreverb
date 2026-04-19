# FDN混响效果器实现计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在ESP32 LyraT 4.3上实现实时FDN混响效果器，支持三种预设切换。

**Architecture:** 双缓冲架构，三个FreeRTOS任务（音频I/O、FDN处理、按键检测），I2S+ES8388音频接口。

**Tech Stack:** ESP-IDF v5.0+, FreeRTOS, I2S, I2C, GPIO

---

## 文件结构

| 文件 | 职责 |
|------|------|
| `CMakeLists.txt` | 项目顶层构建配置 |
| `sdkconfig.defaults` | ESP-IDF默认配置 |
| `main/CMakeLists.txt` | main组件构建 |
| `main/main.c` | 任务创建与协调 |
| `components/audio_driver/CMakeLists.txt` | audio_driver构建 |
| `components/audio_driver/include/audio_driver.h` | 音频驱动头文件 |
| `components/audio_driver/src/audio_driver.c` | ES8388+I2S实现 |
| `components/presets/CMakeLists.txt` | presets构建 |
| `components/presets/include/presets.h` | 预设头文件 |
| `components/presets/src/presets.c` | 三种预设参数 |
| `components/fdn_reverb/CMakeLists.txt` | fdn_reverb构建 |
| `components/fdn_reverb/include/fdn_reverb.h` | FDN头文件 |
| `components/fdn_reverb/src/fdn_reverb.c` | FDN算法实现 |
| `components/input_handler/CMakeLists.txt` | input_handler构建 |
| `components/input_handler/include/input_handler.h` | 输入处理头文件 |
| `components/input_handler/src/input_handler.c` | 按键检测实现 |

---

### Task 1: 项目骨架搭建

**Files:**
- Create: `CMakeLists.txt`
- Create: `sdkconfig.defaults`
- Create: `main/CMakeLists.txt`

- [ ] **Step 1: 创建顶层CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(fdnreverb)
```

- [ ] **Step 2: 创建sdkconfig.defaults**

```
CONFIG_IDF_TARGET="esp32"
CONFIG_FREERTOS_HZ=1000
CONFIG_I2S_ENABLE=1
```

- [ ] **Step 3: 创建main/CMakeLists.txt**

```cmake
idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES audio_driver fdn_reverb presets input_handler)
```

- [ ] **Step 4: 提交**

```bash
git add CMakeLists.txt sdkconfig.defaults main/CMakeLists.txt
git commit -m "feat: project skeleton setup"
```

---

### Task 2: 预设模块

**Files:**
- Create: `components/presets/CMakeLists.txt`
- Create: `components/presets/include/presets.h`
- Create: `components/presets/src/presets.c`

- [ ] **Step 1: 创建presets/CMakeLists.txt**

```cmake
idf_component_register(SRCS "src/presets.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_common)
```

- [ ] **Step 2: 创建presets.h**

```c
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
```

- [ ] **Step 3: 创建presets.c**

```c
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
```

- [ ] **Step 4: 提交**

```bash
git add components/presets/
git commit -m "feat: add presets component"
```

---

### Task 3: FDN混响算法

**Files:**
- Create: `components/fdn_reverb/CMakeLists.txt`
- Create: `components/fdn_reverb/include/fdn_reverb.h`
- Create: `components/fdn_reverb/src/fdn_reverb.c`

- [ ] **Step 1: 创建fdn_reverb/CMakeLists.txt**

```cmake
idf_component_register(SRCS "src/fdn_reverb.c"
                       INCLUDE_DIRS "include"
                       REQUIRES presets esp_common freertos)
```

- [ ] **Step 2: 创建fdn_reverb.h**

```c
#pragma once
#include "presets.h"
#include <stdint.h>
#include <esp_err.h>

esp_err_t fdn_init(reverb_preset_t preset);
void fdn_process(int16_t *input, int16_t *output, size_t samples);
void fdn_set_preset(reverb_preset_t preset);
```

- [ ] **Step 3: 创建fdn_reverb.c**

```c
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
```

- [ ] **Step 4: 提交**

```bash
git add components/fdn_reverb/
git commit -m "feat: add fdn_reverb component"
```

---

### Task 4: 音频驱动

**Files:**
- Create: `components/audio_driver/CMakeLists.txt`
- Create: `components/audio_driver/include/audio_driver.h`
- Create: `components/audio_driver/src/audio_driver.c`

**LyraT 4.3 GPIO引脚**:
- I2S BCK: GPIO5
- I2S WS: GPIO25
- I2S DO: GPIO26
- I2S DI: GPIO35
- I2C SDA: GPIO18
- I2C SCL: GPIO23

- [ ] **Step 1: 创建audio_driver/CMakeLists.txt**

```cmake
idf_component_register(SRCS "src/audio_driver.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_common freertos)
```

- [ ] **Step 2: 创建audio_driver.h**

```c
#pragma once
#include <stdint.h>
#include <esp_err.h>

#define AUDIO_BUF_SAMPLES 512

esp_err_t audio_driver_init(void);
esp_err_t audio_driver_start(void);
esp_err_t audio_driver_read(int16_t *data, size_t samples);
esp_err_t audio_driver_write(int16_t *data, size_t samples);
```

- [ ] **Step 3: 创建audio_driver.c**

```c
#include "audio_driver.h"
#include <driver/i2s.h>
#include <driver/i2c.h>
#include <esp_log.h>

#define I2S_NUM I2S_NUM_0
#define I2S_BCK 5
#define I2S_WS 25
#define I2S_DO 26
#define I2S_DI 35
#define I2C_SDA 18
#define I2C_SCL 23
#define ES8388_ADDR 0x10

static const char *TAG = "audio_driver";

static esp_err_t es8388_write(uint8_t reg, uint8_t val) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ES8388_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, val, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_0, cmd, 1000);
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t es8388_init(void) {
    // 复位
    es8388_write(0x00, 0x80);
    es8388_write(0x00, 0x00);

    // 设置为从模式，44.1kHz
    es8388_write(0x01, 0x50);

    // ADC配置：使能，LINE IN
    es8388_write(0x02, 0xF3);
    es8388_write(0x03, 0x10);

    // DAC配置：使能
    es8388_write(0x04, 0x3C);

    // 输出配置：耳机输出
    es8388_write(0x05, 0x04);
    es8388_write(0x06, 0x0C);

    // 0dB输入增益
    es8388_write(0x09, 0x00);

    // -6dB输出音量
    es8388_write(0x0A, 0x03);
    es8388_write(0x0B, 0x03);

    return ESP_OK;
}

esp_err_t audio_driver_init(void) {
    // I2C初始化
    i2c_config_t i2c_cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000
    };
    i2c_param_config(I2C_NUM_0, &i2c_cfg);
    i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);

    // ES8388初始化
    esp_err_t ret = es8388_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ES8388 init failed");
        return ret;
    }

    // I2S初始化
    i2s_config_t i2s_cfg = {
        .mode = I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX,
        .sample_rate = 44100,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 2,
        .dma_buf_len = AUDIO_BUF_SAMPLES * 2,
        .use_apll = true,
        .tx_desc_auto_clear = true
    };

    i2s_pin_config_t pin_cfg = {
        .bck_io_num = I2S_BCK,
        .ws_io_num = I2S_WS,
        .data_out_num = I2S_DO,
        .data_in_num = I2S_DI
    };

    ret = i2s_driver_install(I2S_NUM, &i2s_cfg, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S driver install failed");
        return ret;
    }
    i2s_set_pin(I2S_NUM, &pin_cfg);

    ESP_LOGI(TAG, "Audio driver initialized");
    return ESP_OK;
}

esp_err_t audio_driver_start(void) {
    i2s_zero_dma_buffer(I2S_NUM);
    return ESP_OK;
}

esp_err_t audio_driver_read(int16_t *data, size_t samples) {
    size_t bytes_read;
    i2s_read(I2S_NUM, data, samples * sizeof(int16_t), &bytes_read, portMAX_DELAY);
    return ESP_OK;
}

esp_err_t audio_driver_write(int16_t *data, size_t samples) {
    size_t bytes_written;
    i2s_write(I2S_NUM, data, samples * sizeof(int16_t), &bytes_written, portMAX_DELAY);
    return ESP_OK;
}
```

- [ ] **Step 4: 提交**

```bash
git add components/audio_driver/
git commit -m "feat: add audio_driver component"
```

---

### Task 5: 输入处理

**Files:**
- Create: `components/input_handler/CMakeLists.txt`
- Create: `components/input_handler/include/input_handler.h`
- Create: `components/input_handler/src/input_handler.c`

**LyraT 4.3按键引脚**:
- KEY1: GPIO36
- KEY2: GPIO39
- KEY3: GPIO34
- LED: GPIO22

- [ ] **Step 1: 创建input_handler/CMakeLists.txt**

```cmake
idf_component_register(SRCS "src/input_handler.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_common freertos presets)
```

- [ ] **Step 2: 创建input_handler.h**

```c
#pragma once
#include "presets.h"
#include <esp_err.h>

esp_err_t input_init(void);
reverb_preset_t input_get_current_preset(void);
bool input_check_switch(void);
```

- [ ] **Step 3: 创建input_handler.c**

```c
#include "input_handler.h"
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>

#define KEY1_GPIO 36
#define KEY2_GPIO 39
#define KEY3_GPIO 34
#define LED_GPIO 22

static reverb_preset_t current_preset = REVERB_ROOM;
static const char *TAG = "input_handler";

esp_err_t input_init(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << KEY1_GPIO) | (1ULL << KEY2_GPIO) | (1ULL << KEY3_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);

    io_conf.pin_bit_mask = (1ULL << LED_GPIO);
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);

    gpio_set_level(LED_GPIO, 0);
    ESP_LOGI(TAG, "Input handler initialized, preset: ROOM");
    return ESP_OK;
}

reverb_preset_t input_get_current_preset(void) {
    return current_preset;
}

static void led_flash(void) {
    gpio_set_level(LED_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(LED_GPIO, 0);
}

bool input_check_switch(void) {
    if (gpio_get_level(KEY1_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
        if (gpio_get_level(KEY1_GPIO) == 0) {
            current_preset = REVERB_ROOM;
            led_flash();
            ESP_LOGI(TAG, "Switched to ROOM");
            return true;
        }
    }
    if (gpio_get_level(KEY2_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
        if (gpio_get_level(KEY2_GPIO) == 0) {
            current_preset = REVERB_PLATE;
            led_flash();
            ESP_LOGI(TAG, "Switched to PLATE");
            return true;
        }
    }
    if (gpio_get_level(KEY3_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
        if (gpio_get_level(KEY3_GPIO) == 0) {
            current_preset = REVERB_HALL;
            led_flash();
            ESP_LOGI(TAG, "Switched to HALL");
            return true;
        }
    }
    return false;
}
```

- [ ] **Step 4: 提交**

```bash
git add components/input_handler/
git commit -m "feat: add input_handler component"
```

---

### Task 6: 主程序

**Files:**
- Create: `main/main.c`

- [ ] **Step 1: 创建main.c**

```c
#include <stdio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_log.h>

#include "audio_driver.h"
#include "fdn_reverb.h"
#include "presets.h"
#include "input_handler.h"

static const char *TAG = "main";

static int16_t buf_a[AUDIO_BUF_SAMPLES];
static int16_t buf_b[AUDIO_BUF_SAMPLES];
static SemaphoreHandle_t buf_mutex;
static volatile bool swap_ready = false;
static reverb_preset_t active_preset;

static void audio_task(void *arg) {
    audio_driver_start();
    while (1) {
        audio_driver_read(buf_a, AUDIO_BUF_SAMPLES);
        audio_driver_write(buf_b, AUDIO_BUF_SAMPLES);

        xSemaphoreTake(buf_mutex, portMAX_DELAY);
        swap_ready = true;
        xSemaphoreGive(buf_mutex);
    }
}

static void process_task(void *arg) {
    while (1) {
        xSemaphoreTake(buf_mutex, portMAX_DELAY);
        if (swap_ready) {
            fdn_process(buf_a, buf_b, AUDIO_BUF_SAMPLES);
            swap_ready = false;
        }
        xSemaphoreGive(buf_mutex);
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void input_task(void *arg) {
    while (1) {
        if (input_check_switch()) {
            reverb_preset_t new_preset = input_get_current_preset();
            if (new_preset != active_preset) {
                fdn_set_preset(new_preset);
                active_preset = new_preset;
                ESP_LOGI(TAG, "Applied preset: %d", new_preset);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "FDN Reverb starting...");

    buf_mutex = xSemaphoreCreateMutex();

    active_preset = REVERB_ROOM;
    esp_err_t ret = audio_driver_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Audio init failed");
        return;
    }

    ret = fdn_init(active_preset);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "FDN init failed");
        return;
    }

    ret = input_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Input init failed");
        return;
    }

    xTaskCreatePinnedToCore(audio_task, "audio", 4096, NULL, 10, NULL, 0);
    xTaskCreatePinnedToCore(process_task, "process", 8192, NULL, 8, NULL, 1);
    xTaskCreatePinnedToCore(input_task, "input", 2048, NULL, 5, NULL, 0);

    ESP_LOGI(TAG, "Tasks started");
}
```

- [ ] **Step 2: 提交**

```bash
git add main/main.c
git commit -m "feat: complete main program"
```

---

### Task 7: 构建验证

- [ ] **Step 1: 初始化git**

```bash
git init
git add -A
git commit -m "feat: initial commit - FDN reverb effect"
```

- [ ] **Step 2: 构建项目**

```bash
idf.py build
```

Expected: 构建成功，无编译错误

- [ ] **Step 3: 生成烧录文件**

```bash
idf.py flash
```

(需要硬件连接才能实际烧录)

---

## 自检

- 所有规格需求已覆盖
- 无TBD/TODO
- 类型一致：`reverb_preset_t`, `int16_t`, `AUDIO_BUF_SAMPLES`
- 引脚参考LyraT 4.3原理图