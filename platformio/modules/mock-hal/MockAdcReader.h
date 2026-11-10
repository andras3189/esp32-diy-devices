#pragma once

#include <gmock/gmock.h>
#include "gpio/AdcReader.h"

class MockAdcReader : public AdcReader {
public:
  MOCK_METHOD(uint16_t, read, (int pin), (override));
};
