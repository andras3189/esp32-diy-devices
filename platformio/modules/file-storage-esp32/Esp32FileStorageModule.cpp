#include "Esp32FileStorageModule.h"

#include "dataStream/HttpDataStream.h"

std::unique_ptr<DataStream> Esp32FileStorageModule::createDataStream(const char* url) {
  return std::make_unique<HttpDataStream>(url);
}
