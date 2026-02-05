#include "ExtendedAudioModule.h"

#include <SPIFFS.h>

ExtendedAudioModule::ExtendedAudioModule(const ExtendedAudioConfig& config) : _config(config) {}

void ExtendedAudioModule::setup() {
  pinMode(_config.sdPin, OUTPUT);
  digitalWrite(_config.sdPin, LOW);
  SPIFFS.begin();

  _audio.setBalance(0);
  _audio.setPinout(_config.bclkPin, _config.lrcPin, _config.doutPin);
  _audio.setVolume(_volume);
  Serial.printf("audio buffer size: %i\n", _audio.inBufferSize());
}

void ExtendedAudioModule::loop() {
  unsigned long now = millis();

  _audio.loop();

  bool playing = _audio.isRunning();

  if (_playing && !playing) {
    digitalWrite(_config.sdPin, LOW);
  }

  _playing = playing;
}

void ExtendedAudioModule::playFile(const char* path) {
  if (!path) {
    return;
  }

  strncpy(_pathBuf, path, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  digitalWrite(_config.sdPin, HIGH);
  _audio.connecttoFS(SPIFFS, _pathBuf);

  _playing = true;
}

void ExtendedAudioModule::playHost(const char* url) {
  if (!url) {
    return;
  }

  strncpy(_pathBuf, url, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  digitalWrite(_config.sdPin, HIGH);
  _audio.connecttohost(_pathBuf);

  _playing = true;
}

void ExtendedAudioModule::playSpeech(const char* text, const char* lang) {
  if (!text) {
    return;
  }

  digitalWrite(_config.sdPin, HIGH);
  _audio.connecttospeech(text, lang);

  _playing = true;
}

void ExtendedAudioModule::playSpeechOpenAi(const char* apiKey, const char* text) {
  if (!text) {
    return;
  }

  digitalWrite(_config.sdPin, HIGH);
  const char* instructions = "";
  _audio.openai_speech(apiKey, "tts-1", text, instructions, "shimmer", "mp3", "1");

  _playing = true;
}

void ExtendedAudioModule::pause() {
  _audio.pauseResume();
}

void ExtendedAudioModule::stop() {
  _audio.stopSong();
}

void ExtendedAudioModule::setVolume(uint8_t volume) {
  if (volume > 21) {
    _volume = 21;
  } else if (volume < 0) {
    _volume = 0;
  } else {
    _volume = volume;
  }
}

void ExtendedAudioModule::increaseVolume() {
  if (_volume < 21) {
    _volume = _volume + 1;
    _audio.setVolume(_volume);
  }
  Serial.printf("Volume: %d\n", _volume);
}

void ExtendedAudioModule::decreaseVolume() {
  if (_volume > 0) {
    _volume = _volume - 1;
    _audio.setVolume(_volume);
  }
  Serial.printf("Volume: %d\n", _volume);
}
