#include "StandardAudioModule.h"

#include <LittleFS.h>

#include "dataStream/FileDataStream.h"
#include "dataStream/HttpDataStream.h"

static const uint16_t volumeLUT[101] = {
    0, 6, 26, 58, 104, 163, 235, 321, 419, 530,
    655, 792, 943, 1107, 1284, 1474, 1677, 1893, 2123, 2365,
    2621, 2890, 3171, 3466, 3774, 4095, 4430, 4777, 5137, 5511,
    5898, 6297, 6710, 7136, 7575, 8028, 8493, 8971, 9463, 9967,
    10485, 11016, 11560, 12117, 12687, 13270, 13867, 14476, 15099, 15734,
    16383, 17045, 17720, 18408, 19110, 19824, 20551, 21292, 22045, 22812,
    23592, 24385, 25191, 26010, 26843, 27688, 28547, 29418, 30303, 31201,
    32112, 33036, 33973, 34923, 35886, 36863, 37853, 38855, 39871, 40900,
    41942, 42997, 44065, 45147, 46241, 47349, 48469, 49603, 50750, 51910,
    53083, 54269, 55468, 56681, 57906, 59145, 60397, 61661, 62939, 64230,
    65535};

static inline int16_t scaleSample(int16_t s, uint8_t volume) {
  // divide with 65535
  return (int16_t)(((int32_t)s * volumeLUT[volume]) >> 16);
}

static inline uint64_t getCurrentMs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return static_cast<uint64_t>(tv.tv_sec) * 1000ULL + (tv.tv_usec / 1000);
}

