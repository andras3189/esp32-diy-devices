#pragma once

#include <driver/i2s_std.h>

#include "output/AudioOutput.h"
#include "output/I2SAudioOutputConfig.h"

class I2SAudioOutput : public AudioOutput {
public:
  explicit I2SAudioOutput(const I2SAudioOutputConfig& config) : _config(config) {}

  void initConfig(uint32_t rate, uint16_t channels) override;
  void updateConfig(uint32_t rate, uint16_t channels) override;
  bool write(const uint8_t* data, size_t size) override;
  void enable() override;
  void disable() override;

private:
  I2SAudioOutputConfig _config;
  i2s_chan_handle_t _txChan = nullptr;
};
