#pragma once

#include <stdint.h>


struct WavHeader {
    char chunkId[4];       // "RIFF"
    uint32_t chunkSize;
    char format[4];        // "WAVE"
    char subchunk1Id[4];   // "fmt "
    uint32_t subchunk1Size;
    uint16_t audioFormat;  // 1 = PCM
    uint16_t numChannels;  // 1 = Mono, 2 = Stereo
    uint32_t sampleRate;   // e.g., 44100
    uint32_t byteRate;     // sampleRate * numChannels * bitsPerSample/8
    uint16_t blockAlign;   // numChannels * bitsPerSample / 8
    uint16_t bitsPerSample;// 16
    char subchunk2Id[4];   // "data"
    uint32_t subchunk2Size;
};
