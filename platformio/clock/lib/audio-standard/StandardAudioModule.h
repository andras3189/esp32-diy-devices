#pragma once

#include <HTTPClient.h>
#include <WiFi.h>
#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <Preferences.h>
#include <freertos/ringbuf.h>
#include <FS.h>

#include "AudioModule.h"
#include "StandardAudioConfig.h"
#include "wav/WavHeader.h"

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
  int getBufferUsed() const override {
    return RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
  }

private:
  enum class DownloadSource {
    EMPTY,
    FILE,
    HOST
  };
  enum class PlayState {
    REQUEST_PLAYING,
    PREPARE,
    PLAYING,
    REQUEST_STOP,
    STOPPING,
    STOPPED
  };
  enum class DownloadState {
    REQUEST_DOWNLOAD,
    PREPARE,
    DOWNLOADING,
    REQUEST_STOP,
    STOPPING,
    STOPPED
  };
  StandardAudioConfig _config;
  Preferences _preferences;

  i2s_chan_handle_t _txChan;
  TaskHandle_t _downloadTaskHandle = NULL;
  TaskHandle_t _audioTaskHandle = NULL;
  volatile PlayState _playState = PlayState::STOPPED;
  volatile DownloadState _downloadState = DownloadState::STOPPED;
  volatile int _fileSize = 0;
  volatile uint8_t _volume = 3;
  uint8_t _startVolume = 3;
  uint8_t _targetVolume = 3;
  uint8_t _lastTargetVolume = 3;
  unsigned long _volumeChangeStartMs = 0;
  uint8_t* _inBuf;
  uint8_t* _buf;
  uint8_t* _zeroBuf;
  uint8_t* _targetBuf;
  size_t _bufUsed = 0;
  const size_t IN_BUF_SIZE = 8192;
  const size_t BUF_SIZE = 2048;
#ifdef BOARD_HAS_PSRAM
  const size_t RING_BUF_SIZE = 4 * 1024 * 1024;
  const size_t PREBUFFER_SIZE = 16 * 1024;
#else
  const size_t RING_BUF_SIZE = 16 * 1024;
  const size_t PREBUFFER_SIZE = 2048;
#endif
  RingbufHandle_t _buf_handle;
  const uint8_t MAX_VOLUME = 100;

  static constexpr size_t PATH_MAX_LEN = 256;
  char _pathBuf[PATH_MAX_LEN] = {0};
  volatile DownloadSource _downloadSource = DownloadSource::EMPTY;
  const size_t MAX_FADE = 16384; // also change the byte shift (>>) in processSamples when changing

  void setPlaying(PlayState playState);
  void setDownloadState(DownloadState downloadState);

  void downloadTask(void* arg);
  void audioTask(void* arg);

  void downloadFromFile();
  void downloadFromHost();
  int openHttp(HTTPClient& http, WiFiClient*& stream);
  size_t readStreamChunk(WiFiClient* stream, int maxBytesToDownload);
  size_t readFileChunk(File& file, int maxBytesToDownload);
  void drainRingBuffer();

  void play(const char* path, const DownloadSource downloadSource);
  void playAudio();
  size_t readRingBuffer(int maxBytesToRead, uint8_t* target);
  void processSamples(size_t br, int bytesLeftToPlay, int bytesPlayed, WavHeader& wavHeader);
  bool writeI2S(uint8_t* data, size_t size);
  void updateI2SConfig(uint32_t rate, uint16_t channels);

  const char* getDownloadStateName(DownloadState state);
  const char* getPlayStateName(PlayState state);

#if DEBUG_AUDIO == 1
  size_t _totalBufferReadCounter = 0;
  size_t _totalHttpReadCounter = 0;
#endif
};
