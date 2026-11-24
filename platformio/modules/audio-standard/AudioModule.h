#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "AudioEventListener.h"
#include "types/AudioTaskState.h"
#include "types/DownloadTaskState.h"

class AudioModule {
public:
  virtual ~AudioModule() = default;
  virtual void playFile(const char* path, int sinkIndex, uint64_t playStartTime = 0) {}
  virtual void playHost(const char* url, int sinkIndex, uint64_t playStartTime = 0) {}
  virtual void pause() {}
  virtual void resume() {}
  virtual void stop() {}
  virtual void setVolume(int volume, int sinkIndex) {}
  virtual void increaseVolume(int sinkIndex) {}
  virtual void decreaseVolume(int sinkIndex) {}
  virtual uint8_t getVolume(int sinkIndex) const { return 0; }
  virtual const char* getPlayState() const { return AudioTaskStateUtil::getTaskStateName(AudioTaskState::STOPPED); }
  virtual const char* getDownloadState() const { return DownloadTaskStateUtil::getTaskStateName(DownloadTaskState::STOPPED); }
  virtual void setEventListener(AudioEventListener* listener) {
    _eventListener = listener;
  }
  virtual int getBufferUsed() const { return 0; }
  virtual uint32_t getBufferReadErrorCount() const { return 0; }
  virtual uint32_t getBufferWriteErrorCount() const { return 0; }
  virtual size_t getPrebufferSize() const { return 0; }
  virtual uint32_t getHostPrebufferMs() const { return 0; }
  virtual uint32_t getFilePrebufferMs() const { return 0; }
  virtual uint8_t getSinkCount() const = 0;
  virtual bool isPaused() const = 0;

protected:
  AudioEventListener* _eventListener = nullptr;
};
