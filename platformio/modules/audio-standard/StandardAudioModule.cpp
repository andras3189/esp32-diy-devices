#include "StandardAudioModule.h"

#include <cstdlib>
#include <cstring>
#include <strings.h>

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

StandardAudioModule::StandardAudioModule(
    const StandardAudioConfig& config,
    AudioOutput& output,
    PreferencesStorage& preferences,
    TimeProvider& timeProvider,
    Logger& logger)
    : _logger(logger),
      _config(config),
      _output(output),
      _preferences(preferences),
      _timeProvider(timeProvider),
      _hostPrebufferMs(config.defaultHostPrebufferMs),
      _filePrebufferMs(config.defaultFilePrebufferMs),
      _prebufferSize(config.bufSize) {
  _buf = (uint8_t*)calloc(1, _config.bufSize);
  _inBuf = (uint8_t*)calloc(1, _config.inBufSize);
  _zeroBuf = (uint8_t*)calloc(1, _config.bufSize);
  _pcmOutBuf = (uint8_t*)calloc(1, PCM_OUT_BUF_SIZE);

  for (int i = 0; i < SINK_COUNT; i++) {
    _volume[i] = 3;
    _startVolume[i] = 3;
    _targetVolume[i] = 3;
    _lastTargetVolume[i] = 3;
    _volumeChangeStartMs[i] = 0;
  }
}

void StandardAudioModule::setup() {
  getRingBuffer().create(_config.ringBufSize);
  _output.initConfig(_sampleRate, _channels);

  initTasks();

  _preferences.begin("standardaudio", true);

  for (uint8_t i = 0; i < SINK_COUNT; i++) {
    char key[10];
    snprintf(key, sizeof(key), "volume%d", i);

    _volume[i] = _preferences.getUInt(key, 5U);
    _targetVolume[i] = _volume[i];
    _lastTargetVolume[i] = _volume[i];
    _startVolume[i] = _volume[i];
    _volumeChangeStartMs[i] = 0;
  }

  _hostPrebufferMs = _preferences.getUInt("hostPrebufferMs", _config.defaultHostPrebufferMs);
  _filePrebufferMs = _preferences.getUInt("filePrebufferMs", _config.defaultFilePrebufferMs);

  _preferences.end();
}

