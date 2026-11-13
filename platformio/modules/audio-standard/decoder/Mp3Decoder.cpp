#include "Mp3Decoder.h"

void Mp3Decoder::begin(size_t totalBytes) {
  mp3dec_init(&_mp3dec);
  _format = AudioInfo{};
  _totalBytes = totalBytes;
}

DecodeResult Mp3Decoder::decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
  DecodeResult result;
  if (!in || inSize == 0 || !pcmOut) {
    result.format = _format;
    return result;
  }

  if (pcmMaxSize < MAX_PCM_BYTES_PER_FRAME) {
    result.format = _format;
    result.error = true;
    return result;
  }

  mp3dec_frame_info_t info = {};
  int samples = mp3dec_decode_frame(&_mp3dec, in, static_cast<int>(inSize), reinterpret_cast<mp3d_sample_t*>(pcmOut), &info);

  result.consumed = static_cast<size_t>(info.frame_bytes);

  if (samples > 0) {
    _format.sampleRate = static_cast<uint32_t>(info.hz);
    _format.channels = static_cast<uint8_t>(info.channels);
    // bitrate of the latest frame (for VBR streams this is only an estimate)
    _format.byteRate = static_cast<uint32_t>(info.bitrate_kbps) * 1000 / 8;
    result.pcmBytes = static_cast<size_t>(samples) * info.channels * sizeof(mp3d_sample_t);
  }

  result.format = _format;
  return result;
}
