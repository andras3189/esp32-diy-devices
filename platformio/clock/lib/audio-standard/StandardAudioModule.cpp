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
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(22050),                                              // TODO rate to config
      .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO), // TODO bit width to config
      .gpio_cfg = {
          .mclk = I2S_GPIO_UNUSED,
          .bclk = (gpio_num_t)_config.bclkPin,
          .ws = (gpio_num_t)_config.lrcPin,
          .dout = (gpio_num_t)_config.doutPin,
          .din = I2S_GPIO_UNUSED}};

  i2s_channel_init_std_mode(_txChan, &std_cfg);
  // i2s_channel_enable(_txChan);

  xTaskCreatePinnedToCore(
      [](void* arg) { ((StandardAudioModule*)arg)->audioTask(arg); },
      "audioTask",
      4096,
      this,
      5,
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

void StandardAudioModule::audioTask(void* arg) {
  StandardAudioModule* self = (StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (_pathBuf[0] == '\0') {
      self->_playSource = PlaySource::EMPTY;
      continue;
    }

    setPlaying(PlayState::PLAYING);
    size_t bw;
    i2s_channel_enable(_txChan);
    vTaskDelay(pdMS_TO_TICKS(10));
    digitalWrite(_config.sdPin, HIGH);
    for (int i = 0; i < 3; i++) {
      i2s_channel_write(_txChan, _zeroBuf, BUF_SIZE, &bw, portMAX_DELAY);
    }

    switch (self->_playSource) {
    case PlaySource::FILE:
      self->playFromFile();
      break;
    case PlaySource::HOST:
      self->playFromHost();
      break;
    case PlaySource::EMPTY:
      break;
    }

    for (int i = 0; i < 3; i++) {
      i2s_channel_write(self->_txChan, self->_zeroBuf, self->BUF_SIZE, &bw, portMAX_DELAY);
    }

    digitalWrite(_config.sdPin, LOW);
    vTaskDelay(pdMS_TO_TICKS(50));
    i2s_channel_disable(_txChan);

    self->_playSource = PlaySource::EMPTY;
    setPlaying(PlayState::STOPPED);
  }
}

void StandardAudioModule::playFile(const char* path) {
  if (_playState != PlayState::STOPPED || path == nullptr) {
    return;
  }
  strncpy(_pathBuf, path, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  _playSource = PlaySource::FILE;
  xTaskNotifyGive(_audioTaskHandle);
}

void StandardAudioModule::playHost(const char* url) {
  if (_playState != PlayState::STOPPED || url == nullptr) {
    return;
  }
  strncpy(_pathBuf, url, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  _playSource = PlaySource::HOST;
  xTaskNotifyGive(_audioTaskHandle);
}

void StandardAudioModule::pause() {
  // no pause implenetation
}

void StandardAudioModule::stop() {
  if (_playState == PlayState::PLAYING) {
    setPlaying(PlayState::REQUEST_STOP);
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
  _playState = playState;
  if (_eventListener && changed) {
    _eventListener->onPlayingChanged(_playState != PlayState::STOPPED);
  }
}

void StandardAudioModule::playFromFile() {
  File f;
  size_t br, bw;

  f = SPIFFS.open(_pathBuf, "r");
  if (!f) {
    return;
  }

  int bytesToPlay = f.size() - 44;
  int bytesPlayed = 0;
  int bytesToRead;

  f.seek(44, SeekSet);

  Serial.printf("File size: %i\n", bytesToPlay + 44);

  while (_playState != PlayState::STOPPED && bytesToPlay > 0) {

    if (_playState == PlayState::REQUEST_STOP && bytesToPlay > MAX_FADE) {
      bytesToPlay = MAX_FADE;
      setPlaying(PlayState::STOPPING);
    }

    bytesToRead = BUF_SIZE;
    if (bytesToRead > bytesToPlay) {
      bytesToRead = bytesToPlay;
    }
    br = f.read(_buf, bytesToRead);
    processSamples(br, bytesToPlay, bytesPlayed);

    i2s_channel_write(_txChan, _buf, br, &bw, portMAX_DELAY);
    bytesToPlay = bytesToPlay - br;
    bytesPlayed = bytesPlayed + br;
  }

  f.close();
}

void StandardAudioModule::playFromHost() {
  size_t targetSize;

  HTTPClient http;
  WiFiClient* stream = nullptr;
  int bytesToPlay = 0;
  int bytesPlayed = 0;
  int maxZeroRead = 100;
  int zeroRead = 0;

  if (!openHttp(http, stream, bytesToPlay)) {
    return;
  }

  if (!skipWavHeader(stream, bytesToPlay)) {
    return;
  }

  drainRingBuffer();

  while (_playState != PlayState::STOPPED && http.connected() && (bytesToPlay > 0 || bytesToPlay == -1) && zeroRead < maxZeroRead) {

    if (_playState == PlayState::REQUEST_STOP && bytesToPlay > MAX_FADE) {
      bytesToPlay = MAX_FADE;
      setPlaying(PlayState::STOPPING);
    }
    readStreamChunk(stream);
    size_t br = readRingBuffer(zeroRead, bytesToPlay);

    // vTaskDelay(pdMS_TO_TICKS(300));

    if (br > 0) {
      processSamples(br, bytesToPlay, bytesPlayed);
      _targetBuf = _buf;
      targetSize = br;
    } else {
      _targetBuf = _zeroBuf;
      targetSize = BUF_SIZE;
    }

    bool success = writeI2S(_targetBuf, targetSize);
    if (!success) {
      break;
    }

    bytesToPlay -= br;
    bytesPlayed += br;
  }

  http.end();
  drainRingBuffer();
}

bool StandardAudioModule::openHttp(HTTPClient& http, WiFiClient*& stream, int& len) {
  if (!http.begin(_pathBuf))
    return false;

  if (http.GET() != HTTP_CODE_OK) {
    http.end();
    return false;
  }

  len = http.getSize();
  stream = http.getStreamPtr();
  if (!stream) {
    http.end();
    return false;
  }
  Serial.printf("http stream size = %i\n", len);
  return true;
}

bool StandardAudioModule::skipWavHeader(WiFiClient* stream, int& len) {
  uint8_t header[44];
  if (stream->readBytes(header, 44) != 44) {
    Serial.println("Failed to read wav header");
    return false;
  }
  len -= 44;
  return true;
}

size_t StandardAudioModule::readStreamChunk(WiFiClient* stream) {
  size_t ringBufferFreeSize = xRingbufferGetCurFreeSize(_buf_handle);
  int streamAvailable = stream->available();
  int available = streamAvailable;
  if (available > IN_BUF_SIZE) {
    available = IN_BUF_SIZE;
  }
  if (available > ringBufferFreeSize) {
    available = ringBufferFreeSize;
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

  UBaseType_t res = xRingbufferSend(_buf_handle, _inBuf, bytesRead, pdMS_TO_TICKS(100));
  if (res != pdTRUE) {
    Serial.printf("Failed to send item to ring buffer\n");
  }

#if DEBUG_RING_BUFFER == 1
  Serial.printf("HTTP: Received %i bytes. Requested: %i. Available: %i\n", bytesRead, available, streamAvailable);
#endif
  return (size_t)bytesRead;
}

size_t StandardAudioModule::readRingBuffer(int& zeroRead, int maxBytesToRead) {
  int ringBufferAvailable = RING_BUF_SIZE - xRingbufferGetCurFreeSize(_buf_handle);
  int available = ringBufferAvailable;
  if (available > BUF_SIZE) {
    available = BUF_SIZE;
  }
  if (available > maxBytesToRead) {
    available = maxBytesToRead;
  }
  if (available % 2) {
    available--;
  }

  if (available <= 0) {
    zeroRead++;
    return 0;
  } else {
    zeroRead = 0;
  }

  size_t bytesRead;
  uint8_t* received = (uint8_t*)xRingbufferReceiveUpTo(_buf_handle, &bytesRead, pdMS_TO_TICKS(100), available);

  if (bytesRead <= 0) {
    return 0;
  }

  if (received != NULL) {
    memcpy(_buf, received, bytesRead);
    vRingbufferReturnItem(_buf_handle, (void*)received);
  } else {
    return 0;
  }

#if DEBUG_RING_BUFFER == 1
  Serial.printf("Buffer: Received %i bytes. Requested: %i. Ring buffer available: %i\n", bytesRead, available, ringBufferAvailable);
#endif

  return bytesRead;
}

void StandardAudioModule::processSamples(size_t br, int bytesLeftToPlay, int bytesPlayed) {
  int16_t* s = (int16_t*)_buf;

  bool fadeIn = false;
  bool fadeOut = false;
  uint16_t fadeCount = MAX_FADE;

  if (bytesPlayed <= MAX_FADE) {
    fadeCount = bytesPlayed;
    fadeIn = true;
    // Serial.printf("Fade in from %i bytes\n", fadeCount);
  } else if (bytesLeftToPlay <= MAX_FADE) {
    fadeCount = bytesLeftToPlay;
    fadeOut = true;
    // Serial.printf("Fade out from %i bytes\n", fadeCount);
  }

  for (size_t i = 0; i < br / 2; i++) {
    if (fadeIn || fadeOut) {
      s[i] = ((int32_t)scaleSample(s[i], _volume) * fadeCount) >> 14;
      fadeCount = fadeCount + (fadeIn ? 2 : -2);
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

void StandardAudioModule::drainRingBuffer() {
  unsigned long startMs = millis();
  size_t item_size;
  size_t freeSizeAtStart = xRingbufferGetCurFreeSize(_buf_handle);
  size_t freeSize = xRingbufferGetCurFreeSize(_buf_handle);
  while (freeSize < RING_BUF_SIZE) {
    uint8_t* item = (uint8_t*)xRingbufferReceiveUpTo(_buf_handle, &item_size, pdMS_TO_TICKS(10), IN_BUF_SIZE);
    if (item != NULL) {
      vRingbufferReturnItem(_buf_handle, (void*)item);
    } else {
      Serial.printf("Failed to receive item from ring buffer during drain\n");
    }
    freeSize = xRingbufferGetCurFreeSize(_buf_handle);
  }
  unsigned long endMs = millis();
#if DEBUG_RING_BUFFER == 1
  Serial.printf("Drained %u bytes from ring buffer in %u ms. Final size: %u\n", RING_BUF_SIZE - freeSizeAtStart,
                endMs - startMs, RING_BUF_SIZE - freeSize);
#endif
}
