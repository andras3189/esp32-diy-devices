#pragma once

#include <stdint.h>

class AudioEventListener {
public:
  virtual ~AudioEventListener() = default;

  virtual void onPlayStateChanged(const char* playState) {}
  virtual void onVolumeChanged(uint8_t volume) {}
};
