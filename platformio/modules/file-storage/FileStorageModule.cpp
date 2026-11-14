#include "FileStorageModule.h"

FileStorageModule::FileStorageModule(FileSystem& fileSystem, TimeProvider& timeProvider, Logger& logger)
    : _fileSystem(fileSystem), _timeProvider(timeProvider), _logger(logger) {
  _pendingUrl[0] = '\0';
  _pendingFilename[0] = '\0';
  _lastAction[0] = '\0';
  _lastResult[0] = '\0';
  _uploadRemainingBytes = 0;
  _lastUploadRemainingBytesSentMillis = 0;

  _downloadBuf = (uint8_t*)calloc(1, DOWNLOAD_BUF_SIZE);
}

FileStorageModule::~FileStorageModule() {
  if (_taskHandle != nullptr) {
    vTaskDelete(_taskHandle);
    _taskHandle = nullptr;
  }
  free(_downloadBuf);
}

void FileStorageModule::setup() {
  if (!_fileSystem.begin(true)) {
    _logger.println("FileStorageModule: LittleFS mount failed");
  }

  xTaskCreatePinnedToCore(
      [](void* arg) { static_cast<FileStorageModule*>(arg)->runTask(); },
      "fsTask",
      8192,
      this,
      5,
      &_taskHandle,
      0);
}

bool FileStorageModule::requestUpload(const char* url, const char* targetFilename) {
  if (_state != FileStorageTaskState::IDLE) {
    _logger.println("FileStorageModule: requestUpload rejected, state is busy");
    return false;
  }
  if (!url || !targetFilename || strlen(url) == 0 || strlen(targetFilename) == 0) {
    _logger.println("FileStorageModule: requestUpload rejected, invalid url or filename");
    return false;
  }

  strncpy(_pendingUrl, url, URL_MAX_LEN - 1);
  _pendingUrl[URL_MAX_LEN - 1] = '\0';

  if (targetFilename[0] != '/') {
    snprintf(_pendingFilename, FILENAME_MAX_LEN, "/%s", targetFilename);
  } else {
    strncpy(_pendingFilename, targetFilename, FILENAME_MAX_LEN - 1);
    _pendingFilename[FILENAME_MAX_LEN - 1] = '\0';
  }

  strncpy(_lastAction, "upload", sizeof(_lastAction) - 1);
  _lastAction[sizeof(_lastAction) - 1] = '\0';
  _lastResult[0] = '\0';

  _pendingAction = PendingAction::UPLOAD;
  if (_taskHandle != nullptr) {
    xTaskNotifyGive(_taskHandle);
  }
  return true;
}

bool FileStorageModule::requestDelete(const char* filename) {
  if (_state != FileStorageTaskState::IDLE) {
    _logger.println("FileStorageModule: requestDelete rejected, state is busy");
    return false;
  }
  if (!filename || strlen(filename) == 0) {
    _logger.println("FileStorageModule: requestDelete rejected, invalid filename");
    return false;
  }

  if (filename[0] != '/') {
    snprintf(_pendingFilename, FILENAME_MAX_LEN, "/%s", filename);
  } else {
    strncpy(_pendingFilename, filename, FILENAME_MAX_LEN - 1);
    _pendingFilename[FILENAME_MAX_LEN - 1] = '\0';
  }
  _pendingUrl[0] = '\0';

  strncpy(_lastAction, "delete", sizeof(_lastAction) - 1);
  _lastAction[sizeof(_lastAction) - 1] = '\0';
  _lastResult[0] = '\0';

  _pendingAction = PendingAction::DELETE;
  if (_taskHandle != nullptr) {
    xTaskNotifyGive(_taskHandle);
  }
  return true;
}

bool FileStorageModule::requestList() {
  if (_state != FileStorageTaskState::IDLE) {
    _logger.println("FileStorageModule: requestList rejected, state is busy");
    return false;
  }

  _pendingUrl[0] = '\0';
  _pendingFilename[0] = '\0';

  strncpy(_lastAction, "list", sizeof(_lastAction) - 1);
  _lastAction[sizeof(_lastAction) - 1] = '\0';
  _lastResult[0] = '\0';

  _pendingAction = PendingAction::LIST;
  if (_taskHandle != nullptr) {
    xTaskNotifyGive(_taskHandle);
  }
  return true;
}

void FileStorageModule::setState(FileStorageTaskState newState) {
  if (_state != newState) {
    _state = newState;
    if (_eventListener != nullptr) {
      _eventListener->onFileStorageStateChanged();
    }
  }
}

void FileStorageModule::setResult(bool success) {
  strncpy(_lastResult, success ? "SUCCESS" : "ERROR", sizeof(_lastResult) - 1);
  _lastResult[sizeof(_lastResult) - 1] = '\0';
}