StandardAudioModule::StandardAudioModule(const StandardAudioConfig& config) : _config(config) {
  _buf = (uint8_t*)calloc(1, BUF_SIZE);
  _inBuf = (uint8_t*)calloc(1, IN_BUF_SIZE);
  _zeroBuf = (uint8_t*)calloc(1, BUF_SIZE);

#ifdef BOARD_HAS_PSRAM
  _buf_handle = xRingbufferCreateWithCaps(RING_BUF_SIZE, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
#else
  _buf_handle = xRingbufferCreate(RING_BUF_SIZE, RINGBUF_TYPE_BYTEBUF);
#endif
  if (_buf_handle == NULL) {
    Serial.printf("Failed to create ring buffer\n");
  }

  for (int i = 0; i < SINK_COUNT; i++) {
    _volume[i] = 3;
    _startVolume[i] = 3;
    _targetVolume[i] = 3;
    _lastTargetVolume[i] = 3;
    _volumeChangeStartMs[i] = 0;
  }
}

void StandardAudioModule::setup() {
  initI2SConfig();

  xTaskCreatePinnedToCore(
      [](void* arg) { ((StandardAudioModule*)arg)->downloadTask(arg); },
      "downloadTask",
      8192,
      this,
      5,
      &_downloadTaskHandle,
      0);

  xTaskCreatePinnedToCore(
      [](void* arg) { ((StandardAudioModule*)arg)->audioTask(arg); },
      "audioTask",
      4096,
      this,
      6,
      &_audioTaskHandle,
      1);

  pinMode(_config.sdPin, OUTPUT);
  digitalWrite(_config.sdPin, LOW);

  _preferences.begin("standardaudio", false);

  for (uint8_t i = 0; i < SINK_COUNT; i++) {
    char key[10];
    snprintf(key, sizeof(key), "volume%d", i);

    _volume[i] = _preferences.getUInt(key, 5U);
    _targetVolume[i] = _volume[i];
    _lastTargetVolume[i] = _volume[i];
    _startVolume[i] = _volume[i];
    _volumeChangeStartMs[i] = 0;
  }

  _hostPrebufferSize = _preferences.getUInt("hostPrebuffer", DEFAULT_HOST_PREBUFFER_SIZE);
  if (_hostPrebufferSize > RING_BUF_SIZE) {
    _hostPrebufferSize = RING_BUF_SIZE;
  }

  _filePrebufferSize = _preferences.getUInt("filePrebuffer", DEFAULT_FILE_PREBUFFER_SIZE);
  if (_filePrebufferSize > RING_BUF_SIZE) {
    _filePrebufferSize = RING_BUF_SIZE;
  }

  LittleFS.begin();
}

void StandardAudioModule::loop() {
  unsigned long now = millis();

  for (uint8_t i = 0; i < SINK_COUNT; i++) {
    if (_targetVolume[i] != _lastTargetVolume[i]) {
      _volumeChangeStartMs[i] = now;
      _startVolume[i] = _volume[i];
      _lastTargetVolume[i] = _targetVolume[i];
    }

    if (_volume[i] != _targetVolume[i]) {
      unsigned long elapsed = now - _volumeChangeStartMs[i];

      if (elapsed >= _config.volumeChangeDurationMs) {
        _volume[i] = _targetVolume[i];
        // Serial.printf("volume = %u\n", _volume[i]);
      } else {
        int32_t totalChange = (int32_t)_targetVolume[i] - _startVolume[i];
        int32_t currentOffset = (totalChange * (int32_t)elapsed) / (int32_t)_config.volumeChangeDurationMs;

        _volume[i] = (uint8_t)(_startVolume[i] + currentOffset);
        // if (currentOffset != 0) {
        //   Serial.printf("volume = %u\n", _volume[i]);
        // }
      }
    }
  }

  if (_nextPathBuf[0] != '\0' && now - lastPlayCheckLoopMillis > PLAY_CHECK_LOOP_INTERVAL_MS) {
    if (_playState != AudioTaskState::STOPPED || _downloadState != DownloadTaskState::STOPPED) {
      stop();
    } else {
      playNext();
    }
    lastPlayCheckLoopMillis = now;
  }
}

// MAIN METHODS

void StandardAudioModule::playFile(const char* path, int sinkIndex, uint64_t playStartTime) {
  play(path, DownloadSource::FILE, sinkIndex, playStartTime);
}

void StandardAudioModule::playHost(const char* url, int sinkIndex, uint64_t playStartTime) {
  play(url, DownloadSource::HOST, sinkIndex, playStartTime);
}

void StandardAudioModule::play(const char* path, const DownloadSource downloadSource, int sinkIndex, uint64_t playStartTime) {
  if (path == nullptr) {
    return;
  }

  size_t len = strlen(path);
  if (len < 4 || strcasecmp(path + len - 4, ".wav") != 0) {
    Serial.println("Error: Only wav files are supported");
    return;
  }
  if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
    sinkIndex = SINK_COUNT - 1;
  }
  if ((_nextPlayingOnSink == -1 || _nextPlayingOnSink > sinkIndex) &&
      (_playingOnSink == -1 || _playingOnSink > sinkIndex)) {
    strncpy(_nextPathBuf, path, PATH_MAX_LEN - 1);
    _nextPathBuf[PATH_MAX_LEN - 1] = '\0';

    _nextDownloadSource = downloadSource;
    _nextPlayingOnSink = sinkIndex;
    _nextPlayStartTime = playStartTime;
  }
}

void StandardAudioModule::playNext() {
  strncpy(_pathBuf, _nextPathBuf, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  _downloadSource = _nextDownloadSource;
  _playingOnSink = _nextPlayingOnSink;
  _playStartTime = _nextPlayStartTime;

  _nextPathBuf[0] = '\0';
  _nextDownloadSource = DownloadSource::EMPTY;
  _nextPlayingOnSink = -1;
  _nextPlayStartTime = 0;

  if (_downloadSource == DownloadSource::FILE) {
    _prebufferSize = _filePrebufferSize;
  } else {
    _prebufferSize = _hostPrebufferSize;
  }

  setDownloadState(DownloadTaskState::REQUEST_START);
  setPlayState(AudioTaskState::REQUEST_START);

  xTaskNotifyGive(_downloadTaskHandle);
  xTaskNotifyGive(_audioTaskHandle);
}

void StandardAudioModule::pause() {
  // no pause implenetation
}

void StandardAudioModule::stop() {
  setPlayState(AudioTaskState::REQUEST_STOP);
  setDownloadState(DownloadTaskState::REQUEST_STOP);
}

uint8_t StandardAudioModule::getVolume(int sinkIndex) const {
  if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
    sinkIndex = SINK_COUNT - 1;
  }
  return _targetVolume[sinkIndex];
}

