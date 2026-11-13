#pragma once

#include <memory>

#include "AudioModule.h"
#include "StandardAudioConfig.h"
#include "dataStream/DataStream.h"
#include "types/AudioTaskState.h"
#include "types/DownloadTaskState.h"
#include "types/DownloadSource.h"
#include "types/BufferState.h"
#include "decoder/AudioDecoder.h"
#include "log/Logger.h"
#include "output/AudioOutput.h"
#include "preferences/PreferencesStorage.h"
#include "ringBuffer/RingBuffer.h"
#include "time/TimeProvider.h"

class StandardAudioModule : public AudioModule {
public:
  StandardAudioModule(
      const StandardAudioConfig& config,
      AudioOutput& output,
      PreferencesStorage& preferences,
      TimeProvider& timeProvider,
      Logger& logger);
  virtual void setup();
  void loop();
  void addDecoder(AudioDecoder& decoder);
  void playFile(const char* path, int sinkIndex, uint64_t playStartTime = 0) override;
  void playHost(const char* url, int sinkIndex, uint64_t playStartTime = 0) override;
  void pause() override;
  void resume() override;
  void stop() override;
  void setVolume(uint8_t volume, int sinkIndex) override;
  void increaseVolume(int sinkIndex) override;
  void decreaseVolume(int sinkIndex) override;
  uint8_t getVolume(int sinkIndex) const override;
  const char* getPlayState() const override {
    return AudioTaskStateUtil::getTaskStateName(_playState);
  }
  const char* getDownloadState() const override {
    return DownloadTaskStateUtil::getTaskStateName(_downloadState);
  }
  int getBufferUsed() const override {
    return RING_BUF_SIZE - getRingBuffer().getFreeSize();
  }
  uint32_t getBufferReadErrorCount() const override {
    return _bufReadErrorCount;
  }
  size_t getPrebufferSize() const override {
    return _prebufferSize;
  }
  size_t getHostPrebufferSize() const override {
    return _hostPrebufferSize;
  }
  size_t getFilePrebufferSize() const override {
    return _filePrebufferSize;
  }
  uint8_t getSinkCount() const override {
    return SINK_COUNT;
  }
  bool isPaused() const override {
    return _paused;
  }

protected:
  virtual std::unique_ptr<DataStream> createDataStream(DownloadSource source, const char* path) = 0;
  virtual RingBuffer& getRingBuffer() = 0;
  virtual const RingBuffer& getRingBuffer() const = 0;
  virtual void initTasks() = 0;
  virtual void notifyTasks() = 0;
  virtual void taskDelay(uint32_t ms) = 0;

  void runDownloadTaskIteration();
  void runAudioTaskIteration();

  Logger& _logger;

private:
  static constexpr int SINK_COUNT = 10;

  StandardAudioConfig _config;

