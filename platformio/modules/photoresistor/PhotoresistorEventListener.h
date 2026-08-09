#pragma once

#include <stdint.h>

class PhotoresistorEventListener {
public:
  virtual ~PhotoresistorEventListener() = default;

  virtual void onValueChanged(uint16_t value) {}
};