void StandardAudioModule::setVolume(uint8_t volume, int sinkIndex) {
  if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
    sinkIndex = SINK_COUNT - 1;
  }

  if (volume == _targetVolume[sinkIndex]) {
    return;
  }
  if (volume > MAX_VOLUME) {
    _targetVolume[sinkIndex] = MAX_VOLUME;
  } else if (volume < 0) {
    _targetVolume[sinkIndex] = 0;
  } else {
    _targetVolume[sinkIndex] = volume;
  }
  if (_eventListener) {
    _eventListener->onVolumeChanged(_targetVolume[sinkIndex], sinkIndex);
  }
  char volKey[10];
  snprintf(volKey, sizeof(volKey), "volume%d", sinkIndex);
  _preferences.putUInt(volKey, _targetVolume[sinkIndex]);
  Serial.printf("Volume: %d Sink: %d\n", _targetVolume[sinkIndex], sinkIndex);
}

void StandardAudioModule::increaseVolume(int sinkIndex) {
  if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
    sinkIndex = SINK_COUNT - 1;
  }

  setVolume(_targetVolume[sinkIndex] + 1, sinkIndex);
}

void StandardAudioModule::decreaseVolume(int sinkIndex) {
  if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
    sinkIndex = SINK_COUNT - 1;
  }

  setVolume(_targetVolume[sinkIndex] - 1, sinkIndex);
}

void StandardAudioModule::setPlayState(AudioTaskState playState) {
  bool validChange = AudioTaskStateUtil::isValidStateChange(_playState, playState);
  if (validChange) {
    _playState = playState;
  }
  if (_eventListener && validChange) {
    _eventListener->onPlayStateChanged(AudioTaskStateUtil::getTaskStateName(_playState));
  }
  if (validChange) {
    if (_playState == AudioTaskState::STOPPED) {
      _playingOnSink = -1;
    }
#if DEBUG_AUDIO == 1
    Serial.printf("Play state: %s\n", AudioTaskStateUtil::getTaskStateName(playState));
#endif
  }
}

void StandardAudioModule::setDownloadState(DownloadTaskState downloadState) {
  bool validChange = DownloadTaskStateUtil::isValidStateChange(_downloadState, downloadState);
  if (validChange) {
    _downloadState = downloadState;
  }
  if (_eventListener && validChange) {
    _eventListener->onDownloadStateChanged(DownloadTaskStateUtil::getTaskStateName(_downloadState));
  }
  if (validChange) {
    if (_downloadState == DownloadTaskState::STOPPED) {
      _downloadSource = DownloadSource::EMPTY;
    }
#if DEBUG_AUDIO == 1
    Serial.printf("Download state: %s\n", DownloadTaskStateUtil::getTaskStateName(downloadState));
#endif
  }
}

// DOWNLOAD METHODS

void StandardAudioModule::downloadTask(void* arg) {
  StandardAudioModule* self = (StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (_pathBuf[0] == '\0') {
      self->setDownloadState(DownloadTaskState::STOPPED);
      continue;
    }

    self->setDownloadState(DownloadTaskState::STARTING);
    drainRingBuffer();
    self->_fileSize = 0;
    vTaskDelay(pdMS_TO_TICKS(5));

    switch (self->_downloadSource) {
    case DownloadSource::FILE: {
      FileDataStream fileDataStream(_pathBuf);
      self->downloadFromStream(fileDataStream);
      break;
    }
    case DownloadSource::HOST: {
      HttpDataStream httpDataStream(_pathBuf);
      self->downloadFromStream(httpDataStream);
      break;
    }
    case DownloadSource::EMPTY: {
      break;
    }
    }

    self->setDownloadState(DownloadTaskState::STOPPED);
  }
}

