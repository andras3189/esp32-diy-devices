#pragma once

enum class DownloadState {
  REQUEST_DOWNLOAD,
  PREPARE,
  DOWNLOADING,
  REQUEST_STOP,
  STOPPING,
  STOPPED
};

struct DownloadStateUtil {

  static const char* getDownloadStateName(DownloadState state) {
    switch (state) {
    case DownloadState::REQUEST_DOWNLOAD:
      return "REQUEST_DOWNLOAD";
    case DownloadState::PREPARE:
      return "PREPARE";
    case DownloadState::DOWNLOADING:
      return "DOWNLOADING";
    case DownloadState::REQUEST_STOP:
      return "REQUEST_STOP";
    case DownloadState::STOPPING:
      return "STOPPING";
    case DownloadState::STOPPED:
      return "STOPPED";
    default:
      return "UNKNOWN";
    }
  }
};
