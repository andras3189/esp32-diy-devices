#include "StandardAudioModule.h"

#include <SPIFFS.h>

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
}

void StandardAudioModule::setup() {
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
  _volume = _preferences.getUInt("volume", 5U);
  _targetVolume = _volume;
  _lastTargetVolume = _volume;

  SPIFFS.begin();
}

void StandardAudioModule::loop() {
  if (_targetVolume != _lastTargetVolume) {
    _volumeChangeStartMs = millis();
    _startVolume = _volume;
    _lastTargetVolume = _targetVolume;
  }

  if (_volume != _targetVolume) {
    unsigned long elapsed = millis() - _volumeChangeStartMs;

    if (elapsed >= _config.volumeChangeDurationMs) {
      _volume = _targetVolume;
      // Serial.printf("volume = %u\n", _volume);
    } else {
      int32_t totalChange = (int32_t)_targetVolume - _startVolume;
      int32_t currentOffset = (totalChange * (int32_t)elapsed) / (int32_t)_config.volumeChangeDurationMs;

      _volume = (uint8_t)(_startVolume + currentOffset);
      // if (currentOffset != 0) {
      //   Serial.printf("volume = %u\n", _volume);
      // }
    }
  }
}

// MAIN METHODS

// TODO only one method for play instead of playFile/playHost and pass downloadSource as parameter
void StandardAudioModule::playFile(const char* path) {
  if (_playState != PlayState::STOPPED || _downloadState != DownloadState::STOPPED || path == nullptr) {
    return;
  }
  strncpy(_pathBuf, path, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  _downloadSource = DownloadSource::FILE;
  setDownloadState(DownloadState::REQUEST_DOWNLOAD);
  setPlaying(PlayState::REQUEST_PLAYING);
  xTaskNotifyGive(_downloadTaskHandle);
  xTaskNotifyGive(_audioTaskHandle);
}

void StandardAudioModule::playHost(const char* url) {
  if (_playState != PlayState::STOPPED || _downloadState != DownloadState::STOPPED || url == nullptr) {
    return;
  }
  strncpy(_pathBuf, url, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  _downloadSource = DownloadSource::HOST;
  setDownloadState(DownloadState::REQUEST_DOWNLOAD);
  setPlaying(PlayState::REQUEST_PLAYING);
  xTaskNotifyGive(_downloadTaskHandle);
  xTaskNotifyGive(_audioTaskHandle);
}

void StandardAudioModule::pause() {
  // no pause implenetation
}

void StandardAudioModule::stop() {
  if (_playState == PlayState::PLAYING) {
    setPlaying(PlayState::REQUEST_STOP);
  }
  if (_downloadState == DownloadState::DOWNLOADING) {
    setDownloadState(DownloadState::REQUEST_STOP);
  }
}

void StandardAudioModule::setVolume(uint8_t volume) {
  if (volume == _targetVolume) {
    return;
  }
  if (volume > MAX_VOLUME) {
    _targetVolume = MAX_VOLUME;
  } else if (volume < 0) {
    _targetVolume = 0;
  } else {
    _targetVolume = volume;
  }
  if (_eventListener) {
    _eventListener->onVolumeChanged(_targetVolume);
  }
  _preferences.putUInt("volume", _targetVolume);
  Serial.printf("Volume: %d\n", _targetVolume);
}

void StandardAudioModule::increaseVolume() {
  setVolume(_targetVolume + 1);
}

void StandardAudioModule::decreaseVolume() {
  setVolume(_targetVolume - 1);
}

void StandardAudioModule::setPlaying(PlayState playState) {
  bool changed = (playState == PlayState::STOPPED && _playState != PlayState::STOPPED) ||
                 (playState != PlayState::STOPPED && _playState == PlayState::STOPPED);
#if DEBUG_AUDIO == 1
  if (playState != _playState) {
    Serial.printf("Play state: %s\n", getPlayStateName(playState));
  }
#endif
  _playState = playState;
  // TODO dont use boolean in event listener, but string, also for download state
  if (_eventListener && changed) {
    _eventListener->onPlayingChanged(_playState != PlayState::STOPPED);
  }
}

void StandardAudioModule::setDownloadState(DownloadState downloadState) {
  bool changed = (downloadState == DownloadState::STOPPED && _downloadState != DownloadState::STOPPED) ||
                 (downloadState != DownloadState::STOPPED && _downloadState == DownloadState::STOPPED);
#if DEBUG_AUDIO == 1
  if (downloadState != _downloadState) {
    Serial.printf("Download state: %s\n", getDownloadStateName(downloadState));
  }
#endif
  _downloadState = downloadState;
  if (_eventListener && changed) {
    // TODO implement
    // _eventListener->onDownloadStateChanged(_downloadState != DownloadState::STOPPED);
  }
}

// DOWNLOAD METHODS

void StandardAudioModule::downloadTask(void* arg) {
  StandardAudioModule* self = (StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (_pathBuf[0] == '\0') {
      self->_downloadSource = DownloadSource::EMPTY;
      self->setDownloadState(DownloadState::STOPPED);
      continue;
    }

    self->setDownloadState(DownloadState::PREPARE);
    drainRingBuffer();
    self->_fileSize = 0;
    vTaskDelay(pdMS_TO_TICKS(5));

    switch (self->_downloadSource) {
    case DownloadSource::FILE:
      self->downloadFromFile();
      break;
    case DownloadSource::HOST:
      self->downloadFromHost();
      break;
    case DownloadSource::EMPTY:
      break;
    }

    self->_downloadSource = DownloadSource::EMPTY;
    self->setDownloadState(DownloadState::STOPPED);
  }
}

void StandardAudioModule::downloadFromHost() {
  HTTPClient http;
  WiFiClient* stream = nullptr;
  int bytesToDownload = 0;
  int maxZeroRead = 2048;
  int zeroRead = 0;

  _fileSize = openHttp(http, stream);
  if (_fileSize == 0) {
    _downloadSource = DownloadSource::EMPTY;
    setDownloadState(DownloadState::STOPPED);
    return;
  }
  bytesToDownload = _fileSize;

  setDownloadState(DownloadState::DOWNLOADING);
  while (_downloadState != DownloadState::STOPPED && http.connected() && bytesToDownload > 0 && zeroRead < maxZeroRead) {

    if (_downloadState == DownloadState::REQUEST_STOP) {
      if (bytesToDownload > xRingbufferGetCurFreeSize(_buf_handle)) {
        bytesToDownload = xRingbufferGetCurFreeSize(_buf_handle);
      }
      if (bytesToDownload > MAX_FADE) {
        bytesToDownload = MAX_FADE;
      }
      setDownloadState(DownloadState::STOPPING);
    }
    size_t br = readStreamChunk(stream, bytesToDownload);

    bytesToDownload -= br;

    if (br == 0) {
      zeroRead++;
      vTaskDelay(pdMS_TO_TICKS(50));
    } else {
      zeroRead = 0;
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }

  http.end();
}

int StandardAudioModule::openHttp(HTTPClient& http, WiFiClient*& stream) {
  if (!http.begin(_pathBuf))
    return 0;

  if (http.GET() != HTTP_CODE_OK) {
    http.end();
    return 0;
  }

  int len = http.getSize();
  stream = http.getStreamPtr();
  if (!stream) {
    http.end();
    return 0;
  }
  Serial.printf("http stream size = %i\n", len);
  return len;
}

size_t StandardAudioModule::readStreamChunk(WiFiClient* stream, int maxBytesToDownload) {
  size_t ringBufferFreeSize = xRingbufferGetCurFreeSize(_buf_handle);
  int streamAvailable = stream->available();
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

  int bytesRead = stream->read(_inBuf, available);
  if (bytesRead < 0) {
    return 0;
  }

#if DEBUG_AUDIO == 1
  _totalHttpReadCounter += bytesRead;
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

// TODO duplication of downloadFromHost
void StandardAudioModule::downloadFromFile() {

  File f;
  int bytesToDownload = 0;
  int maxZeroRead = 2048;
  int zeroRead = 0;

  f = SPIFFS.open(_pathBuf, "r");

  // TODO check if file exists

  if (!f) {
    _downloadSource = DownloadSource::EMPTY;
    setDownloadState(DownloadState::STOPPED);
    return;
  }
  _fileSize = f.size();
  bytesToDownload = _fileSize;

  Serial.printf("File size: %i\n", bytesToDownload);

  setDownloadState(DownloadState::DOWNLOADING);
  while (_downloadState != DownloadState::STOPPED && bytesToDownload > 0 && zeroRead < maxZeroRead) {

    if (_downloadState == DownloadState::REQUEST_STOP) {
      if (bytesToDownload > xRingbufferGetCurFreeSize(_buf_handle)) {
        bytesToDownload = xRingbufferGetCurFreeSize(_buf_handle);
      }
      if (bytesToDownload > MAX_FADE) {
        bytesToDownload = MAX_FADE;
      }
      setDownloadState(DownloadState::STOPPING);
    }
    size_t br = readFileChunk(f, bytesToDownload);

    bytesToDownload -= br;

    if (br == 0) {
      zeroRead++;
      Serial.printf("zero read %d\n", zeroRead);
      vTaskDelay(pdMS_TO_TICKS(50));
    } else {
      zeroRead = 0;
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }

  f.close();
}

// TODO duplication of readStreamChunk
size_t StandardAudioModule::readFileChunk(File& file, int maxBytesToDownload) {
  size_t ringBufferFreeSize = xRingbufferGetCurFreeSize(_buf_handle);
  int available = IN_BUF_SIZE;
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

  int bytesRead = file.read(_inBuf, available);
  if (bytesRead < 0) {
    return 0;
  }

  UBaseType_t res = xRingbufferSend(_buf_handle, _inBuf, bytesRead, pdMS_TO_TICKS(100));
  if (res != pdTRUE) {
    Serial.printf("Failed to send item to ring buffer\n");
  }

#if DEBUG_RING_BUFFER == 1
  Serial.printf("HTTP: Received %i bytes. Requested: %i\n", bytesRead, available);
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
  Serial.printf("Drained %u bytes from ring buffer in %u ms. Final size: %u. Total buffer read counter: %i Total http read counter %i\n",
                RING_BUF_SIZE - freeSizeAtStart, endMs - startMs, RING_BUF_SIZE - freeSize, _totalBufferReadCounter, _totalHttpReadCounter);
#endif
}

// AUDIO PLAY METHODS

void StandardAudioModule::audioTask(void* arg) {
  StandardAudioModule* self = (StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (_pathBuf[0] == '\0') {
      setPlaying(PlayState::STOPPED);
      continue;
    }

    setPlaying(PlayState::PREPARE);
    size_t bw;
    i2s_channel_enable(_txChan);
    vTaskDelay(pdMS_TO_TICKS(10));
    digitalWrite(_config.sdPin, HIGH);
    for (int i = 0; i < 4; i++) {
      i2s_channel_write(_txChan, _zeroBuf, BUF_SIZE, &bw, portMAX_DELAY);
    }

#if DEBUG_AUDIO == 1
    Serial.printf("Total buffer read counter: %i\n", _totalBufferReadCounter);
    Serial.printf("Total http read counter: %i\n", _totalHttpReadCounter);
#endif
    self->playAudio();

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

    setPlaying(PlayState::STOPPED);
  }
}

void StandardAudioModule::playAudio() {
  size_t targetSize;

  while (_downloadState == DownloadState::REQUEST_DOWNLOAD || _downloadState == DownloadState::PREPARE) {
    vTaskDelay(pdMS_TO_TICKS(50));
  }

  int bytesToPlay = _fileSize;
  int bytesPlayed = 0;
  int maxZeroRead = 2048;
  int zeroRead = 0;

#if DEBUG_AUDIO == 1
  unsigned long waitStart = millis();
#endif
  while (true) {
    int ringBufferAvailable = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
    if (ringBufferAvailable >= PREBUFFER_SIZE || ringBufferAvailable == bytesToPlay || _downloadState == DownloadState::STOPPED) {
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
#if DEBUG_AUDIO == 1
  unsigned long waitEnd = millis();
  Serial.printf("Wait for prebuffer took %u ms\n", waitEnd - waitStart);
#endif

  setPlaying(PlayState::PLAYING);
  _bufUsed = 0;

  // read wav header
  WavHeader header;
  size_t headerRead = 0;
  while (_playState != PlayState::STOPPED && headerRead < 44 && zeroRead < maxZeroRead) {
    size_t br = readRingBuffer(44 - headerRead, _buf);
    if (br > 0) {
      memcpy(((uint8_t*)&header) + headerRead, _buf, br);
      headerRead += br;
      zeroRead = 0;
    }
    if (br == 0) {
      vTaskDelay(pdMS_TO_TICKS(10));
      zeroRead++;
    }
    if (_playState == PlayState::REQUEST_STOP) {
      break;
    }
  }
  if (headerRead != 44) {
    Serial.println("Failed to read wav header");
    return;
  }

  Serial.printf("WAV: %u Hz, %u channels, %u bits\n", header.sampleRate, header.numChannels, header.bitsPerSample);

  updateI2SConfig(header.sampleRate, header.numChannels);

  bytesToPlay -= headerRead;

  while (_playState != PlayState::STOPPED && bytesToPlay > 0 && zeroRead < maxZeroRead) {

    if (_playState == PlayState::REQUEST_STOP) {
      if (bytesToPlay > RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle)) {
        bytesToPlay = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
      }
      if (bytesToPlay > MAX_FADE) {
        bytesToPlay = MAX_FADE;
      }
      setPlaying(PlayState::STOPPING);
    }

    uint8_t* bufFreeBlockStartPointer = _buf + _bufUsed;

    size_t maxBytesToRead = bytesToPlay;
    if (maxBytesToRead > BUF_SIZE - _bufUsed) {
      maxBytesToRead = BUF_SIZE - _bufUsed;
    }

    size_t br = readRingBuffer(maxBytesToRead, bufFreeBlockStartPointer);

    _bufUsed += br;

    uint16_t frameSize = (header.bitsPerSample / 8) * header.numChannels;
    size_t bytesToProcess = (_bufUsed / frameSize) * frameSize;

    // vTaskDelay(pdMS_TO_TICKS(300));

    if (bytesToProcess > 0) {
      processSamples(bytesToProcess, bytesToPlay, bytesPlayed, header);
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

  if (bytesRead % 2) {
    Serial.printf("Received odd number of bytes from ringbuffer: %i ring buffer available: %i\n", bytesRead, ringBufferAvailable);
    // TODO store odd read errors in variable and send in mqtt state
    setPlaying(PlayState::STOPPED);
    setDownloadState(DownloadState::STOPPED);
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
  uint32_t correctedMaxFade = MAX_FADE * wavHeader.numChannels;
  uint32_t fadeCount = correctedMaxFade;

  if (bytesPlayed <= (int)correctedMaxFade) {
    fadeCount = bytesPlayed;
    fadeIn = true;
    // Serial.printf("Fade in from %i bytes\n", fadeCount);
  } else if (bytesLeftToPlay <= (int)correctedMaxFade) {
    fadeCount = bytesLeftToPlay;
    fadeOut = true;
    // Serial.printf("Fade out from %i bytes\n", fadeCount);
  }

  // shiftAmount == log(2, MAX_FADE * wavHeader.numChannels)
  uint8_t shiftAmount = 13 + wavHeader.numChannels;
  for (size_t i = 0; i < br / 2; i++) {
    if (fadeIn || fadeOut) {
      s[i] = ((int32_t)scaleSample(s[i], _volume) * fadeCount) >> shiftAmount;
      if (i % wavHeader.numChannels == 0) {
        if (fadeIn) {
          if (fadeCount + 2 * wavHeader.numChannels <= correctedMaxFade) {
            fadeCount = fadeCount + 2 * wavHeader.numChannels;
          } else {
            fadeCount = correctedMaxFade;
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
      s[i] = scaleSample(s[i], _volume);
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

const char* StandardAudioModule::getDownloadStateName(DownloadState state) {
  switch (state) {
  case DownloadState::REQUEST_DOWNLOAD:
    return "REQUEST_DOWNLOAD";
  case DownloadState::PREPARE:
    return "PREPARE";
  case DownloadState::DOWNLOADING:
    return "DOWNLOADING";
  case DownloadState::REQUEST_STOP:
    return "REQUEST_STOP";
  case DownloadState::STOPPING:
    return "STOPPING";
  case DownloadState::STOPPED:
    return "STOPPED";
  default:
    return "UNKNOWN";
  }
}

const char* StandardAudioModule::getPlayStateName(PlayState state) {
  switch (state) {
  case PlayState::REQUEST_PLAYING:
    return "REQUEST_PLAYING";
  case PlayState::PREPARE:
    return "PREPARE";
  case PlayState::PLAYING:
    return "PLAYING";
  case PlayState::REQUEST_STOP:
    return "REQUEST_STOP";
  case PlayState::STOPPING:
    return "STOPPING";
  case PlayState::STOPPED:
    return "STOPPED";
  default:
    return "UNKNOWN";
  }
}
