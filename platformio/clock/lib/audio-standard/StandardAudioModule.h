#pragma once

#include <HTTPClient.h>
#include <WiFi.h>
#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <Preferences.h>
#include <freertos/ringbuf.h>

#include "AudioModule.h"
#include "StandardAudioConfig.h"

class StandardAudioModule : public AudioModule {
public:
  StandardAudioModule(const StandardAudioConfig& config);
  void setup();
  void loop();
  void playFile(const char* path) override;
  void playHost(const char* url) override;
  void pause() override;
  void stop() override;
  void setVolume(uint8_t volume) override;
  void increaseVolume() override;
  void decreaseVolume() override;
  uint8_t getVolume() const override {
    return _targetVolume;
  }
  bool isPlaying() const override {
    return _playState != PlayState::STOPPED;
  }

private:
  enum class PlaySource {
    EMPTY,
    FILE,
    HOST
  };
  enum class PlayState {
    PLAYING,
    REQUEST_STOP,
    STOPPING,
    STOPPED
  };
  StandardAudioConfig _config;
  Preferences _preferences;
  unsigned long _lastPrintLoop = 0;

  i2s_chan_handle_t _txChan;
  TaskHandle_t _audioTaskHandle = NULL;
  volatile PlayState _playState = PlayState::STOPPED;
  volatile uint8_t _volume = 3;
  uint8_t _startVolume = 3;
  uint8_t _targetVolume = 3;
  uint8_t _lastTargetVolume = 3;
  unsigned long _volumeChangeStartMs = 0;
  uint8_t* _inBuf;
  uint8_t* _buf;
  uint8_t* _zeroBuf;
  uint8_t* _targetBuf;
  const size_t IN_BUF_SIZE = 4096;
  const size_t BUF_SIZE = 2048;
#ifdef BOARD_HAS_PSRAM
  const size_t RING_BUF_SIZE = 2 * 1024 * 1024;
#else
  const size_t RING_BUF_SIZE = 8 * 1024;
#endif
  RingbufHandle_t _buf_handle;
  const uint8_t MAX_VOLUME = 100;
  void audioTask(void* arg);

  static constexpr size_t PATH_MAX_LEN = 256;
  char _pathBuf[PATH_MAX_LEN] = {0};
  volatile PlaySource _playSource = PlaySource::EMPTY;
  const size_t MAX_FADE = 16384; // also change the byte shift (>>) in processSamples when changing

  void setPlaying(PlayState playState);
  void playFromFile();
  void playFromHost();
  bool openHttp(HTTPClient& http, WiFiClient*& stream, int& len);
  bool skipWavHeader(WiFiClient* stream, int& len);
  size_t readStreamChunk(WiFiClient* stream);
  size_t readRingBuffer(int& zeroRead, int maxBytesToRead);
  void processSamples(size_t br, int bytesLeftToPlay, int bytesPlayed);
  bool writeI2S(uint8_t* data, size_t size);
  void drainRingBuffer();
};
