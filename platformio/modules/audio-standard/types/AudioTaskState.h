#pragma once

enum class AudioTaskState {
  REQUEST_START,
  STARTING,
  PREBUFFER,
  WAITING,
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
    case AudioTaskState::PREBUFFER:
      return "PREBUFFER";
    case AudioTaskState::WAITING:
      return "WAITING";
    case AudioTaskState::RUNNING:
      return "RUNNING";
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

  static bool isValidStateChange(AudioTaskState previousState, AudioTaskState newState) {
    switch (previousState) {
    case AudioTaskState::REQUEST_START:
      return newState == AudioTaskState::STARTING ||
             newState == AudioTaskState::STOPPED;
    case AudioTaskState::STARTING:
      return newState == AudioTaskState::PREBUFFER ||
             newState == AudioTaskState::WAITING ||
             newState == AudioTaskState::RUNNING ||
             newState == AudioTaskState::STOPPED;
    case AudioTaskState::PREBUFFER:
      return newState == AudioTaskState::WAITING ||
             newState == AudioTaskState::RUNNING ||
             newState == AudioTaskState::REQUEST_STOP ||
             newState == AudioTaskState::STOPPED;
    case AudioTaskState::WAITING:
      return newState == AudioTaskState::RUNNING ||
             newState == AudioTaskState::REQUEST_STOP ||
             newState == AudioTaskState::STOPPED;
    case AudioTaskState::RUNNING:
      return newState == AudioTaskState::REQUEST_STOP ||
             newState == AudioTaskState::STOPPED;
    case AudioTaskState::REQUEST_STOP:
      return newState == AudioTaskState::STOPPING ||
             newState == AudioTaskState::STOPPED;
    case AudioTaskState::STOPPING:
      return newState == AudioTaskState::STOPPED;
    case AudioTaskState::STOPPED:
      return newState == AudioTaskState::REQUEST_START;
    default:
      return false;
    }
  }
};
