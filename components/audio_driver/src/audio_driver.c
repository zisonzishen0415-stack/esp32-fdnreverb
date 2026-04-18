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

    // 设置为从模式，44.1kHz (bit 5 = 0 for slave mode)
    es8388_write(0x01, 0x30);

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
    esp_err_t ret;

    // I2C初始化
    i2c_config_t i2c_cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000
    };
    ret = i2c_param_config(I2C_NUM_0, &i2c_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C param config failed");
        return ret;
    }
    ret = i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C driver install failed");
        return ret;
    }

    // ES8388初始化
    ret = es8388_init();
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
        .dma_buf_count = 8,
        .dma_buf_len = AUDIO_BUF_SAMPLES * 2,
        .use_apll = true,
        .tx_desc_auto_clear = true
    };

    i2s_pin_config_t pin_cfg = {
        .bck_io_num = I2S_BCK,
        .ws_io_num = I2S_WS,
        .data_out_num = I2S_DO,
        .data_in_num = I2S_DI,
        .mclk_io_num = 0  // GPIO 0 for MCLK on LyraT 4.3
    };

    ret = i2s_driver_install(I2S_NUM, &i2s_cfg, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S driver install failed");
        return ret;
    }
    ret = i2s_set_pin(I2S_NUM, &pin_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S set pin failed");
        return ret;
    }

    ESP_LOGI(TAG, "Audio driver initialized");
    return ESP_OK;
}

esp_err_t audio_driver_start(void) {
    i2s_zero_dma_buffer(I2S_NUM);
    return ESP_OK;
}

esp_err_t audio_driver_read(int16_t *data, size_t samples) {
    size_t bytes_read;
    esp_err_t ret = i2s_read(I2S_NUM, data, samples * sizeof(int16_t), &bytes_read, portMAX_DELAY);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S read failed");
    }
    return ret;
}

esp_err_t audio_driver_write(int16_t *data, size_t samples) {
    size_t bytes_written;
    esp_err_t ret = i2s_write(I2S_NUM, data, samples * sizeof(int16_t), &bytes_written, portMAX_DELAY);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S write failed");
    }
    return ret;
}