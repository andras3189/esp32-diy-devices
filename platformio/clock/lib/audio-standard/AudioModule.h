#pragma once

#include <stdint.h>

#include "AudioEventListener.h"

class AudioModule {
public:
  virtual ~AudioModule() = default;
  virtual void playFile(const char* path) {}
  virtual void playHost(const char* url) {}
  virtual void pause() {}
  virtual void stop() {}
  virtual void setVolume(uint8_t volume) {}
  virtual void increaseVolume() {}
  virtual void decreaseVolume() {}
  virtual uint8_t getVolume() const { return 0; }
  virtual bool isPlaying() const { return false; }
  virtual void setEventListener(AudioEventListener* listener) {
    _eventListener = listener;
  }
  virtual int getBufferUsed() const { return 0; }

protected:
  AudioEventListener* _eventListener = nullptr;
};