void StandardAudioModule::downloadFromStream(DataStream& dataStream) {
  int bytesToDownload = 0;
  int zeroRead = 0;
  _lastDataAvailable = millis();
  unsigned long lastTaskDelay = millis();

  _fileSize = dataStream.openStream();
  if (_fileSize == 0) {
    return;
  }
  bytesToDownload = _fileSize;

  setDownloadState(DownloadTaskState::RUNNING);
  while (_downloadState != DownloadTaskState::STOPPED && dataStream.isConnected() && bytesToDownload > 0 &&
         millis() - _lastDataAvailable < MAX_STREAM_ZERO_READ_MS) {

    if (_downloadState == DownloadTaskState::REQUEST_STOP) {
      if (bytesToDownload > xRingbufferGetCurFreeSize(_buf_handle)) {
        bytesToDownload = xRingbufferGetCurFreeSize(_buf_handle);
      }
      if (bytesToDownload > MAX_FADE) {
        bytesToDownload = MAX_FADE;
      }
      setDownloadState(DownloadTaskState::STOPPING);
    }
    size_t br = readStreamChunk(dataStream, bytesToDownload);

    bytesToDownload -= br;

    if (millis() - lastTaskDelay > 200) {
      vTaskDelay(pdMS_TO_TICKS(5));
      lastTaskDelay = millis();
    }
  }

  dataStream.closeStream();
}

size_t StandardAudioModule::readStreamChunk(DataStream& dataStream, int maxBytesToDownload) {
  size_t ringBufferFreeSize = xRingbufferGetCurFreeSize(_buf_handle);
  int streamAvailable = dataStream.getAvailable();
  unsigned long previousLastDataAvailable = _lastDataAvailable;
  if (streamAvailable > 0) {
    _lastDataAvailable = millis();
  }
  int available = streamAvailable;
  if (available > IN_BUF_SIZE) {
    available = IN_BUF_SIZE;
  }
  if (available > ringBufferFreeSize) {
    available = ringBufferFreeSize;
  }
  if (available > maxBytesToDownload) {
    available = maxBytesToDownload;
  }
  if (available % 2) {
    available--;
  }

  if (available <= 0) {
    return 0;
  }

  int bytesRead = dataStream.read(_inBuf, available);
  if (bytesRead <= 0) {
    _lastDataAvailable = previousLastDataAvailable;
    return 0;
  }

#if DEBUG_AUDIO == 1
  _totalStreamReadCounter += bytesRead;
#endif

  UBaseType_t res = xRingbufferSend(_buf_handle, _inBuf, bytesRead, pdMS_TO_TICKS(100));
  if (res != pdTRUE) {
    Serial.printf("Failed to send item to ring buffer\n");
  }

#if DEBUG_RING_BUFFER == 1
  Serial.printf("HTTP: Received %i bytes. Requested: %i. Available: %i\n", bytesRead, available, streamAvailable);
#endif
  return (size_t)bytesRead;
}

void StandardAudioModule::drainRingBuffer() {
  unsigned long startMs = millis();
  size_t item_size;
  size_t freeSizeAtStart = xRingbufferGetCurFreeSize(_buf_handle);
  size_t freeSize = xRingbufferGetCurFreeSize(_buf_handle);
  while (freeSize < RING_BUF_SIZE) {
    uint8_t* item = (uint8_t*)xRingbufferReceiveUpTo(_buf_handle, &item_size, pdMS_TO_TICKS(10), IN_BUF_SIZE);
#if DEBUG_AUDIO == 1
    _totalBufferReadCounter += item_size;
#endif
    if (item != NULL) {
      vRingbufferReturnItem(_buf_handle, (void*)item);
    } else {
      Serial.printf("Failed to receive item from ring buffer during drain\n");
    }
    freeSize = xRingbufferGetCurFreeSize(_buf_handle);
  }
  unsigned long endMs = millis();
#if DEBUG_AUDIO == 1
  Serial.printf("Drained %u bytes from ring buffer in %u ms. Final size: %u. Total buffer read counter: %i Total stream read counter %i\n",
                RING_BUF_SIZE - freeSizeAtStart, endMs - startMs, RING_BUF_SIZE - freeSize, _totalBufferReadCounter, _totalStreamReadCounter);
#endif
}

// AUDIO PLAY METHODS

