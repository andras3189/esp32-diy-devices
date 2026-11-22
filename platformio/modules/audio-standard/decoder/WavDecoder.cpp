#include "WavDecoder.h"

#include <string.h>

void WavDecoder::begin(size_t totalBytes) {
  _headerParsed = false;
  _isFloat = false;
  _format = AudioInfo{};
  _blockAlign = 0;
  _outBlockAlign = 0;
  _totalBytes = totalBytes;

  _processBytes = 0;
  _skipBytes = 0;
  _chunkSize = 0;
  _state = WavDecoderState::START;
}

DecodeResult WavDecoder::decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
  DecodeResult result;
  if (!in || inSize == 0) {
    result.format = _format;
    return result;
  }

  if (_state == WavDecoderState::INVALID) {
    result.format = _format;
    setError(result);
    return result;
  }

  if (_state == WavDecoderState::START) {
    if (inSize < 12) {
      result.format = _format;
      return result;
    }
    if (memcmp(in, "RIFF", 4) != 0 || memcmp(in + 8, "WAVE", 4) != 0) {
      result.format = _format;
      setError(result);
      return result;
    }
    result.consumed = 12;
    _state = WavDecoderState::HEADER_NEXT;
  }

  while (true) {
    if (_state == WavDecoderState::HEADER_NEXT) {
      if (inSize - result.consumed < 8) {
        break;
      }
      char chunkName[4];
      memcpy(chunkName, in + result.consumed, 4);
      memcpy(&_chunkSize, in + result.consumed + 4, 4);

      result.consumed += 8;

      if (memcmp(chunkName, "fmt ", 4) == 0) {
        if (_chunkSize < 16 || _headerParsed) {
          setError(result);
          break;
        }
        _state = WavDecoderState::FMT_CHUNK;
        _processBytes = 16;
        _skipBytes = _chunkSize - 16 + (_chunkSize & 1);
      } else if (memcmp(chunkName, "data", 4) == 0) {
        if (!_headerParsed) {
          setError(result);
          break;
        }
        _state = WavDecoderState::DATA_CHUNK;
        size_t roundedBytes = (_blockAlign > 0) ? (_chunkSize / _blockAlign) * _blockAlign : _chunkSize;
        _processBytes = roundedBytes;
        _skipBytes = _chunkSize - roundedBytes + (_chunkSize & 1);
      } else {
        _state = WavDecoderState::UNKNOWN_CHUNK;
        _processBytes = 0;
        _skipBytes = _chunkSize + (_chunkSize & 1);
      }
    } else if (WavDecoderStateUtil::isBody(_state)) {
      if (result.consumed == inSize) {
        break;
      }
      if (_processBytes == 0 && _skipBytes > 0) {
        uint32_t skipBytes = inSize - result.consumed < _skipBytes ? inSize - result.consumed : _skipBytes;
        result.consumed += skipBytes;
        _skipBytes -= skipBytes;
        continue;
      }
      if (_processBytes == 0 && _skipBytes == 0) {
        _state = WavDecoderState::HEADER_NEXT;
        continue;
      }
      if (_state == WavDecoderState::FMT_CHUNK) {
        if (inSize - result.consumed < 16) {
          break;
        }

        if (!parseHeader(in + result.consumed)) {
          setError(result);
          break;
        }

        result.consumed += 16;
        _processBytes -= 16;

        _headerParsed = true;
      } else if (_state == WavDecoderState::DATA_CHUNK) {
        if (!pcmOut || pcmMaxSize == 0) {
          break;
        }

        decodeDataChunk(in, inSize, pcmOut, pcmMaxSize, result);
        break;
      }
    } else {
      // state invalid
      break;
    }
  }
  result.format = _format;
  return result;
}

