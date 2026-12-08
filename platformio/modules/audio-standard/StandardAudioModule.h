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
#include "sampleProcessor/AudioSampleProcessor.h"
#include "time/SyncClock.h"
#include "time/TimeProvider.h"

class StandardAudioModule : public AudioModule {
public:
  StandardAudioModule(
      const StandardAudioConfig& config,
      AudioOutput& output,
      AudioSampleProcessor& sampleProcessor,
      PreferencesStorage& preferences,
      TimeProvider& timeProvider,
      Logger& logger);
  // On the device the module lives until restart; the buffers are freed for the unit tests
  ~StandardAudioModule() override;
  // Owns the buffers allocated in the constructor
  StandardAudioModule(const StandardAudioModule&) = delete;
  StandardAudioModule& operator=(const StandardAudioModule&) = delete;
  virtual void setup();
  void loop();
  void addDecoder(AudioDecoder& decoder);
  // Optional: time reference for playStartTime. Without it the system time is used.
  void setSyncClock(const SyncClock* syncClock) {
    _syncClock = syncClock;
  }
  void playFile(const char* path, int sinkIndex, uint64_t playStartTime = 0) override;
  void playHost(const char* url, int sinkIndex, uint64_t playStartTime = 0) override;
  void pause() override;
  void resume() override;
  void stop() override;
  void setVolume(int volume, int sinkIndex) override;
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
    return _config.ringBufSize - getRingBuffer().getFreeSize();
  }
  uint32_t getBufferReadErrorCount() const override {
    return _bufReadErrorCount;
  }
  uint32_t getBufferWriteErrorCount() const override {
    return _bufWriteErrorCount;
  }
  size_t getPrebufferSize() const override {
    return _prebufferSize;
  }
  uint32_t getHostPrebufferMs() const override {
    return _hostPrebufferMs;
  }
  uint32_t getFilePrebufferMs() const override {
    return _filePrebufferMs;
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
  // Called from every task loop iteration: long-running jobs must not trip the task watchdog
  virtual void feedWatchdog() {}
  // Protects the play / download state transitions (check + write). Nothing else may run inside.
  virtual void lockState() const {}
  virtual void unlockState() const {}

  void runDownloadTaskIteration();
  void runAudioTaskIteration();

  virtual void onDownloadLoop(size_t iteration) {
    (void)iteration;
  }
  virtual void onPrebufferWaitLoop(size_t iteration) {
    (void)iteration;
  }
  virtual void onPlayStartTimeWaitLoop(size_t iteration) {
    (void)iteration;
  }
  virtual void onPlayAudioLoop(size_t iteration) {
    (void)iteration;
  }

  BufferState getBufferWriteState() const {
    return _bufferWriteState;
  }
  void setBufferWriteState(BufferState state) {
    _bufferWriteState = state;
  }
  BufferState getBufferReadState() const {
    return _bufferReadState;
  }
  void setBufferReadState(BufferState state) {
    _bufferReadState = state;
  }
  void setResumeFromPause(bool resumeFromPause) {
    _resumeFromPause = resumeFromPause;
  }
  void setPlayState(AudioTaskState playState);
  void setDownloadState(DownloadTaskState downloadState);
  uint8_t getActualVolume(int sinkIndex) const {
    if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
      sinkIndex = SINK_COUNT - 1;
    }
    return _volume[sinkIndex];
  }
  const char* getCurrentPath() const {
    return _pathBuf;
  }
  const char* getNextPath() const {
    return _nextPathBuf;
  }
  int getPlayingOnSink() const {
    return _playingOnSink;
  }
  int getNextPlayingOnSink() const {
    return _nextPlayingOnSink;
  }
  AudioDecoder* getCurrentDecoder() const {
    return _decoder;
  }

  Logger& _logger;

private:
  static constexpr int SINK_COUNT = 10;

  StandardAudioConfig _config;

  AudioOutput& _output;
  AudioSampleProcessor& _sampleProcessor;
  PreferencesStorage& _preferences;
  TimeProvider& _timeProvider;
  const SyncClock* _syncClock = nullptr;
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
  volatile uint32_t _bufReadErrorCount = 0;
  volatile uint32_t _bufWriteErrorCount = 0;
  static constexpr size_t PCM_OUT_BUF_SIZE = 4608; // min. 4608 B for mp3 (1152 samples * 2 ch * 2 B)
  uint32_t _hostPrebufferMs;
  uint32_t _filePrebufferMs;
  size_t _prebufferSize;
  const size_t MAX_STREAM_ZERO_READ_MS = 10000;
  const size_t MAX_PLAY_ZERO_READ = 2048;
  const uint8_t MAX_VOLUME = 100;
  static constexpr uint64_t MAX_PLAY_WAIT_TIME_MS = 15000ULL;
  static constexpr int64_t PLAY_WAIT_COARSE_THRESHOLD_US = 15000; // above: 10 ms sleeps
  static constexpr int64_t PLAY_WAIT_SPIN_THRESHOLD_US = 2000;    // below: busy wait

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
  bool _nextResumeFromPause = false;
  volatile bool _resumeFromPause = false;
  unsigned long _lastDataAvailable = 0;

  static constexpr size_t MAX_DECODERS = 4;
  AudioDecoder* _decoders[MAX_DECODERS] = {nullptr};
  size_t _decoderCount = 0;

  uint32_t _sampleRate = 48000;
  uint8_t _channels = 2;
  size_t _maxFade = 16384;

  AudioDecoder* findDecoder(const char* path) const;

  void setBufferReadError() {
    _bufferReadState = BufferState::ERROR;
    _bufReadErrorCount = _bufReadErrorCount + 1;
  }
  void setBufferWriteError() {
    _bufferWriteState = BufferState::ERROR;
    _bufWriteErrorCount = _bufWriteErrorCount + 1;
  }

  void downloadFromStream(DataStream& dataStream);
  size_t readStreamChunk(DataStream& dataStream, size_t maxBytesToDownload);
  void drainRingBuffer();

  void play(const char* path, const DownloadSource downloadSource, int sinkIndex, uint64_t playStartTime = 0, bool resume = false);
  void playNext();
  size_t calculatePrebufferSize() const;
  size_t calculateMaxFade(uint32_t sampleRate, uint8_t channels) const;
  void waitForPlayStartTime(uint64_t playStartMs);
  void playAudio(AudioDecoder& decoder);
  size_t readRingBuffer(int maxBytesToRead, uint8_t* target);

#if DEBUG_AUDIO == 1
  size_t _totalBufferReadCounter = 0;
  size_t _totalStreamReadCounter = 0;
#endif
};
