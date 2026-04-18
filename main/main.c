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
static SemaphoreHandle_t process_sem;  // Coordinates buffer access between tasks
static volatile bool swap_ready = false;
static reverb_preset_t active_preset;

static void audio_task(void *arg) {
    audio_driver_start();
    while (1) {
        // Wait for process_task to finish processing before using buffers
        xSemaphoreTake(process_sem, portMAX_DELAY);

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

        // Signal that processing is done, audio_task can use buffers now
        xSemaphoreGive(process_sem);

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
    if (buf_mutex == NULL) {
        ESP_LOGE(TAG, "Failed to create buffer mutex");
        return;
    }

    process_sem = xSemaphoreCreateBinary();
    if (process_sem == NULL) {
        ESP_LOGE(TAG, "Failed to create process semaphore");
        return;
    }
    xSemaphoreGive(process_sem);  // Initially available so audio_task can start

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