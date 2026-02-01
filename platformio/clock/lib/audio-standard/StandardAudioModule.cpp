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
  return (int32_t)s * volumeLUT[volume] / 65535;
}

StandardAudioModule::StandardAudioModule(const StandardAudioConfig& config) : _config(config), _playing(false), _volume(1) {
  _buf = (uint8_t*)calloc(1, BUF_SIZE);
}

void StandardAudioModule::setup() {
  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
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
  i2s_channel_enable(_txChan);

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

  SPIFFS.begin();
}

void StandardAudioModule::audioTask(void* arg) {
  StandardAudioModule* self = (StandardAudioModule*)arg;

  File f;
  size_t br, bw;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (_pathBuf[0] == '\0') {
      continue;
    }

    self->_playing = true;
    digitalWrite(self->_config.sdPin, HIGH);

    f = SPIFFS.open(self->_pathBuf, "r");
    if (!f) {
      self->_playing = false;
      digitalWrite(self->_config.sdPin, LOW);
      continue;
    }

    f.seek(44, SeekSet);

    while (self->_playing && (br = f.read(self->_buf, self->BUF_SIZE)) > 0) {
      int16_t* s = (int16_t*)self->_buf;
      for (int i = 0; i < br / 2; i++) {
        s[i] = scaleSample(s[i], self->_volume);
      }

      i2s_channel_write(self->_txChan, self->_buf, br, &bw, portMAX_DELAY);
    }

    f.close();
    self->_playing = false;
    digitalWrite(self->_config.sdPin, LOW);
  }
}

void StandardAudioModule::playFile(const char* path) {
  if (_playing || path == nullptr) {
    return;
  }
  strncpy(_pathBuf, path, PATH_MAX_LEN - 1);
  _pathBuf[PATH_MAX_LEN - 1] = '\0';

  xTaskNotifyGive(_audioTaskHandle);
}

void StandardAudioModule::pause() {
  _playing = !_playing;
}

void StandardAudioModule::stop() {
  _playing = false;
}

void StandardAudioModule::increaseVolume() {
  if (_volume < MAX_VOLUME) {
    _volume = _volume + 1;
  }
  Serial.printf("Volume: %d\n", _volume);
}

void StandardAudioModule::decreaseVolume() {
  if (_volume > 0) {
    _volume = _volume - 1;
  }
  Serial.printf("Volume: %d\n", _volume);
}
