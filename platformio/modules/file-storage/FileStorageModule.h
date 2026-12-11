#pragma once

#include <stddef.h>
#include <stdint.h>
#include <memory>

#include "FileStorageEventListener.h"
#include "dataStream/DataStream.h"
#include "fileSystem/FileSystem.h"
#include "log/Logger.h"
#include "time/TimeProvider.h"
#include "types/FileStorageTaskState.h"

class FileStorageModule {
public:
  static constexpr size_t URL_MAX_LEN = 256;
  static constexpr size_t FILENAME_MAX_LEN = 64;
#ifdef BOARD_HAS_PSRAM
  static constexpr size_t DOWNLOAD_BUF_SIZE = 8192;
#else
  static constexpr size_t DOWNLOAD_BUF_SIZE = 2048;
#endif
  static constexpr size_t MAX_STREAM_ZERO_READ_MS = 10000;
  static constexpr size_t UPLOAD_PROGRESS_SEND_FREQUENCY_MS = 1000;

  explicit FileStorageModule(FileSystem& fileSystem, TimeProvider& timeProvider, Logger& logger);
  virtual ~FileStorageModule();

  void setup();

  bool requestUpload(const char* url, const char* targetFilename);
  bool requestDelete(const char* filename);
  bool requestList();

  FileStorageTaskState getState() const { return _state; }
  const char* getLastAction() const { return _lastAction; }
  const char* getLastResult() const { return _lastResult; }
  const int getUploadRemainingBytes() const { return _uploadRemainingBytes; }

  void setEventListener(FileStorageEventListener* listener) {
    _eventListener = listener;
  }

protected:
  virtual std::unique_ptr<DataStream> createDataStream(const char* url) = 0;
  virtual void initTasks() = 0;
  virtual void notifyTasks() = 0;
  virtual void taskDelay(uint32_t ms) = 0;
  // Called from every task loop iteration: long-running jobs must not trip the task watchdog
  virtual void feedWatchdog() {}

  void runTaskIteration();

private:
  enum class PendingAction {
    NONE,
    UPLOAD,
    DELETE,
    LIST
  };

  volatile FileStorageTaskState _state = FileStorageTaskState::IDLE;
  FileSystem& _fileSystem;
  TimeProvider& _timeProvider;
  Logger& _logger;
  FileStorageEventListener* _eventListener = nullptr;

  PendingAction _pendingAction = PendingAction::NONE;
  char _pendingUrl[URL_MAX_LEN];
  char _pendingFilename[FILENAME_MAX_LEN];

  uint8_t* _downloadBuf;

  char _lastAction[16]; // "upload", "delete", "list"
  char _lastResult[16]; // "SUCCESS", "ERROR", ""
  volatile int _uploadRemainingBytes;

  unsigned long _lastUploadRemainingBytesSentMillis;

  void setState(FileStorageTaskState newState);
  void setResult(bool success);
  void setUploadRemainingBytes(int uploadRemainingBytes);

  void runUpload();
  void runDelete();
  void runList();
};
