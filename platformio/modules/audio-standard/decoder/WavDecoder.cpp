#include "WavDecoder.h"

#include <string.h>

void WavDecoder::begin(size_t totalBytes) {
  _headerParsed = false;
  _headerValid = false;
  _format = AudioInfo{};
  _blockAlign = 0;
  _totalBytes = totalBytes;

  _processBytes = 0;
  _skipBytes = 0;
  _chunkSize = 0;
  _fmtChunk = false;
  _dataChunk = false;
  _unknownChunk = false;
  _chunkHeader = true;
  _chunkBody = false;
}

DecodeResult WavDecoder::decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
  DecodeResult result;
  if (!in || inSize == 0) {
    result.format = _format;
    return result;
  }

  if (!_headerValid) {
    if (inSize < 12) {
      result.format = _format;
      return result;
    }
    if (memcmp(in, "RIFF", 4) != 0 || memcmp(in + 8, "WAVE", 4) != 0) {
      result.format = _format;
      result.error = true;
      return result;
    }
    result.consumed = 12;
    _headerValid = true;
  }

  while (true) {
    if (_chunkHeader) {
      if (inSize - result.consumed < 8) {
        break;
      }
      char chunkName[4];
      memcpy(chunkName, in + result.consumed, 4);
      memcpy(&_chunkSize, in + result.consumed + 4, 4);

      result.consumed += 8;

      if (memcmp(chunkName, "fmt ", 4) == 0) {
        if (_chunkSize < 16) {
          result.error = true;
          break;
        }
        _fmtChunk = true;
        _unknownChunk = false;
        _dataChunk = false;
        _processBytes = 16;
        _skipBytes = _chunkSize - 16 + (_chunkSize & 1);
      } else if (memcmp(chunkName, "data", 4) == 0) {
        if (!_headerParsed) {
          result.error = true;
          break;
        }
        _fmtChunk = false;
        _unknownChunk = false;
        _dataChunk = true;
        size_t roundedBytes = (_blockAlign > 0) ? (_chunkSize / _blockAlign) * _blockAlign : _chunkSize;
        _processBytes = roundedBytes;
        _skipBytes = _chunkSize - roundedBytes + (_chunkSize & 1);
      } else {
        _fmtChunk = false;
        _unknownChunk = true;
        _dataChunk = false;
        _processBytes = 0;
        _skipBytes = _chunkSize + (_chunkSize & 1);
      }

      _chunkHeader = false;
      _chunkBody = true;
    } else if (_chunkBody) {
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
        _chunkHeader = true;
        _chunkBody = false;
        continue;
      }
      if (_fmtChunk) {
        if (_headerParsed) {
          // result.error = true;
          break;
        }
        if (inSize - result.consumed < 16) {
          break;
        }

        uint16_t audioFormat;   // 1 = PCM
        uint16_t numChannels;   // 1 = Mono, 2 = Stereo
        uint32_t sampleRate;    // e.g., 44100
        uint32_t byteRate;      // sampleRate * numChannels * bitsPerSample/8
        uint16_t blockAlign;    // numChannels * bitsPerSample / 8
        uint16_t bitsPerSample; // 16

        memcpy(&audioFormat, in + result.consumed, 2);
        memcpy(&numChannels, in + result.consumed + 2, 2);
        memcpy(&sampleRate, in + result.consumed + 4, 4);
        memcpy(&byteRate, in + result.consumed + 8, 4);
        memcpy(&blockAlign, in + result.consumed + 12, 2);
        memcpy(&bitsPerSample, in + result.consumed + 14, 2);

        result.consumed += 16;

        _format.sampleRate = sampleRate;
        _format.channels = static_cast<uint8_t>(numChannels);

        _blockAlign = blockAlign;
        if (_blockAlign == 0) {
          uint16_t bits = bitsPerSample > 0 ? bitsPerSample : 16;
          uint16_t ch = numChannels > 0 ? numChannels : 2;
          _blockAlign = ch * (bits / 8);
          if (_blockAlign == 0) {
            _blockAlign = 4;
          }
        }

        _format.byteRate = byteRate != 0 ? byteRate : sampleRate * _blockAlign;

        _processBytes -= 16;

        _headerParsed = true;
      } else if (_dataChunk) {
        if (!_headerParsed) {
          result.error = true;
          break;
        }
        if (!pcmOut || pcmMaxSize == 0) {
          break;
        }

        // 2. Decode / copy PCM audio samples aligned to frame boundaries
        const uint8_t* pcmIn = in + result.consumed;
        size_t pcmInSize = inSize - result.consumed;

        size_t maxToProcess = (pcmInSize < pcmMaxSize) ? pcmInSize : pcmMaxSize;
        maxToProcess = _processBytes < maxToProcess ? _processBytes : maxToProcess;
        size_t bytesToProcess = (_blockAlign > 0) ? (maxToProcess / _blockAlign) * _blockAlign : maxToProcess;

        if (bytesToProcess > 0) {
          memcpy(pcmOut, pcmIn, bytesToProcess);
          result.consumed += bytesToProcess;
          result.pcmBytes += bytesToProcess;
          _processBytes -= bytesToProcess;
        }
        break;
      }
    }
  }
  result.format = _format;
  return result;
}
