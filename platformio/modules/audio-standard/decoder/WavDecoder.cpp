#include "WavDecoder.h"

#include <string.h>

void WavDecoder::begin(size_t totalBytes) {
  _headerBytesRead = 0;
  _headerParsed = false;
  _headerValid = false;
  _format = AudioInfo{};
  _blockAlign = 0;
  _totalBytes = totalBytes;
  memset(&_header, 0, sizeof(_header));
}

DecodeResult WavDecoder::decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
  DecodeResult result;
  if (!in || inSize == 0) {
    result.format = _format;
    return result;
  }

  // 1. Process WAV header if not yet fully read
  if (_headerBytesRead < WAV_HEADER_SIZE) {
    size_t needed = WAV_HEADER_SIZE - _headerBytesRead;
    size_t toCopy = (inSize < needed) ? inSize : needed;

    memcpy(reinterpret_cast<uint8_t*>(&_header) + _headerBytesRead, in, toCopy);
    _headerBytesRead += toCopy;
    result.consumed += toCopy;

    if (_headerBytesRead == WAV_HEADER_SIZE) {
      parseHeader();
    } else {
      // Full header not yet available
      result.format = _format;
      return result;
    }
  }

  // If header parsing failed, we cannot decode PCM data
  if (!_headerValid) {
    result.format = _format;
    result.error = true;
    return result;
  }

  // 2. Decode / copy PCM audio samples aligned to frame boundaries
  if (pcmOut && pcmMaxSize > 0 && result.consumed < inSize) {
    const uint8_t* pcmIn = in + result.consumed;
    size_t pcmInSize = inSize - result.consumed;

    size_t maxToProcess = (pcmInSize < pcmMaxSize) ? pcmInSize : pcmMaxSize;
    size_t bytesToProcess = (_blockAlign > 0) ? (maxToProcess / _blockAlign) * _blockAlign : maxToProcess;

    if (bytesToProcess > 0) {
      memcpy(pcmOut, pcmIn, bytesToProcess);
      result.consumed += bytesToProcess;
      result.pcmBytes += bytesToProcess;
    }
  }

  result.format = _format;
  return result;
}

void WavDecoder::parseHeader() {
  _headerParsed = true;

  // Validate RIFF / WAVE signature
  if (memcmp(_header.chunkId, "RIFF", 4) != 0 ||
      memcmp(_header.format, "WAVE", 4) != 0) {
    _headerValid = false;
    return;
  }

  _headerValid = true;
  _format.sampleRate = _header.sampleRate;
  _format.channels = static_cast<uint8_t>(_header.numChannels);

  _blockAlign = _header.blockAlign;
  if (_blockAlign == 0) {
    uint16_t bits = _header.bitsPerSample > 0 ? _header.bitsPerSample : 16;
    uint16_t ch = _header.numChannels > 0 ? _header.numChannels : 2;
    _blockAlign = ch * (bits / 8);
    if (_blockAlign == 0) {
      _blockAlign = 4;
    }
  }

  _format.byteRate = _header.byteRate != 0 ? _header.byteRate : _header.sampleRate * _blockAlign;
}
