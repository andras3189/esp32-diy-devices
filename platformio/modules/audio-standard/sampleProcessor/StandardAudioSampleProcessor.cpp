#include "sampleProcessor/StandardAudioSampleProcessor.h"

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

StandardAudioSampleProcessor::StandardAudioSampleProcessor(size_t maxFade) {
  setMaxFade(maxFade);
}

void StandardAudioSampleProcessor::setMaxFade(size_t maxFade) {
  _maxFade = maxFade;
  _shiftAmount = 0;
  for (size_t v = _maxFade; v > 1; v >>= 1) {
    _shiftAmount++;
  }
}

void StandardAudioSampleProcessor::processSamples(
    uint8_t* inBuf,
    size_t br,
    int bytesLeftToPlay,
    int bytesPlayed,
    uint8_t volume,
    uint8_t channels) {
  int16_t* s = (int16_t*)inBuf;

  bool fadeIn = false;
  bool fadeOut = false;
  uint32_t fadeCount = _maxFade;

  if (bytesLeftToPlay != -1 && bytesLeftToPlay <= (int)_maxFade) {
    fadeCount = bytesLeftToPlay;
    fadeOut = true;
  } else if (bytesPlayed <= (int)_maxFade) {
    fadeCount = bytesPlayed;
    fadeIn = true;
  }

  for (size_t i = 0; i < br / 2; i++) {
    if (fadeIn || fadeOut) {
      s[i] = ((int32_t)scaleSample(s[i], volume) * fadeCount) >> _shiftAmount;
      if ((i + 1) % channels == 0) {
        if (fadeIn) {
          if (fadeCount + 2 * channels <= _maxFade) {
            fadeCount = fadeCount + 2 * channels;
          } else {
            fadeCount = _maxFade;
          }
        } else if (fadeOut) {
          if (fadeCount >= 2 * channels) {
            fadeCount = fadeCount - 2 * channels;
          } else {
            fadeCount = 0;
          }
        }
      }
    } else {
      s[i] = scaleSample(s[i], volume);
    }
  }
}