  AudioOutput& _output;
  PreferencesStorage& _preferences;
  TimeProvider& _timeProvider;
  volatile AudioTaskState _playState = AudioTaskState::STOPPED;
  volatile DownloadTaskState _downloadState = DownloadTaskState::STOPPED;
  volatile BufferState _bufferWriteState = BufferState::STOPPED;
  volatile BufferState _bufferReadState = BufferState::STOPPED;
  bool _paused = false;
  volatile int _fileSize = 0;
  volatile int _bytesDownloaded = 0;
  volatile uint8_t _volume[SINK_COUNT];
  uint8_t _startVolume[SINK_COUNT];
  uint8_t _targetVolume[SINK_COUNT];
  uint8_t _lastTargetVolume[SINK_COUNT];
  unsigned long _volumeChangeStartMs[SINK_COUNT];
  uint8_t* _inBuf;
  uint8_t* _buf;
  uint8_t* _pcmOutBuf;
  uint8_t* _zeroBuf;
  uint8_t* _targetBuf;
  size_t _bufUsed = 0;
  uint32_t _bufReadErrorCount = 0;
#ifdef BOARD_HAS_PSRAM
  const size_t IN_BUF_SIZE = 8192; // min. 512 B (recommended >= 2048 B for stream reads)
  const size_t BUF_SIZE = 8192; // min. 4096 B (minimp3 needs >= 2x max frame size (~2880 B) for sync)
  const size_t RING_BUF_SIZE = 4 * 1024 * 1024; // min. 8192 B (must be >= BUF_SIZE and >= PREBUFFER sizes)
  static constexpr size_t DEFAULT_HOST_PREBUFFER_SIZE = 128 * 1024; // min. BUF_SIZE (8192 B), max. RING_BUF_SIZE
  static constexpr size_t DEFAULT_FILE_PREBUFFER_SIZE = 32 * 1024; // min. BUF_SIZE (8192 B), max. RING_BUF_SIZE
#else
  const size_t IN_BUF_SIZE = 4096; // min. 512 B (recommended >= 2048 B for stream reads)
  const size_t BUF_SIZE = 4096; // min. 4096 B (minimp3 needs >= 2x max frame size (~2880 B) for sync)
  const size_t RING_BUF_SIZE = 16 * 1024; // min. 8192 B (must be >= BUF_SIZE and >= PREBUFFER sizes)
  static constexpr size_t DEFAULT_HOST_PREBUFFER_SIZE = 8192; // min. BUF_SIZE (4096 B), max. RING_BUF_SIZE
  static constexpr size_t DEFAULT_FILE_PREBUFFER_SIZE = 4096; // min. BUF_SIZE (4096 B), max. RING_BUF_SIZE
#endif
  static constexpr size_t PCM_OUT_BUF_SIZE = 4608; // min. 4608 B for mp3 (1152 samples * 2 ch * 2 B)
  size_t _hostPrebufferSize = DEFAULT_HOST_PREBUFFER_SIZE;
  size_t _filePrebufferSize = DEFAULT_FILE_PREBUFFER_SIZE;
  size_t _prebufferSize = DEFAULT_HOST_PREBUFFER_SIZE;
  const size_t MAX_STREAM_ZERO_READ_MS = 10000;
  const size_t MAX_PLAY_ZERO_READ = 2048;
  const uint8_t MAX_VOLUME = 100;
  static constexpr uint64_t MAX_PLAY_WAIT_TIME_MS = 15000ULL;

  unsigned long lastPlayCheckLoopMillis = 0;
  static constexpr unsigned long PLAY_CHECK_LOOP_INTERVAL_MS = 100;
  static constexpr size_t PATH_MAX_LEN = 256;
  char _pathBuf[PATH_MAX_LEN] = {0};
  char _nextPathBuf[PATH_MAX_LEN] = {0};
  volatile uint64_t _playStartTime = 0;
  uint64_t _nextPlayStartTime = 0;
  volatile DownloadSource _downloadSource = DownloadSource::EMPTY;
  DownloadSource _nextDownloadSource = DownloadSource::EMPTY;
  volatile int _playingOnSink = -1;
  int _nextPlayingOnSink = -1;
  AudioDecoder* _decoder = nullptr;
  AudioDecoder* _nextDecoder = nullptr;
  volatile bool _nextResumeFromPause = false;
  bool _resumeFromPause = false;
  const size_t MAX_FADE = 16384; // also change the byte shift (>>) in processSamples when changing
  unsigned long _lastDataAvailable = 0;

  static constexpr size_t MAX_DECODERS = 4;
  AudioDecoder* _decoders[MAX_DECODERS] = {nullptr};
  size_t _decoderCount = 0;

  uint32_t _sampleRate = 48000;
  uint8_t _channels = 2;

  AudioDecoder* findDecoder(const char* path) const;
  void setPlayState(AudioTaskState playState);
  void setDownloadState(DownloadTaskState downloadState);

  void downloadFromStream(DataStream& dataStream);
  size_t readStreamChunk(DataStream& dataStream, size_t maxBytesToDownload);
  void drainRingBuffer();

  void play(const char* path, const DownloadSource downloadSource, int sinkIndex, uint64_t playStartTime = 0, bool resume = false);
  void playNext();
  void playAudio(AudioDecoder& decoder);
  size_t readRingBuffer(int maxBytesToRead, uint8_t* target);
  void processSamples(uint8_t* inBuf, size_t br, int bytesLeftToPlay, int bytesPlayed);

#if DEBUG_AUDIO == 1
  size_t _totalBufferReadCounter = 0;
  size_t _totalStreamReadCounter = 0;
#endif
};
