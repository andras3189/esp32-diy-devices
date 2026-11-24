#pragma once

#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "FileStorageModule.h"

class TestableFileStorageModule : public FileStorageModule {
public:
  using StreamFactory = std::function<std::unique_ptr<DataStream>(const char*)>;

  TestableFileStorageModule(FileSystem& fileSystem, TimeProvider& timeProvider, Logger& logger)
      : FileStorageModule(fileSystem, timeProvider, logger) {}

  void setStreamFactory(StreamFactory factory) {
    _streamFactory = std::move(factory);
  }

  using FileStorageModule::runTaskIteration;

  int getInitTasksCallCount() const {
    return _initTasksCalls;
  }

  int getNotifyTasksCallCount() const {
    return _notifyTasksCalls;
  }

  const std::vector<uint32_t>& getTaskDelays() const {
    return _taskDelays;
  }

protected:
  std::unique_ptr<DataStream> createDataStream(const char* url) override {
    if (_streamFactory) {
      return _streamFactory(url);
    }
    return nullptr;
  }

  void initTasks() override {
    _initTasksCalls++;
  }

  void notifyTasks() override {
    _notifyTasksCalls++;
  }

  void taskDelay(uint32_t ms) override {
    _taskDelays.push_back(ms);
  }

private:
  StreamFactory _streamFactory;
  int _initTasksCalls = 0;
  int _notifyTasksCalls = 0;
  std::vector<uint32_t> _taskDelays;
};
