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
      PreferencesStorage& preferences,
      TimeProvider& timeProvider,
      Logger& logger)
      : StandardAudioModule(config, output, preferences, timeProvider, logger) {}

  void setStreamFactory(StreamFactory factory) {
    _streamFactory = std::move(factory);
  }

  void setOnDownloadLoop(LoopHook hook) {
    _onDownloadLoop = std::move(hook);
  }

  void runDownloadIteration() {
    runDownloadTaskIteration();
  }

  using StandardAudioModule::getBufferReadState;
  using StandardAudioModule::getBufferWriteState;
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

private:
  FakeRingBuffer _ringBuffer;
  StreamFactory _streamFactory;
  LoopHook _onDownloadLoop;
};
