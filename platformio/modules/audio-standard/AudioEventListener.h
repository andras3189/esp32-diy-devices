#pragma once

#include <stdint.h>

class AudioEventListener {
public:
  virtual ~AudioEventListener() = default;

  virtual void onPlayStateChanged(const char* playState) {}
  virtual void onDownloadStateChanged(const char* downloadState) {}
  virtual void onVolumeChanged(uint8_t volume, int sinkIndex) {}
};