bool WavDecoder::parseHeader(const uint8_t* in) {
  uint16_t audioFormat;   // 1 = PCM
  uint16_t numChannels;   // 1 = Mono, 2 = Stereo
  uint32_t sampleRate;    // e.g., 44100
  uint32_t byteRate;      // sampleRate * numChannels * bitsPerSample/8
  uint16_t blockAlign;    // numChannels * bitsPerSample / 8
  uint16_t bitsPerSample; // 8, 16, 24, 32

  memcpy(&audioFormat, in, 2);
  memcpy(&numChannels, in + 2, 2);
  memcpy(&sampleRate, in + 4, 4);
  memcpy(&byteRate, in + 8, 4);
  memcpy(&blockAlign, in + 12, 2);
  memcpy(&bitsPerSample, in + 14, 2);

  bool validPcm = (audioFormat == 1) &&
                  (bitsPerSample == 8 || bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32);
  bool validFloat = (audioFormat == 3) && (bitsPerSample == 32);
  if ((!validPcm && !validFloat) || (numChannels != 1 && numChannels != 2) || sampleRate == 0) {
    return false;
  }

  _isFloat = validFloat;
  _format.sampleRate = sampleRate;
  _format.channels = static_cast<uint8_t>(numChannels);

  _blockAlign = blockAlign;
  if (_blockAlign == 0) {
    _blockAlign = numChannels * (bitsPerSample / 8);
  }

  _format.byteRate = byteRate != 0 ? byteRate : sampleRate * _blockAlign;
  _format.bitsPerSample = static_cast<uint8_t>(bitsPerSample);

  _outBlockAlign = numChannels * 2; // output is 16-bit pcm
  return true;
}

void WavDecoder::decodeDataChunk(
    const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize, DecodeResult& result) {

  // Decode / copy PCM audio samples aligned to frame boundaries
  const uint8_t* pcmIn = in + result.consumed;
  size_t pcmInSize = inSize - result.consumed;

  size_t maxInBytes = _processBytes < pcmInSize ? _processBytes : pcmInSize;
  size_t inFrames = (_blockAlign > 0) ? maxInBytes / _blockAlign : maxInBytes;
  size_t outFrames = (_outBlockAlign > 0) ? pcmMaxSize / _outBlockAlign : pcmMaxSize;
  size_t maxFrames = inFrames < outFrames ? inFrames : outFrames;

  size_t bytesToProcess = maxFrames * _blockAlign;
  size_t totalSamples = maxFrames * _format.channels;

  int16_t* outSamples = reinterpret_cast<int16_t*>(pcmOut); // used for 8, 24, 32 bit width

  if (bytesToProcess > 0) {

    if (_format.bitsPerSample == 8) {
      for (size_t i = 0; i < totalSamples; i++) {
        outSamples[i] = static_cast<int16_t>((static_cast<int>(pcmIn[i]) - 128) << 8);
      }
    }
    if (_format.bitsPerSample == 16) {
      memcpy(pcmOut, pcmIn, bytesToProcess);
    }
    if (_format.bitsPerSample == 24) {
      for (size_t i = 0; i < totalSamples; i++) {
        memcpy(&outSamples[i], pcmIn + i * 3 + 1, 2);
      }
    }
    if (_format.bitsPerSample == 32) {
      if (_isFloat) {
        for (size_t i = 0; i < totalSamples; i++) {
          float sampleFloat;
          memcpy(&sampleFloat, pcmIn + i * 4, 4);
          if (sampleFloat >= 1.0f) {
            outSamples[i] = 32767;
          } else if (sampleFloat <= -1.0f) {
            outSamples[i] = -32768;
          } else if (sampleFloat > -1.0f && sampleFloat < 1.0f) {
            outSamples[i] = static_cast<int16_t>(sampleFloat * 32767.0f);
          } else {
            outSamples[i] = 0;
          }
        }
      } else {
        for (size_t i = 0; i < totalSamples; i++) {
          memcpy(&outSamples[i], pcmIn + i * 4 + 2, 2);
        }
      }
    }

    result.consumed += bytesToProcess;
    result.pcmBytes += maxFrames * _outBlockAlign;
    _processBytes -= bytesToProcess;
  }
}

void WavDecoder::setError(DecodeResult& result) {
  result.error = true;
  _state = WavDecoderState::INVALID;
}
