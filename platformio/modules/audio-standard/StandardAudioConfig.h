#pragma once

#include <stddef.h>
#include <stdint.h>

struct StandardAudioConfig {
  unsigned long volumeChangeDurationMs;
#ifdef BOARD_HAS_PSRAM
  size_t inBufSize = 8192; // min. 512 B (recommended >= 2048 B for stream reads)
  size_t bufSize = 8192; // min. 4096 B (minimp3 needs >= 2x max frame size (~2880 B) for sync)
  size_t ringBufSize = 4 * 1024 * 1024; // min. 8192 B (must be >= bufSize and >= prebuffer sizes)
  uint32_t defaultHostPrebufferMs = 2000;
  uint32_t defaultFilePrebufferMs = 500;
#else
  size_t inBufSize = 4096; // min. 512 B (recommended >= 2048 B for stream reads)
  size_t bufSize = 4096; // min. 4096 B (minimp3 needs >= 2x max frame size (~2880 B) for sync)
  size_t ringBufSize = 16 * 1024; // min. 8192 B (must be >= bufSize and >= prebuffer sizes)
  uint32_t defaultHostPrebufferMs = 500;
  uint32_t defaultFilePrebufferMs = 250;
#endif
  size_t maxFade = 16384; // must be a power of 2
};
