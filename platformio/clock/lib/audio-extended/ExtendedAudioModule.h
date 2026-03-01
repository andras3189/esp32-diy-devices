#pragma once

#include <Audio.h>
#include <Preferences.h>

#include "AudioModule.h"
#include "ExtendedAudioConfig.h"

class ExtendedAudioModule : public AudioModule {
public:
  ExtendedAudioModule(const ExtendedAudioConfig& config);
  void setup();
  void loop();
  void playFile(const char* path) override;
  void playHost(const char* url) override;
  void playSpeech(const char* text, const char* lang = "en");
  void playSpeechOpenAi(const char* apiKey, const char* text);
  void pause() override;
  void stop() override;
  void setVolume(uint8_t volume) override;
  void increaseVolume() override;
  void decreaseVolume() override;
  uint8_t getVolume() const override {
    return _volume;
  }
  const char* getPlayState() const override {
    return AudioTaskStateUtil::getTaskStateName(_playing ? AudioTaskState::RUNNING : AudioTaskState::STOPPED);
  }
  int getBufferUsed() const override {
    return 0;
  }

private:
  Audio _audio;
  ExtendedAudioConfig _config;
  Preferences _preferences;
  bool _playing = false;
  uint8_t _volume = 1;

  static constexpr size_t PATH_MAX_LEN = 64;
  char _pathBuf[PATH_MAX_LEN] = {0};

  void setPlaying(bool playing);
};