void StandardAudioModule::loop() {
  unsigned long now = _timeProvider.millis();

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
        // _logger.printf("volume = %u\n", _volume[i]);
      } else {
        int32_t totalChange = (int32_t)_targetVolume[i] - _startVolume[i];
        int32_t currentOffset = (totalChange * (int32_t)elapsed) / (int32_t)_config.volumeChangeDurationMs;

        _volume[i] = (uint8_t)(_startVolume[i] + currentOffset);
        // if (currentOffset != 0) {
        //   _logger.printf("volume = %u\n", _volume[i]);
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

void StandardAudioModule::addDecoder(AudioDecoder& decoder) {
  if (_decoderCount < MAX_DECODERS) {
    _decoders[_decoderCount++] = &decoder;
  }
}

AudioDecoder* StandardAudioModule::findDecoder(const char* path) const {
  if (path == nullptr) {
    return nullptr;
  }
  size_t pathLen = strlen(path);
  for (size_t i = 0; i < _decoderCount; i++) {
    if (_decoders[i] != nullptr) {
      const char* ext = _decoders[i]->getSupportedExtension();
      size_t extLen = strlen(ext);
      if (pathLen >= extLen && strcasecmp(path + pathLen - extLen, ext) == 0) {
        return _decoders[i];
      }
    }
  }
  return nullptr;
}

void StandardAudioModule::playFile(const char* path, int sinkIndex, uint64_t playStartTime) {
  play(path, DownloadSource::FILE, sinkIndex, playStartTime, false);
}

void StandardAudioModule::playHost(const char* url, int sinkIndex, uint64_t playStartTime) {
  play(url, DownloadSource::HOST, sinkIndex, playStartTime, false);
}

void StandardAudioModule::play(const char* path, const DownloadSource downloadSource, int sinkIndex, uint64_t playStartTime, bool resume) {
  AudioDecoder* decoder = findDecoder(path);
  if (decoder == nullptr) {
    _logger.println("Error: Unsupported audio format");
    return;
  }
  if (sinkIndex < 0 || sinkIndex >= SINK_COUNT) {
    sinkIndex = SINK_COUNT - 1;
  }
  if ((_nextPlayingOnSink == -1 || _nextPlayingOnSink > sinkIndex) &&
      (_playState == AudioTaskState::STOPPED || _playingOnSink > sinkIndex)) {
    // note: to protect the priority play during pause, use for the second part:
    // (!_paused && _playState == AudioTaskState::STOPPED) || _playingOnSink > sinkIndex
    strncpy(_nextPathBuf, path, PATH_MAX_LEN - 1);
    _nextPathBuf[PATH_MAX_LEN - 1] = '\0';

    _nextDownloadSource = downloadSource;
    _nextPlayingOnSink = sinkIndex;
    _nextPlayStartTime = playStartTime;
    _nextDecoder = decoder;
    _nextResumeFromPause = resume;
    _paused = false;
  }
}

void StandardAudioModule::playNext() {
  strncpy(_pathBuf, _nextPathBuf, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  _downloadSource = _nextDownloadSource;
  _playingOnSink = _nextPlayingOnSink;
  _playStartTime = _nextPlayStartTime;
  _decoder = _nextDecoder;
  _resumeFromPause = _nextResumeFromPause;

  _nextPathBuf[0] = '\0';
  _nextDownloadSource = DownloadSource::EMPTY;
  _nextPlayingOnSink = -1;
  _nextPlayStartTime = 0;
  _nextDecoder = nullptr;
  _nextResumeFromPause = false;

  _prebufferSize = calculatePrebufferSize();

  setDownloadState(DownloadTaskState::REQUEST_START);
  setPlayState(AudioTaskState::REQUEST_START);
  _bufferReadState = BufferState::PROCESSING;
  _bufferWriteState = BufferState::PROCESSING;

  if (!_resumeFromPause) {
    drainRingBuffer();
    _bufUsed = 0;
    _fileSize = 0;
    _bytesDownloaded = 0;
  }

  notifyTasks();
}

void StandardAudioModule::pause() {
  if (_playState != AudioTaskState::RUNNING) {
    return;
  }
  if (!_paused) {
    stop();
    _paused = true;
  }
}

void StandardAudioModule::resume() {
  if (_playState != AudioTaskState::STOPPED || _downloadState != DownloadTaskState::STOPPED) {
    return;
  }
  if (_paused) {
    // play will set paused = false
    play(_pathBuf, _downloadSource, _playingOnSink, 0, true);
  }
}

void StandardAudioModule::stop() {
  _paused = false;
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
  _preferences.begin("standardaudio", false);
  _preferences.putUInt(volKey, _targetVolume[sinkIndex]);
  _preferences.end();
  _logger.printf("Volume: %d Sink: %d\n", _targetVolume[sinkIndex], sinkIndex);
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
#if DEBUG_AUDIO == 1
    _logger.printf("Play state: %s\n", AudioTaskStateUtil::getTaskStateName(playState));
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
#if DEBUG_AUDIO == 1
    _logger.printf("Download state: %s\n", DownloadTaskStateUtil::getTaskStateName(downloadState));
#endif
  }
}

size_t StandardAudioModule::calculatePrebufferSize() const {
  uint32_t prebufferMs = (_downloadSource == DownloadSource::FILE) ? _filePrebufferMs : _hostPrebufferMs;
  size_t estimatedByteRate = (_decoder != nullptr) ? _decoder->getEstimatedByteRate() : (32 * 1024);
  size_t targetPrebufferSize = (size_t)(((uint64_t)prebufferMs * estimatedByteRate) / 1000ULL);
  if (prebufferMs > 0 && targetPrebufferSize < _config.bufSize) {
    targetPrebufferSize = _config.bufSize;
  }
  if (targetPrebufferSize > _config.ringBufSize) {
    targetPrebufferSize = _config.ringBufSize;
  }
  return targetPrebufferSize;
}

// DOWNLOAD METHODS

void StandardAudioModule::runDownloadTaskIteration() {
  if (_pathBuf[0] == '\0') {
    setDownloadState(DownloadTaskState::STOPPED);
    _bufferWriteState = BufferState::ERROR;
    return;
  }

  setDownloadState(DownloadTaskState::STARTING);
  taskDelay(5);

  std::unique_ptr<DataStream> dataStream = createDataStream(_downloadSource, _pathBuf);
  if (dataStream != nullptr) {
    downloadFromStream(*dataStream);
  }

  setDownloadState(DownloadTaskState::STOPPED);
  if (_bufferWriteState != BufferState::ERROR) {
    _bufferWriteState = BufferState::STOPPED;
  }
}

void StandardAudioModule::downloadFromStream(DataStream& dataStream) {
  if (_resumeFromPause && _fileSize > 0 && _bytesDownloaded >= _fileSize) {
    return;
  }
  _lastDataAvailable = _timeProvider.millis();
  unsigned long lastTaskDelay = _timeProvider.millis();

  _fileSize = dataStream.openStream(_bytesDownloaded);
  if (_fileSize == 0) {
    return;
  }

  setDownloadState(DownloadTaskState::RUNNING);
  size_t iteration = 0;
  while (dataStream.isConnected() && _bufferReadState == BufferState::PROCESSING && (_fileSize == -1 || _bytesDownloaded < _fileSize)) {

    size_t ringBufferFreeSize = getRingBuffer().getFreeSize();

    if (ringBufferFreeSize > 0) {
      size_t br = readStreamChunk(dataStream, ringBufferFreeSize);
      _bytesDownloaded += br;

      if (br > 0) {
        _lastDataAvailable = _timeProvider.millis();
      } else if (_timeProvider.millis() - _lastDataAvailable >= MAX_STREAM_ZERO_READ_MS) {
        _bufferWriteState = BufferState::ERROR;
        break;
      }
    }

    if (_timeProvider.millis() - lastTaskDelay > 200) {
      taskDelay(5);
      lastTaskDelay = _timeProvider.millis();
    }

    onDownloadLoop(iteration);
    iteration++;
  }

  dataStream.closeStream();
}

size_t StandardAudioModule::readStreamChunk(DataStream& dataStream, size_t maxBytesToDownload) {
  int streamAvailable = dataStream.getAvailable();
  int available = streamAvailable;
  if (available > _config.inBufSize) {
    available = _config.inBufSize;
  }
  if (available > maxBytesToDownload) {
    available = maxBytesToDownload;
  }

  if (available <= 0) {
    return 0;
  }

  int bytesRead = dataStream.read(_inBuf, available);
  if (bytesRead <= 0) {
    return 0;
  }

#if DEBUG_AUDIO == 1
  _totalStreamReadCounter += bytesRead;
#endif

  getRingBuffer().write(_inBuf, bytesRead, 100);

#if DEBUG_RING_BUFFER == 1
  _logger.printf("HTTP: Received %i bytes. Requested: %i. Available: %i\n", bytesRead, available, streamAvailable);
#endif
  return (size_t)bytesRead;
}

void StandardAudioModule::drainRingBuffer() {
#if DEBUG_AUDIO == 1
  unsigned long startMs = _timeProvider.millis();
  size_t freeSizeAtStart = getRingBuffer().getFreeSize();
#endif
  getRingBuffer().drain();
#if DEBUG_AUDIO == 1
  size_t freeSizeAtEnd = getRingBuffer().getFreeSize();
  _totalBufferReadCounter += freeSizeAtEnd - freeSizeAtStart;
  unsigned long endMs = _timeProvider.millis();
  _logger.printf("Drained %u bytes from ring buffer in %u ms. Final size: %u. Total buffer read counter: %i Total stream read counter %i\n",
                 _config.ringBufSize - freeSizeAtStart, endMs - startMs, _config.ringBufSize - freeSizeAtEnd, _totalBufferReadCounter, _totalStreamReadCounter);
#endif
}

// AUDIO PLAY METHODS

void StandardAudioModule::runAudioTaskIteration() {
  setPlayState(AudioTaskState::STARTING);
  _output.enable();
  for (int i = 0; i < 4; i++) {
    _output.write(_zeroBuf, _config.bufSize);
  }

#if DEBUG_AUDIO == 1
  _logger.printf("Total buffer read counter: %i\n", _totalBufferReadCounter);
  _logger.printf("Total stream read counter: %i\n", _totalStreamReadCounter);
#endif

  if (_decoder != nullptr) {
    if (!_resumeFromPause) {
      _decoder->begin(_fileSize);
    }

    // wait for prebuffer
    setPlayState(AudioTaskState::PREBUFFER);
    unsigned long waitStart = _timeProvider.millis();
    size_t prebufferIteration = 0;
    while (true) {
      int bufferAvailable = _config.ringBufSize - getRingBuffer().getFreeSize() + _bufUsed;
      if (bufferAvailable >= _prebufferSize || _bufferWriteState != BufferState::PROCESSING ||
          _playState == AudioTaskState::REQUEST_STOP) {
        break;
      }
      taskDelay(50);
      onPrebufferWaitLoop(prebufferIteration);
      prebufferIteration++;
    }
    unsigned long waitEnd = _timeProvider.millis();
    _logger.printf("Wait for prebuffer took %u ms\n", waitEnd - waitStart);

    // wait for playStartTime
    if (_playStartTime != 0) {
      uint64_t currentMs = _timeProvider.getCurrentMs();
      uint64_t playStartMs = static_cast<uint64_t>(_playStartTime);

      if (playStartMs > currentMs) {
        uint64_t waitTimeMs = playStartMs - currentMs;
        if (waitTimeMs < MAX_PLAY_WAIT_TIME_MS) {
          setPlayState(AudioTaskState::WAITING);
          unsigned long startMillis = _timeProvider.millis();
  #if DEBUG_AUDIO == 1
          _logger.printf("DEBUG: currentMs=%llu, playStartTime=%llu, waitTimeMs=%llu\n",
                        currentMs, static_cast<uint64_t>(_playStartTime), waitTimeMs);
  #endif
          size_t waitIteration = 0;
          while (((uint64_t)(_timeProvider.millis() - startMillis) < waitTimeMs) && _playState != AudioTaskState::REQUEST_STOP &&
                _playState != AudioTaskState::STOPPED) {
            taskDelay(10);
            onPlayStartTimeWaitLoop(waitIteration);
            waitIteration++;
          }
        }
      }
    }

    setPlayState(AudioTaskState::RUNNING);

    playAudio(*_decoder);
  }

  // dma_desc_num * dma_frame_num * bytes per frame
  // 10 * 300 * (mono ? 2 : 4)
  // mono: 5.8 kB
  // stereo: 11.7 kB
  // testing it is possible by commenting the line below:
  // - _output.disable()
  // silence should be the result if enough zeros were sent to i2s
  for (int i = 0; i < 8; i++) {
    _output.write(_zeroBuf, _config.bufSize);
  }

  _output.disable();

  setPlayState(AudioTaskState::STOPPED);
  if (_bufferReadState != BufferState::ERROR) {
    _bufferReadState = BufferState::STOPPED;
  }
}

void StandardAudioModule::playAudio(AudioDecoder& decoder) {
  int bytesToPlay = -1;
  int bytesPlayed = 0;
  int zeroRead = 0;

  size_t iteration = 0;
  while (true) {
    bool writing = _bufferWriteState == BufferState::PROCESSING;
    int ringBufferUsed = _config.ringBufSize - getRingBuffer().getFreeSize();
    if (!writing && ringBufferUsed == 0 && _bufUsed == 0) {
      break;
    }
    if (_playState == AudioTaskState::STOPPING && bytesToPlay == 0) {
      break;
    }
    if (_playState == AudioTaskState::REQUEST_STOP) {
      bytesToPlay = (bytesPlayed < (int)_config.maxFade) ? bytesPlayed : _config.maxFade;
      setPlayState(AudioTaskState::STOPPING);
    }

    uint8_t* bufFreeBlockStartPointer = _buf + _bufUsed;

    size_t maxBytesToRead = ringBufferUsed;
    if (maxBytesToRead > _config.bufSize - _bufUsed) {
      maxBytesToRead = _config.bufSize - _bufUsed;
    }

    size_t br = readRingBuffer(maxBytesToRead, bufFreeBlockStartPointer);

    _bufUsed += br;

    DecodeResult decodeResult = decoder.decode(_buf, _bufUsed, _pcmOutBuf, PCM_OUT_BUF_SIZE);

    if (decodeResult.error) {
      _bufferReadState = BufferState::ERROR;
      break;
    }

    // copy remaining data to beginning of buffer
    if (decodeResult.consumed > 0) {
      size_t leftover = _bufUsed - decodeResult.consumed;
      if (leftover > 0) {
        memmove(_buf, _buf + decodeResult.consumed, leftover);
        _bufUsed = leftover;
      } else {
        _bufUsed = 0;
      }
    }

    // buffer full but nothing was consumed -> would be the same on next iteration
    if (decodeResult.consumed == 0 && _bufUsed == _config.bufSize) {
      _bufferReadState = BufferState::ERROR;
      break;
    }

    size_t targetSize;

    if (decodeResult.pcmBytes > 0) {
      if (decodeResult.format.channels != 0 && decodeResult.format.sampleRate != 0) {
        if (_channels != decodeResult.format.channels || _sampleRate != decodeResult.format.sampleRate) {
          _sampleRate = decodeResult.format.sampleRate;
          _channels = decodeResult.format.channels;
          _output.updateConfig(_sampleRate, _channels);
          taskDelay(10);
        }
      }

      processSamples(_pcmOutBuf, decodeResult.pcmBytes, bytesToPlay, bytesPlayed);
      _targetBuf = _pcmOutBuf;
      targetSize = decodeResult.pcmBytes;
      zeroRead = 0;
      if (bytesToPlay != -1) {
        bytesToPlay = (bytesToPlay > (int)decodeResult.pcmBytes) ? (bytesToPlay - decodeResult.pcmBytes) : 0;
      }
      bytesPlayed += decodeResult.pcmBytes;
    } else if (decodeResult.consumed > 0 || _config.ringBufSize - getRingBuffer().getFreeSize() > 0) {
      // don't send zeros to i2s if decoder skipped non-audio data or data is already waiting in ringbuffer
      // in this case this is also true: _bufUsed < _config.bufSize
      // continue playing as soon as possible
      // (use latest ring buffer used size)
      _targetBuf = _zeroBuf;
      targetSize = 0;
      zeroRead = 0;
    } else if (writing) {
      // more data is coming but not in ring buffer yet
      // (use latest ring buffer used size)
      _targetBuf = _zeroBuf;
      targetSize = _config.bufSize;
      zeroRead++;
      bytesPlayed = 0;
      taskDelay(5);
    } else {
      break;
    }

    if (zeroRead >= MAX_PLAY_ZERO_READ) {
      _bufferReadState = BufferState::ERROR;
      break;
    }

    if (targetSize > 0) {
      bool success = _output.write(_targetBuf, targetSize);
      if (!success) {
        break;
      }
    }

    onPlayAudioLoop(iteration);
    iteration++;
  }
}

size_t StandardAudioModule::readRingBuffer(int maxBytesToRead, uint8_t* target) {
  size_t totalBytesRead = getRingBuffer().read(target, maxBytesToRead);

#if DEBUG_AUDIO == 1
  _totalBufferReadCounter += totalBytesRead;
#endif

#if DEBUG_RING_BUFFER == 1
  _logger.printf("Buffer: Received %i bytes. Requested: %i. Ring buffer available: %i\n", totalBytesRead, available, ringBufferAvailable);
#endif

  return totalBytesRead;
}

void StandardAudioModule::processSamples(uint8_t* inBuf, size_t br, int bytesLeftToPlay, int bytesPlayed) {
  int16_t* s = (int16_t*)inBuf;

  bool fadeIn = false;
  bool fadeOut = false;
  uint32_t fadeCount = _config.maxFade;

  if (bytesLeftToPlay != -1 && bytesLeftToPlay <= (int)_config.maxFade) {
    fadeCount = bytesLeftToPlay;
    fadeOut = true;
    // _logger.printf("Fade out from %i bytes\n", fadeCount);
  } else if (bytesPlayed <= (int)_config.maxFade) {
    fadeCount = bytesPlayed;
    fadeIn = true;
    // _logger.printf("Fade in from %i bytes\n", fadeCount);
  }

  // shiftAmount == log(2, _config.maxFade)
  uint8_t shiftAmount = 0;
  for (size_t v = _config.maxFade; v > 1; v >>= 1) {
    shiftAmount++;
  }
  for (size_t i = 0; i < br / 2; i++) {
    if (fadeIn || fadeOut) {
      s[i] = ((int32_t)scaleSample(s[i], _volume[_playingOnSink]) * fadeCount) >> shiftAmount;
      if (i % _channels == 0) {
        if (fadeIn) {
          if (fadeCount + 2 * _channels <= _config.maxFade) {
            fadeCount = fadeCount + 2 * _channels;
          } else {
            fadeCount = _config.maxFade;
          }
        } else if (fadeOut) {
          if (fadeCount >= 2 * _channels) {
            fadeCount = fadeCount - 2 * _channels;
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
