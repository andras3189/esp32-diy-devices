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
  void playFile(const char* path, int sinkIndex) override;
  void playHost(const char* url, int sinkIndex) override;
  void playSpeech(const char* text, const char* lang = "en");
  void playSpeechOpenAi(const char* apiKey, const char* text);
  void pause() override;
  void stop() override;
  void setVolume(uint8_t volume, int sinkIndex) override;
  void increaseVolume(int sinkIndex) override;
  void decreaseVolume(int sinkIndex) override;
  uint8_t getVolume(int sinkIndex) const override {
    return _volume;
  }
  const char* getPlayState() const override {
    return AudioTaskStateUtil::getTaskStateName(_playState);
  }
  int getBufferUsed() const override {
    return 0;
  }

private:
  Audio _audio;
  ExtendedAudioConfig _config;
  Preferences _preferences;
  AudioTaskState _playState = AudioTaskState::STOPPED;
  uint8_t _volume = 1;

  static constexpr size_t PATH_MAX_LEN = 64;
  char _pathBuf[PATH_MAX_LEN] = {0};

  void setPlayState(AudioTaskState playState);
};