void StandardAudioModule::audioTask(void* arg) {
  StandardAudioModule* self = (StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (_pathBuf[0] == '\0') {
      setPlayState(AudioTaskState::STOPPED);
      continue;
    }

    setPlayState(AudioTaskState::STARTING);
    size_t bw;
    i2s_channel_enable(_txChan);
    vTaskDelay(pdMS_TO_TICKS(10));
    digitalWrite(_config.sdPin, HIGH);
    for (int i = 0; i < 4; i++) {
      i2s_channel_write(_txChan, _zeroBuf, BUF_SIZE, &bw, portMAX_DELAY);
    }

#if DEBUG_AUDIO == 1
    Serial.printf("Total buffer read counter: %i\n", _totalBufferReadCounter);
    Serial.printf("Total stream read counter: %i\n", _totalStreamReadCounter);
#endif

    // wait for download running
    while (_downloadState == DownloadTaskState::REQUEST_START || _downloadState == DownloadTaskState::STARTING) {
      vTaskDelay(pdMS_TO_TICKS(50));
    }

    setPlayState(AudioTaskState::PREBUFFER);
    // wait for prebuffer
    unsigned long waitStart = millis();
    while (true) {
      int ringBufferAvailable = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
      // file size is known here already from download task
      if (ringBufferAvailable >= _prebufferSize || ringBufferAvailable == _fileSize ||
          _downloadState == DownloadTaskState::STOPPED || _playState == AudioTaskState::REQUEST_STOP) {
        break;
      }
      vTaskDelay(pdMS_TO_TICKS(50));
    }
    unsigned long waitEnd = millis();
    Serial.printf("Wait for prebuffer took %u ms\n", waitEnd - waitStart);

    // wait for playStartTime
    if (_playStartTime != 0) {
      uint64_t currentMs = getCurrentMs();
      uint64_t playStartMs = static_cast<uint64_t>(_playStartTime);

      if (playStartMs > currentMs) {
        uint64_t waitTimeMs = playStartMs - currentMs;
        if (waitTimeMs < MAX_PLAY_WAIT_TIME_MS) {
          setPlayState(AudioTaskState::WAITING);
          unsigned long startMillis = millis();
#if DEBUG_AUDIO == 1
          Serial.printf("DEBUG: currentMs=%llu, playStartTime=%llu, waitTimeMs=%llu\n",
                        currentMs, static_cast<uint64_t>(_playStartTime), waitTimeMs);
#endif
          while (((uint64_t)(millis() - startMillis) < waitTimeMs) && _playState != AudioTaskState::REQUEST_STOP &&
                 _playState != AudioTaskState::STOPPED) {
            vTaskDelay(pdMS_TO_TICKS(10));
          }
        }
      }
    }

    setPlayState(AudioTaskState::RUNNING);

    // read wav header
    WavHeader wavHeader;
    bool wavHeaderRead = readWavHeader(wavHeader);
    if (wavHeaderRead) {
      updateI2SConfig(wavHeader.sampleRate, wavHeader.numChannels);
      self->playAudio(wavHeader);
    }

    // dma_desc_num * dma_frame_num * bytes per frame
    // 10 * 300 * (mono ? 2 : 4)
    // mono: 5.8 kB
    // stereo: 11.7 kB
    // testing it is possible by commenting the lines below:
    // - digitalWrite(_config.sdPin, LOW);
    // - i2s_channel_disable(_txChan);
    // silence should be the result if enough zeros were sent to i2s
    for (int i = 0; i < 8; i++) {
      i2s_channel_write(self->_txChan, self->_zeroBuf, self->BUF_SIZE, &bw, portMAX_DELAY);
    }

    digitalWrite(_config.sdPin, LOW);
    vTaskDelay(pdMS_TO_TICKS(50));
    i2s_channel_disable(_txChan);

    setPlayState(AudioTaskState::STOPPED);
  }
}

