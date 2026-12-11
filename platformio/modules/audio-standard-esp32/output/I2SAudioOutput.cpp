#include "output/I2SAudioOutput.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static i2s_slot_mode_t toSlotMode(uint16_t channels) {
  return (channels == 2) ? I2S_SLOT_MODE_STEREO : I2S_SLOT_MODE_MONO;
}

void I2SAudioOutput::initConfig(uint32_t rate, uint16_t channels) {
  pinMode(_config.sdPin, OUTPUT);
  digitalWrite(_config.sdPin, LOW);

  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan_cfg.dma_desc_num = 10;
  chan_cfg.dma_frame_num = 300;
  i2s_new_channel(&chan_cfg, &_txChan, NULL);

  i2s_std_config_t std_cfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, toSlotMode(channels)),
      .gpio_cfg = {
          .mclk = I2S_GPIO_UNUSED,
          .bclk = (gpio_num_t)_config.bclkPin,
          .ws = (gpio_num_t)_config.lrcPin,
          .dout = (gpio_num_t)_config.doutPin,
          .din = I2S_GPIO_UNUSED}};

  i2s_channel_init_std_mode(_txChan, &std_cfg);
  // i2s_channel_enable(_txChan);
}

void I2SAudioOutput::updateConfig(uint32_t rate, uint16_t channels) {
  i2s_std_config_t std_cfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, toSlotMode(channels)),
      .gpio_cfg = {
          .mclk = I2S_GPIO_UNUSED,
          .bclk = (gpio_num_t)_config.bclkPin,
          .ws = (gpio_num_t)_config.lrcPin,
          .dout = (gpio_num_t)_config.doutPin,
          .din = I2S_GPIO_UNUSED}};

  i2s_channel_disable(_txChan);
  i2s_channel_reconfig_std_clock(_txChan, &std_cfg.clk_cfg);
  i2s_channel_reconfig_std_slot(_txChan, &std_cfg.slot_cfg);
  i2s_channel_enable(_txChan);
}

bool I2SAudioOutput::write(const uint8_t* data, size_t size) {
  size_t bw;
  esp_err_t err = i2s_channel_write(_txChan, data, size, &bw, portMAX_DELAY);
  if (err != ESP_OK) {
    _logger.error("I2S error: %d", err);
    return false;
  }
  if (bw != size) {
    _logger.error("I2S short write: %zu / %zu", bw, size);
    return false;
  }
  return true;
}

void I2SAudioOutput::enable() {
  i2s_channel_enable(_txChan);
  vTaskDelay(pdMS_TO_TICKS(10));
  digitalWrite(_config.sdPin, HIGH);
}

void I2SAudioOutput::disable() {
  digitalWrite(_config.sdPin, LOW);
  vTaskDelay(pdMS_TO_TICKS(50));
  i2s_channel_disable(_txChan);
}