void FileStorageModule::setUploadRemainingBytes(int uploadRemainingBytes) {
  _uploadRemainingBytes = uploadRemainingBytes;
  unsigned long now = _timeProvider.millis();
  if (now - _lastUploadRemainingBytesSentMillis > UPLOAD_PROGRESS_SEND_FREQUENCY_MS) {
    if (_eventListener != nullptr) {
      _eventListener->onUploadRemainingChanged();
    }
    _lastUploadRemainingBytesSentMillis = now;
  }
}

void FileStorageModule::runTask() {
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    setState(FileStorageTaskState::RUNNING);

    vTaskDelay(pdMS_TO_TICKS(50));

    switch (_pendingAction) {
    case PendingAction::UPLOAD:
      runUpload();
      break;
    case PendingAction::DELETE:
      runDelete();
      break;
    case PendingAction::LIST:
      runList();
      break;
    default:
      setResult(false);
      break;
    }

    _pendingAction = PendingAction::NONE;
    setState(FileStorageTaskState::IDLE);
  }
}

void FileStorageModule::runUpload() {
  _logger.printf("FileStorageModule: Starting download from %s to %s\n", _pendingUrl, _pendingFilename);

  if (_fileSystem.exists(_pendingFilename)) {
    _logger.printf("FileStorageModule: Removing existing file %s\n", _pendingFilename);
    _fileSystem.remove(_pendingFilename);
  }

  vTaskDelay(pdMS_TO_TICKS(50));

  std::unique_ptr<DataStream> dataStream = createDataStream(_pendingUrl);
  if (dataStream == nullptr) {
    setResult(false);
    return;
  }

  int contentLength = dataStream->openStream(0);
  if (contentLength == 0) {
    setResult(false);
    return;
  }
  size_t freeSpace = _fileSystem.totalBytes() - _fileSystem.usedBytes();
  if (static_cast<size_t>(contentLength) > freeSpace) {
    _logger.printf("FileStorageModule: Not enough free space on LittleFS. Needed: %d, Free: %u\n", contentLength, (unsigned int)freeSpace);
    dataStream->closeStream();
    setResult(false);
    return;
  }

  if (!_fileSystem.openWrite(_pendingFilename)) {
    _logger.printf("FileStorageModule: Failed to open %s for writing\n", _pendingFilename);
    dataStream->closeStream();
    setResult(false);
    return;
  }

  setUploadRemainingBytes(contentLength);

  int totalRead = 0;
  bool downloadSuccess = true;
  unsigned long lastDataAvailable = _timeProvider.millis();
  unsigned long lastTaskDelay = _timeProvider.millis();

  while (dataStream->isConnected() && totalRead < contentLength && _timeProvider.millis() - lastDataAvailable < MAX_STREAM_ZERO_READ_MS) {
    size_t availableBytes = dataStream->getAvailable();
    if (availableBytes > 0) {
      size_t bytesToRead = (availableBytes > DOWNLOAD_BUF_SIZE) ? DOWNLOAD_BUF_SIZE : availableBytes;
      int bytesRead = dataStream->read(_downloadBuf, bytesToRead);
      if (bytesRead > 0) {
        lastDataAvailable = _timeProvider.millis();
        size_t written = _fileSystem.write(_downloadBuf, bytesRead);
        if (written != static_cast<size_t>(bytesRead)) {
          _logger.println("FileStorageModule: LittleFS write error");
          downloadSuccess = false;
          break;
        }
        totalRead += bytesRead;
        setUploadRemainingBytes(contentLength - totalRead);
      }
    }
    if (_timeProvider.millis() - lastTaskDelay > 200) {
      vTaskDelay(pdMS_TO_TICKS(5));
      lastTaskDelay = _timeProvider.millis();
    }
  }

  _fileSystem.closeWrite();
  dataStream->closeStream();

  if (totalRead != contentLength) {
    _logger.printf("FileStorageModule: Incomplete download. Read %d of %d bytes\n", totalRead, contentLength);
    _fileSystem.remove(_pendingFilename);
    downloadSuccess = false;
  }

  if (downloadSuccess) {
    _logger.printf("FileStorageModule: Successfully uploaded %s (%d bytes)\n", _pendingFilename, totalRead);
  }

  setResult(downloadSuccess);
}

void FileStorageModule::runDelete() {
  _logger.printf("FileStorageModule: Deleting file %s\n", _pendingFilename);
  if (_fileSystem.exists(_pendingFilename)) {
    bool ok = _fileSystem.remove(_pendingFilename);
    if (ok) {
      _logger.printf("FileStorageModule: File %s deleted\n", _pendingFilename);
    } else {
      _logger.printf("FileStorageModule: Failed to delete file %s\n", _pendingFilename);
    }
    setResult(ok);
  } else {
    _logger.printf("FileStorageModule: File %s does not exist, nothing to delete\n", _pendingFilename);
    setResult(true);
  }
}

void FileStorageModule::runList() {
  _logger.println("FileStorageModule: Listing files");
  setResult(true);
}