void StandardAudioModule::playAudio(WavHeader& wavHeader) {
  int bytesToPlay = _fileSize - WAV_HEADER_SIZE;
  int bytesPlayed = 0;
  int zeroRead = 0;
  _bufUsed = 0;

  while (_playState != AudioTaskState::STOPPED && bytesToPlay > 0 && zeroRead < MAX_PLAY_ZERO_READ) {

    if (_playState == AudioTaskState::REQUEST_STOP) {
      if (bytesToPlay > RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle)) {
        bytesToPlay = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
      }
      if (bytesToPlay > MAX_FADE) {
        bytesToPlay = MAX_FADE;
      }
      setPlayState(AudioTaskState::STOPPING);
    }

    uint8_t* bufFreeBlockStartPointer = _buf + _bufUsed;

    size_t maxBytesToRead = bytesToPlay;
    if (maxBytesToRead > BUF_SIZE - _bufUsed) {
      maxBytesToRead = BUF_SIZE - _bufUsed;
    }

    size_t br = readRingBuffer(maxBytesToRead, bufFreeBlockStartPointer);

    if (br % 2) {
      Serial.printf("Received odd number of bytes from ringbuffer: %i ring buffer available: %i\n",
                    br, RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle));
      _bufReadErrorCount++;
      setDownloadState(DownloadTaskState::STOPPED);
      break;
    }

    _bufUsed += br;

    uint16_t frameSize = (wavHeader.bitsPerSample / 8) * wavHeader.numChannels;
    size_t bytesToProcess = (_bufUsed / frameSize) * frameSize;
    size_t targetSize;

    if (bytesToProcess > 0) {
      processSamples(bytesToProcess, bytesToPlay, bytesPlayed, wavHeader);
      _targetBuf = _buf;
      targetSize = bytesToProcess;
      zeroRead = 0;
    } else {
      _targetBuf = _zeroBuf;
      targetSize = BUF_SIZE;
      zeroRead++;
      vTaskDelay(pdMS_TO_TICKS(5));
    }

    bool success = writeI2S(_targetBuf, targetSize);
    if (!success) {
      break;
    }

    // copy remaining data to beginning of buffer
    if (bytesToProcess > 0) {
      size_t leftover = _bufUsed - bytesToProcess;
      if (leftover > 0) {
        memmove(_buf, _buf + bytesToProcess, leftover);
        _bufUsed = leftover;
      } else {
        _bufUsed = 0;
      }
    }

    bytesToPlay -= bytesToProcess;
    bytesPlayed += bytesToProcess;
  }
}

bool StandardAudioModule::readWavHeader(WavHeader& wavHeader) {
  int zeroRead = 0;
  size_t headerRead = 0;

  int ringBufferAvailable = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
  if (_downloadState == DownloadTaskState::STOPPED && ringBufferAvailable < WAV_HEADER_SIZE) {
    return false;
  }

  while (_playState != AudioTaskState::STOPPED && headerRead < WAV_HEADER_SIZE && zeroRead < MAX_PLAY_ZERO_READ) {
    size_t br = readRingBuffer(WAV_HEADER_SIZE - headerRead, _buf);
    if (br > 0) {
      memcpy(((uint8_t*)&wavHeader) + headerRead, _buf, br);
      headerRead += br;
      zeroRead = 0;
    }
    if (br == 0) {
      vTaskDelay(pdMS_TO_TICKS(10));
      zeroRead++;
    }
    if (_playState == AudioTaskState::REQUEST_STOP) {
      return false;
    }
  }
  if (headerRead != WAV_HEADER_SIZE) {
    Serial.println("Failed to read wav header");
    return false;
  }

  Serial.printf("WAV: %u Hz, %u channels, %u bits\n", wavHeader.sampleRate, wavHeader.numChannels, wavHeader.bitsPerSample);
  return true;
}

size_t StandardAudioModule::readRingBuffer(int maxBytesToRead, uint8_t* target) {
  int ringBufferAvailable = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
  int available = ringBufferAvailable;
  if (available > maxBytesToRead) {
    available = maxBytesToRead;
  }
  if (available % 2) {
    available--;
  }

  if (available <= 0) {
    return 0;
  }

  size_t bytesRead;
  uint8_t* received = (uint8_t*)xRingbufferReceiveUpTo(_buf_handle, &bytesRead, pdMS_TO_TICKS(100), available);
#if DEBUG_AUDIO == 1
  _totalBufferReadCounter += bytesRead;
#endif

  if (bytesRead <= 0) {
    return 0;
  }

  if (received != NULL) {
    memcpy(target, received, bytesRead);
    vRingbufferReturnItem(_buf_handle, (void*)received);
  } else {
    return 0;
  }

#if DEBUG_RING_BUFFER == 1
  Serial.printf("Buffer: Received %i bytes. Requested: %i. Ring buffer available: %i\n", bytesRead, available, ringBufferAvailable);
#endif

  return bytesRead;
}

