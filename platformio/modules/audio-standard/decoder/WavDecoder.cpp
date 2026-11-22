#include "WavDecoder.h"

#include <string.h>

void WavDecoder::begin(size_t totalBytes) {
  _headerBytesRead = 0;
  _headerParsed = false;
  _headerValid = false;
  _format = AudioInfo{};
  _blockAlign = 0;
  _totalBytes = totalBytes;

  _needBytes = 0;
  _chunkSize = 0;
  _riffChunk = false;
  _fmtChunk = false;
  _dataChunk = false;
  _unknownChunk = false;
  _chunkHeader = true;
  _chunkBody = false;
  _padding = false;
}

DecodeResult WavDecoder::decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
  DecodeResult result;
  if (!in || inSize == 0) {
    result.format = _format;
    return result;
  }

  while (true) {
    if (_chunkHeader) {
      if (inSize - result.consumed < 8) {
        result.format = _format;
        return result;
      }
      char chunkName[4];
      memcpy(chunkName, in + result.consumed, 4);
      memcpy(&_chunkSize, in + result.consumed + 4, 4);

      result.consumed += 8;

      if (memcmp(chunkName, "RIFF", 4) == 0) {
        _riffChunk = true;
        _fmtChunk = false;
        _unknownChunk = false;
        _dataChunk = false;
        _needBytes = 4;
        _padding = 0;
      } else if (memcmp(chunkName, "fmt ", 4) == 0) {
        _riffChunk = false;
        _fmtChunk = true;
        _unknownChunk = false;
        _dataChunk = false;
        _needBytes = _chunkSize;
        _padding = _chunkSize & 1;
      } else if (memcmp(chunkName, "data", 4) == 0) {
        _riffChunk = false;
        _fmtChunk = false;
        _unknownChunk = false;
        _dataChunk = true;
        _needBytes = _chunkSize;
        _padding = _chunkSize & 1;
      } else {
        _riffChunk = false;
        _fmtChunk = false;
        _unknownChunk = true;
        _dataChunk = false;
        _needBytes = _chunkSize;
        _padding = _chunkSize & 1;
      }

      _chunkHeader = false;
      _chunkBody = true;
    } else if (_chunkBody) {
      if (_riffChunk) {
        if (inSize - result.consumed < 4) {
          result.format = _format;
          return result;
        }
        char wave[4];
        memcpy(wave, in + result.consumed, 4);
        result.consumed += 4;
        _needBytes -= 4;
        _chunkHeader = true;
        _chunkBody = false;
        if (memcmp(wave, "WAVE", 4) == 0) {
          _headerValid = true;
        } else {
          result.format = _format;
          result.error = true;
          return result;
        }
      } else if (_fmtChunk) {
        if (!_headerValid || _chunkSize < 16) {
          result.format = _format;
          result.error = true;
          return result;
        }
        if (result.consumed == inSize) {
          result.format = _format;
          return result;
        }

        if (!_headerParsed) {
          if (inSize - result.consumed < 16) {
            result.format = _format;
            return result;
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

          _needBytes -= 16;

          _headerParsed = true;

          if (_needBytes == 0) {
            if (_padding == 1 && inSize - result.consumed > 0) {
              result.consumed++;
              _chunkHeader = true;
              _chunkBody = false;
            } else if (_padding != 1) {
              _chunkHeader = true;
              _chunkBody = false;
            }
          }
        } else if (_needBytes == 0) {
            if (_padding == 1 && inSize - result.consumed > 0) {
              result.consumed++;
              _chunkHeader = true;
              _chunkBody = false;
            } else if (_padding != 1) {
              _chunkHeader = true;
              _chunkBody = false;
            }
        } else {
          uint32_t skipBytes = inSize - result.consumed < _needBytes ? inSize - result.consumed : _needBytes;
          result.consumed += skipBytes;
          _needBytes -= skipBytes;
          if (_needBytes == 0) {
            if (_padding == 1 && inSize - result.consumed > 0) {
              result.consumed++;
              _chunkHeader = true;
              _chunkBody = false;
            } else if (_padding != 1) {
              _chunkHeader = true;
              _chunkBody = false;
            }
          }
        }
      } else if (_dataChunk) {
        if (!_headerParsed) {
          result.format = _format;
          result.error = true;
          return result;
        }

        if (!pcmOut || pcmMaxSize == 0 || result.consumed == inSize) {
          result.format = _format;
          return result;
        }

        // 2. Decode / copy PCM audio samples aligned to frame boundaries
        const uint8_t* pcmIn = in + result.consumed;
        size_t pcmInSize = inSize - result.consumed;

        size_t maxToProcess = (pcmInSize < pcmMaxSize) ? pcmInSize : pcmMaxSize;
        maxToProcess = _needBytes < maxToProcess ? _needBytes : maxToProcess;
        size_t bytesToProcess = (_blockAlign > 0) ? (maxToProcess / _blockAlign) * _blockAlign : maxToProcess;

        if (bytesToProcess > 0) {
          memcpy(pcmOut, pcmIn, bytesToProcess);
          result.consumed += bytesToProcess;
          result.pcmBytes += bytesToProcess;
          _needBytes -= bytesToProcess;
        }

        if (_needBytes < _blockAlign) {
          size_t skip = inSize - result.consumed < _needBytes ? inSize - result.consumed : _needBytes;
          result.consumed += skip;
          _needBytes -= skip;
        }

        if (_needBytes == 0) {
          if (_padding == 1 && inSize - result.consumed > 0) {
            result.consumed++;
            _chunkHeader = true;
            _chunkBody = false;
          } else if (_padding != 1) {
            _chunkHeader = true;
            _chunkBody = false;
          }
        }
        result.format = _format;
        return result;
      } else if (_unknownChunk) {
        if (!_headerValid) {
          result.format = _format;
          result.error = true;
          return result;
        }
        if (result.consumed == inSize) {
          result.format = _format;
          return result;
        }
        if (_needBytes > 0) {
          uint32_t skipBytes = inSize - result.consumed < _needBytes ? inSize - result.consumed : _needBytes;
          result.consumed += skipBytes;
          _needBytes -= skipBytes;
        }
        if (_needBytes == 0) {
          if (_padding == 1 && inSize - result.consumed > 0) {
            result.consumed++;
            _chunkHeader = true;
            _chunkBody = false;
          } else if (_padding != 1) {
            _chunkHeader = true;
            _chunkBody = false;
          }
        }
      }
    }
  }
}
