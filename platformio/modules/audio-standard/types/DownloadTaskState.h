#pragma once

enum class DownloadTaskState {
  REQUEST_START,
  STARTING,
  RUNNING,
  REQUEST_STOP,
  STOPPING,
  STOPPED
};

struct DownloadTaskStateUtil {

  static const char* getTaskStateName(DownloadTaskState state) {
    switch (state) {
    case DownloadTaskState::REQUEST_START:
      return "REQUEST_START";
    case DownloadTaskState::STARTING:
      return "STARTING";
    case DownloadTaskState::RUNNING:
      return "RUNNING";
    case DownloadTaskState::REQUEST_STOP:
      return "REQUEST_STOP";
    case DownloadTaskState::STOPPING:
      return "STOPPING";
    case DownloadTaskState::STOPPED:
      return "STOPPED";
    default:
      return "UNKNOWN";
    }
  }

  static bool isValidStateChange(DownloadTaskState previousState, DownloadTaskState newState) {
    switch (previousState) {
    case DownloadTaskState::REQUEST_START:
      return newState == DownloadTaskState::STARTING ||
             newState == DownloadTaskState::STOPPED;
    case DownloadTaskState::STARTING:
      return newState == DownloadTaskState::RUNNING ||
             newState == DownloadTaskState::STOPPED;
    case DownloadTaskState::RUNNING:
      return newState == DownloadTaskState::REQUEST_STOP ||
             newState == DownloadTaskState::STOPPED;
    case DownloadTaskState::REQUEST_STOP:
      return newState == DownloadTaskState::STOPPING ||
             newState == DownloadTaskState::STOPPED;
    case DownloadTaskState::STOPPING:
      return newState == DownloadTaskState::STOPPED;
    case DownloadTaskState::STOPPED:
      return newState == DownloadTaskState::REQUEST_START;
    default:
      return false;
    }
  }
};
