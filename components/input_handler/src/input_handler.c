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