void StandardAudioModule::processSamples(size_t br, int bytesLeftToPlay, int bytesPlayed, WavHeader& wavHeader) {
  int16_t* s = (int16_t*)_buf;

  bool fadeIn = false;
  bool fadeOut = false;
  uint32_t fadeCount = MAX_FADE;

  if (bytesPlayed <= (int)MAX_FADE) {
    fadeCount = bytesPlayed;
    fadeIn = true;
    // Serial.printf("Fade in from %i bytes\n", fadeCount);
  } else if (bytesLeftToPlay <= (int)MAX_FADE) {
    fadeCount = bytesLeftToPlay;
    fadeOut = true;
    // Serial.printf("Fade out from %i bytes\n", fadeCount);
  }

  // shiftAmount == log(2, MAX_FADE)
  uint8_t shiftAmount = 14;
  for (size_t i = 0; i < br / 2; i++) {
    if (fadeIn || fadeOut) {
      s[i] = ((int32_t)scaleSample(s[i], _volume[_playingOnSink]) * fadeCount) >> shiftAmount;
      if (i % wavHeader.numChannels == 0) {
        if (fadeIn) {
          if (fadeCount + 2 * wavHeader.numChannels <= MAX_FADE) {
            fadeCount = fadeCount + 2 * wavHeader.numChannels;
          } else {
            fadeCount = MAX_FADE;
          }
        } else if (fadeOut) {
          if (fadeCount >= 2 * wavHeader.numChannels) {
            fadeCount = fadeCount - 2 * wavHeader.numChannels;
          } else {
            fadeCount = 0;
          }
        }
      }
    } else {
      s[i] = scaleSample(s[i], _volume[_playingOnSink]);
    }
  }
}

bool StandardAudioModule::writeI2S(uint8_t* data, size_t size) {
  size_t bw;
  esp_err_t err = i2s_channel_write(_txChan, data, size, &bw, portMAX_DELAY);
  if (err != ESP_OK) {
    Serial.printf("I2S error: %d\n", err);
    return false;
  }
  if (bw != size) {
    Serial.printf("I2S short write: %u / %u\n", bw, size);
    return false;
  }
  return true;
}

void StandardAudioModule::initI2SConfig() {
  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan_cfg.dma_desc_num = 10;
  chan_cfg.dma_frame_num = 300;
  i2s_new_channel(&chan_cfg, &_txChan, NULL);

  i2s_std_config_t std_cfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(48000),
      .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
      .gpio_cfg = {
          .mclk = I2S_GPIO_UNUSED,
          .bclk = (gpio_num_t)_config.bclkPin,
          .ws = (gpio_num_t)_config.lrcPin,
          .dout = (gpio_num_t)_config.doutPin,
          .din = I2S_GPIO_UNUSED}};

  i2s_channel_init_std_mode(_txChan, &std_cfg);
  // i2s_channel_enable(_txChan);
}

void StandardAudioModule::updateI2SConfig(uint32_t rate, uint16_t channels) {
  i2s_std_config_t std_cfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate),
      .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, (channels == 2) ? I2S_SLOT_MODE_STEREO : I2S_SLOT_MODE_MONO),
      .gpio_cfg = {
          .mclk = I2S_GPIO_UNUSED,
          .bclk = (gpio_num_t)_config.bclkPin,
          .ws = (gpio_num_t)_config.lrcPin,
          .dout = (gpio_num_t)_config.doutPin,
          .din = I2S_GPIO_UNUSED}};

  i2s_channel_disable(_txChan);
  i2s_channel_reconfig_std_clock(_txChan, &std_cfg.clk_cfg);
  i2s_channel_reconfig_std_slot(_txChan, &std_cfg.slot_cfg);
  i2s_channel_enable(_txChan);
}
