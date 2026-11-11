#include "ringBuffer/EspRingBuffer.h"

#include <cstring>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>

bool EspRingBuffer::create(size_t size) {
  _size = size;
#ifdef BOARD_HAS_PSRAM
  _buf_handle = xRingbufferCreateWithCaps(size, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
#else
  _buf_handle = xRingbufferCreate(size, RINGBUF_TYPE_BYTEBUF);
#endif
  if (_buf_handle == NULL) {
    _logger.printf("Failed to create ring buffer\n");
    return false;
  }
  return true;
}

bool EspRingBuffer::write(const uint8_t* inBuf, size_t bytesToWrite, int ms) {
  if (_buf_handle == nullptr) {
    return false;
  }
  UBaseType_t res = xRingbufferSend(_buf_handle, inBuf, bytesToWrite, pdMS_TO_TICKS(ms));
  if (res != pdTRUE) {
    _logger.printf("Failed to send item to ring buffer\n");
    return false;
  }
  return true;
}

size_t EspRingBuffer::read(uint8_t* outBuf, size_t maxBytesToRead) {
  if (_buf_handle == nullptr) {
    return 0;
  }
  int ringBufferAvailable = _size - getFreeSize();
  int available = ringBufferAvailable;
  if (available > maxBytesToRead) {
    available = maxBytesToRead;
  }

  if (available <= 0) {
    return 0;
  }

  size_t totalBytesRead = 0;
  while (totalBytesRead < (size_t)available) {
    size_t bytesRead = 0;
    uint8_t* received = (uint8_t*)xRingbufferReceiveUpTo(
        _buf_handle, &bytesRead, totalBytesRead == 0 ? pdMS_TO_TICKS(100) : 0, available - totalBytesRead);
    if (received == NULL || bytesRead == 0) {
      break;
    }
    memcpy(outBuf + totalBytesRead, received, bytesRead);
    vRingbufferReturnItem(_buf_handle, (void*)received);
    totalBytesRead += bytesRead;
  }

  return totalBytesRead;
}

bool EspRingBuffer::drain() {
  if (_buf_handle == nullptr) {
    return false;
  }
  size_t item_size;
  size_t freeSize = getFreeSize();
  int retryCount = 0;
  const int maxRetries = 10;

  while (freeSize < _size && retryCount < maxRetries) {
    uint8_t* item = (uint8_t*)xRingbufferReceiveUpTo(_buf_handle, &item_size, pdMS_TO_TICKS(10), DRAIN_BUF_SIZE);
    if (item != NULL) {
      vRingbufferReturnItem(_buf_handle, (void*)item);
      retryCount = 0;
    } else {
      retryCount++;
      _logger.printf("Failed to receive item from ring buffer during drain, retry %d/%d\n", retryCount, maxRetries);
    }
    freeSize = getFreeSize();
  }

  return freeSize >= _size;
}

size_t EspRingBuffer::getFreeSize() const {
  if (_buf_handle == nullptr) {
    return 0;
  }
  return xRingbufferGetCurFreeSize(_buf_handle);
}
