#pragma once

#include <functional>
#include <memory>
#include <utility>

#include "StandardAudioModule.h"
#include "mock/FakeRingBuffer.h"

class TestableStandardAudioModule : public StandardAudioModule {
public:
  using StreamFactory = std::function<std::unique_ptr<DataStream>(DownloadSource, const char*)>;
  using LoopHook = std::function<void(size_t)>;

  TestableStandardAudioModule(
      const StandardAudioConfig& config,
      AudioOutput& output,
      AudioSampleProcessor& sampleProcessor,
      PreferencesStorage& preferences,
      TimeProvider& timeProvider,
      Logger& logger)
      : StandardAudioModule(config, output, sampleProcessor, preferences, timeProvider, logger) {}

  void setStreamFactory(StreamFactory factory) {
    _streamFactory = std::move(factory);
  }

  void setOnDownloadLoop(LoopHook hook) {
    _onDownloadLoop = std::move(hook);
  }

  void setOnPrebufferWaitLoop(LoopHook hook) {
    _onPrebufferWaitLoop = std::move(hook);
  }

  void setOnPlayStartTimeWaitLoop(LoopHook hook) {
    _onPlayStartTimeWaitLoop = std::move(hook);
  }

  void setOnPlayAudioLoop(LoopHook hook) {
    _onPlayAudioLoop = std::move(hook);
  }

  void runDownloadIteration() {
    runDownloadTaskIteration();
  }

  using StandardAudioModule::getActualVolume;
  using StandardAudioModule::getBufferReadState;
  using StandardAudioModule::getBufferWriteState;
  using StandardAudioModule::getCurrentDecoder;
  using StandardAudioModule::getCurrentPath;
  using StandardAudioModule::getNextPath;
  using StandardAudioModule::getNextPlayingOnSink;
  using StandardAudioModule::getPlayingOnSink;
  using StandardAudioModule::setBufferReadState;
  using StandardAudioModule::setBufferWriteState;
  using StandardAudioModule::setDownloadState;
  using StandardAudioModule::setPlayState;
  using StandardAudioModule::setResumeFromPause;

  void runAudioIteration() {
    runAudioTaskIteration();
  }

  FakeRingBuffer& ringBuffer() {
    return _ringBuffer;
  }

protected:
  std::unique_ptr<DataStream> createDataStream(DownloadSource source, const char* path) override {
    if (_streamFactory) {
      return _streamFactory(source, path);
    }
    return nullptr;
  }

  RingBuffer& getRingBuffer() override {
    return _ringBuffer;
  }

  const RingBuffer& getRingBuffer() const override {
    return _ringBuffer;
  }

  void initTasks() override {}

  void notifyTasks() override {}

  void taskDelay(uint32_t ms) override {
    (void)ms;
  }

  void onDownloadLoop(size_t iteration) override {
    if (_onDownloadLoop) {
      _onDownloadLoop(iteration);
    }
  }

  void onPrebufferWaitLoop(size_t iteration) override {
    if (_onPrebufferWaitLoop) {
      _onPrebufferWaitLoop(iteration);
    }
  }

  void onPlayStartTimeWaitLoop(size_t iteration) override {
    if (_onPlayStartTimeWaitLoop) {
      _onPlayStartTimeWaitLoop(iteration);
    }
  }

  void onPlayAudioLoop(size_t iteration) override {
    if (_onPlayAudioLoop) {
      _onPlayAudioLoop(iteration);
    }
  }

private:
  FakeRingBuffer _ringBuffer;
  StreamFactory _streamFactory;
  LoopHook _onDownloadLoop;
  LoopHook _onPrebufferWaitLoop;
  LoopHook _onPlayStartTimeWaitLoop;
  LoopHook _onPlayAudioLoop;
};
