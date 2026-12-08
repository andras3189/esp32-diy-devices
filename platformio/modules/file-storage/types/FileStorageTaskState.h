#pragma once

enum class FileStorageTaskState {
  IDLE,   // no operation in progress
  RUNNING // operation in progress (upload / delete / list)
};

struct FileStorageTaskStateUtil {
  static const char* getStateName(FileStorageTaskState state) {
    switch (state) {
    case FileStorageTaskState::IDLE:    return "IDLE";
    case FileStorageTaskState::RUNNING: return "RUNNING";
    default:                            return "UNKNOWN";
    }
  }
};
