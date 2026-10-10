#pragma once

class FileStorageEventListener {
public:
  virtual ~FileStorageEventListener() = default;

  virtual void onFileStorageStateChanged() {}
  virtual void onUploadRemainingChanged() {}
};
