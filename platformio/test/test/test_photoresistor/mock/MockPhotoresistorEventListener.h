#pragma once

#include <gmock/gmock.h>
#include "PhotoresistorEventListener.h"

class MockPhotoresistorEventListener : public PhotoresistorEventListener {
public:
  MOCK_METHOD(void, onValueChanged, (uint16_t value), (override));
};
