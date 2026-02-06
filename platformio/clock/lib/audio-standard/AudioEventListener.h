#pragma once

#include <stdint.h>

class AudioEventListener {
public:
  virtual ~AudioEventListener() = default;

  virtual void onPlayingChanged(bool playing) {}
  virtual void onVolumeChanged(uint8_t volume) {}
};
