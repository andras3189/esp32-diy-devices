#pragma once

#include <Audio.h>

#include "ExtendedAudioConfig.h"

class ExtendedAudioModule {
public:
  ExtendedAudioModule(const ExtendedAudioConfig& config);
  void setup();
  void loop();
  void playFile(const char* path);
  void playHost(const char* url);
  void playSpeech(const char* text, const char* lang = "en");
  void playSpeech2(const char* apiKey, const char* text, const char* lang = "en");
  void pause();
  void stop();
  void increaseVolume();
  void decreaseVolume();

private:
  Audio _audio;
  ExtendedAudioConfig _config;
  bool _playing = false;
  // TODO save volume to preferences
  uint8_t _volume = 1;

  static constexpr size_t PATH_MAX_LEN = 64;
  char _pathBuf[PATH_MAX_LEN] = {0};
};
