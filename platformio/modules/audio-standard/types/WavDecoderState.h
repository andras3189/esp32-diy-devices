#pragma once

enum class WavDecoderState {
  START,
  HEADER_NEXT,
  FMT_CHUNK,
  DATA_CHUNK,
  UNKNOWN_CHUNK,
  INVALID
};

struct WavDecoderStateUtil {

  static bool isBody(WavDecoderState state) {
    switch (state) {
    case WavDecoderState::FMT_CHUNK:
    case WavDecoderState::DATA_CHUNK:
    case WavDecoderState::UNKNOWN_CHUNK:
      return true;
    default:
      return false;
    }
  }
};
