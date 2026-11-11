#pragma once

#include <stddef.h>
#include <stdint.h>

class AudioOutput {
public:
  virtual ~AudioOutput() = default;
  virtual void initConfig(uint32_t rate, uint16_t channels) = 0;
  virtual void updateConfig(uint32_t rate, uint16_t channels) = 0;
  virtual bool write(const uint8_t* data, size_t size) = 0;
  virtual void enable() = 0;
  virtual void disable() = 0;
};
