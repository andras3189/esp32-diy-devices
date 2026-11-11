#pragma once

#include "dataStream/DataStream.h"
#include <FS.h>

class FileDataStream : public DataStream {
public:
    FileDataStream(const char* path);

    int openStream(int startOffset) override;
    bool isConnected() override;
    size_t getAvailable() const override;
    int read(uint8_t* target, size_t bytesToRead) override;
    void closeStream() override;

private:
    const char* _path;
    File _file;
};