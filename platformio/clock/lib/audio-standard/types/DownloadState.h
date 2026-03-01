#pragma once

enum class AudioTaskState {
  REQUEST_START,
  STARTING,
  RUNNING,
  REQUEST_STOP,
  STOPPING,
  STOPPED
};

struct AudioTaskStateUtil {

  static const char* getTaskStateName(AudioTaskState state) {
    switch (state) {
    case AudioTaskState::REQUEST_START:
      return "REQUEST_START";
    case AudioTaskState::STARTING:
      return "STARTING";
    case AudioTaskState::RUNNING:
      return "DOWNLOADING";
    case AudioTaskState::REQUEST_STOP:
      return "REQUEST_STOP";
    case AudioTaskState::STOPPING:
      return "STOPPING";
    case AudioTaskState::STOPPED:
      return "STOPPED";
    default:
      return "UNKNOWN";
    }
  }
};
