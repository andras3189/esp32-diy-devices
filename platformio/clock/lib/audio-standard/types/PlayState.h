#pragma once

enum class PlayState {
  REQUEST_PLAYING,
  PREPARE,
  PLAYING,
  REQUEST_STOP,
  STOPPING,
  STOPPED
};

struct PlayStateUtil {

  static const char* getPlayStateName(PlayState state) {
    switch (state) {
    case PlayState::REQUEST_PLAYING:
      return "REQUEST_PLAYING";
    case PlayState::PREPARE:
      return "PREPARE";
    case PlayState::PLAYING:
      return "PLAYING";
    case PlayState::REQUEST_STOP:
      return "REQUEST_STOP";
    case PlayState::STOPPING:
      return "STOPPING";
    case PlayState::STOPPED:
      return "STOPPED";
    default:
      return "UNKNOWN";
    }
  }
};
