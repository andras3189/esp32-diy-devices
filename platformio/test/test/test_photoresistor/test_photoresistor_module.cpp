#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "PhotoresistorModule.h"
#include "MockAdcReader.h"
#include "FakeTimeProvider.h"
#include "MockLogger.h"
#include "MockMqttSender.h"
#include "MqttPhotoresistorEventListener.h"
#include "PhotoresistorStatusCollector.h"
#include "mock/MockPhotoresistorEventListener.h"

#include <ArduinoJson.h>

using ::testing::_;
using ::testing::HasSubstr;
using ::testing::NiceMock;
using ::testing::Return;

class PhotoresistorModuleTest : public ::testing::Test {
protected:
  PhotoresistorConfig config{
      .inputPin = 34,
      .loopInterval = 50,
      .minDebounceMs = 200,
      .maxDebounceMs = 1000,
      .changeThreshold = 50,
      .eventListenerCallDebounceMs = 1000,
      .printToSerial = false};

  NiceMock<MockAdcReader> mockAdc;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  MockPhotoresistorEventListener mockListener;
};

TEST_F(PhotoresistorModuleTest, InitialState_ReadsBaselineAndInitializes) {
  EXPECT_CALL(mockAdc, read(config.inputPin)).WillOnce(Return(500));

  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  EXPECT_EQ(module.getValue(), 65535); // uninitialized sentinel

  module.loop();

  EXPECT_EQ(module.getValue(), 500);
}

TEST_F(PhotoresistorModuleTest, MovingAverage_CalculatesCorrectAverage) {
  // Initialization with 0
  EXPECT_CALL(mockAdc, read(config.inputPin)).WillOnce(Return(0));
  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  module.loop();
  EXPECT_EQ(module.getValue(), 0);

  // Sensor now reads 500 consistently
  EXPECT_CALL(mockAdc, read(config.inputPin)).WillRepeatedly(Return(500));

  // Loop 5 times to fill the 5-sample moving average buffer
  for (int i = 0; i < 5; i++) {
    fakeTime.advanceTime(config.loopInterval + 1);
    module.loop();
  }

  // Advance past minDebounce to commit the debounced average
  fakeTime.advanceTime(config.minDebounceMs + 1);
  module.loop();

  EXPECT_EQ(module.getValue(), 500);
}

TEST_F(PhotoresistorModuleTest, ChangeBelowThreshold_NoDebounceTriggered) {
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(500));

  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  module.loop(); // init with 500
  EXPECT_EQ(module.getValue(), 500);

  // Small change: 520 (delta 20 <= changeThreshold 50)
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(520));

  fakeTime.advanceTime(config.loopInterval + 1);
  module.loop();

  fakeTime.advanceTime(config.minDebounceMs + 10);
  module.loop();

  // Value should stay 500 because change was below threshold
  EXPECT_EQ(module.getValue(), 500);
}

TEST_F(PhotoresistorModuleTest, ChangeAboveThreshold_DebounceTriggersValueUpdate) {
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(500));

  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  module.loop(); // init with 500
  EXPECT_EQ(module.getValue(), 500);

  // Significant jump to 1000 (delta 500 > changeThreshold 50)
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(1000));

  // Advance to next sensor loop
  fakeTime.advanceTime(config.loopInterval + 1);
  module.loop();
  // Within debounce window: value must still be old (500)
  EXPECT_EQ(module.getValue(), 500);

  // Advance time, but still before minDebounceMs (200 ms)
  fakeTime.advanceTime(100);
  module.loop();
  EXPECT_EQ(module.getValue(), 500);

  // Advance time past minDebounceMs (total > 200 ms)
  fakeTime.advanceTime(150);
  module.loop();

  // Now value should be updated!
  EXPECT_GT(module.getValue(), 500);
}

TEST_F(PhotoresistorModuleTest, EventListener_CalledWhenValueChanges) {
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(500));

  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  module.setEventListener(&mockListener);

  module.loop(); // Init

  // Large jump to 2000
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(2000));

  // Expect event listener to be called once when debounce completes
  EXPECT_CALL(mockListener, onValueChanged(_)).Times(1);

  // Fill moving average and wait past minDebounce + eventListenerCallDebounceMs
  for (int i = 0; i < 6; i++) {
    fakeTime.advanceTime(config.loopInterval + 1);
    module.loop();
  }
  fakeTime.advanceTime(config.minDebounceMs + config.eventListenerCallDebounceMs + 50);
  module.loop();
}

TEST_F(PhotoresistorModuleTest, PrintToSerial_LogsFormattedMessageWhenEnabled) {
  config.printToSerial = true;
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(500));

  EXPECT_CALL(mockLogger, log(_, HasSubstr("Photoresistor raw value"))).Times(::testing::AtLeast(1));

  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  module.loop(); // Init
  fakeTime.advanceTime(config.loopInterval + 1);
  module.loop(); // Logs message
}

TEST_F(PhotoresistorModuleTest, MqttEventListener_SendsStatusMessageOnCommit) {
  PhotoresistorModule module(config, mockAdc, fakeTime, mockLogger);
  PhotoresistorStatusCollector statusCollector(module);
  NiceMock<MockMqttSender> mockMqtt;
  MqttPhotoresistorEventListener mqttListener(mockMqtt, statusCollector);

  module.setEventListener(&mqttListener);
  EXPECT_CALL(mockMqtt, sendMqttMessageSilent(::testing::StrEq("status"), ::testing::_)).Times(1);

  // Initialize
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(500));
  module.loop();

  // Jump value to trigger debounce
  ON_CALL(mockAdc, read(config.inputPin)).WillByDefault(Return(2000));
  for (int i = 0; i < 6; i++) {
    fakeTime.advanceTime(config.loopInterval + 1);
    module.loop();
  }
  fakeTime.advanceTime(config.minDebounceMs + config.eventListenerCallDebounceMs + 50);
  module.loop();
}

int main(int argc, char** argv) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
