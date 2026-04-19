#include <esp_log.h>
#include <driver/i2s_std.h>
#include <driver/i2c.h>
#include <driver/gpio.h>
#include <freertos/task.h>

#include "fdn_reverb.h"
#include "es8388_registers.h"

#define I2S_NUM I2S_NUM_0
#define I2C_NUM I2C_NUM_0
#define ES8388_ADDR 0x20
#define BUF_LEN 256

static const char *TAG = "main";
static i2s_chan_handle_t tx_handle = NULL;
static i2s_chan_handle_t rx_handle = NULL;

static esp_err_t es_write_reg(uint8_t slave_add, uint8_t reg_add, uint8_t data) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, slave_add, true);
    i2c_master_write_byte(cmd, reg_add, true);
    i2c_master_write_byte(cmd, data, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_NUM, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t es8388_init(void) {
    esp_err_t res = ESP_OK;

    i2c_config_t i2c_config = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = GPIO_NUM_18,
        .sda_pullup_en = true,
        .scl_io_num = GPIO_NUM_23,
        .scl_pullup_en = true,
        .master.clk_speed = 100000
    };
    res |= i2c_param_config(I2C_NUM, &i2c_config);
    res |= i2c_driver_install(I2C_NUM, i2c_config.mode, 0, 0, 0);

    /* mute DAC during setup, power up all systems, slave mode */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL3, 0x04);
    res |= es_write_reg(ES8388_ADDR, ES8388_CONTROL2, 0x50);
    res |= es_write_reg(ES8388_ADDR, ES8388_CHIPPOWER, 0x00);
    res |= es_write_reg(ES8388_ADDR, ES8388_MASTERMODE, 0x00);

    /* power up DAC and enable only LOUT1 / ROUT1, ADC sample rate = DAC sample rate */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACPOWER, 0x30);
    res |= es_write_reg(ES8388_ADDR, ES8388_CONTROL1, 0x12);

    /* DAC I2S setup: 16 bit word length, I2S format; MCLK / Fs = 256*/
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL1, 0x18);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL2, 0x02);

    /* DAC to output route mixer configuration */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL16, 0x00);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL17, 0x90);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL20, 0x90);

    /* DAC and ADC use same LRCK, enable MCLK input; output resistance setup */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL21, 0x80);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL23, 0x00);

    /* DAC volume control: 0dB (maximum, unattenuated)  */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL5, 0x00);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL4, 0x00);

    /* power down ADC while configuring; volume: +9dB for both channels */
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCPOWER, 0xff);
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL1, 0x33);

    /* select LINPUT2 / RINPUT2 as ADC input; stereo; 16 bit word length, format right-justified, MCLK / Fs = 256 */
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL2, 0x50);
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL3, 0x00);
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL4, 0x0e);
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL5, 0x02);

    /* set ADC volume */
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL8, 0x20);
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCCONTROL9, 0x20);

    /* set LOUT1 / ROUT1 volume: 0dB (unattenuated) */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL24, 0x1e);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL25, 0x1e);

    /* power up and enable DAC; power up ADC (no MIC bias) */
    res |= es_write_reg(ES8388_ADDR, ES8388_DACPOWER, 0x3c);
    res |= es_write_reg(ES8388_ADDR, ES8388_DACCONTROL3, 0x00);
    res |= es_write_reg(ES8388_ADDR, ES8388_ADCPOWER, 0x09);

    if (res == ESP_OK) ESP_LOGI(TAG, "ES8388 OK");
    return res;
}

void app_main(void) {
    ESP_LOGI(TAG, "Starting...");

    if (es8388_init() != ESP_OK) {
        ESP_LOGE(TAG, "ES8388 fail");
        return;
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;

    if (i2s_new_channel(&chan_cfg, &tx_handle, &rx_handle) != ESP_OK) {
        ESP_LOGE(TAG, "I2S channel fail");
        return;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = GPIO_NUM_0,
            .bclk = GPIO_NUM_5,
            .ws = GPIO_NUM_25,
            .dout = GPIO_NUM_26,
            .din = GPIO_NUM_35,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    i2s_channel_init_std_mode(tx_handle, &std_cfg);
    i2s_channel_init_std_mode(rx_handle, &std_cfg);
    i2s_channel_enable(tx_handle);
    i2s_channel_enable(rx_handle);

    if (fdn_init() != ESP_OK) {
        ESP_LOGE(TAG, "FDN fail");
        return;
    }

    ESP_LOGI(TAG, "Running...");

    size_t br = 0, bw = 0;
    int16_t buf_in[BUF_LEN * 2];
    int16_t buf_out[BUF_LEN * 2];

    while (true) {
        i2s_channel_read(rx_handle, buf_in, BUF_LEN * 4, &br, pdMS_TO_TICKS(100));
        fdn_process_stereo(buf_in, buf_out, br / sizeof(int16_t));
        i2s_channel_write(tx_handle, buf_out, br, &bw, pdMS_TO_TICKS(100));
        taskYIELD();
    }
}