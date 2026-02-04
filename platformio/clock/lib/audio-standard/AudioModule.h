#pragma once

class AudioModule {
public:
  virtual ~AudioModule() = default;
  virtual void playFile(const char* path) {}
  virtual void playHost(const char* url) {}
  virtual void pause() {}
  virtual void stop() {}
  virtual void increaseVolume() {}
  virtual void decreaseVolume() {}
};
