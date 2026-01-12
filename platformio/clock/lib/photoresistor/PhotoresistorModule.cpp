#include "PhotoresistorModule.h"

#include "Arduino.h"

PhotoresistorModule::PhotoresistorModule(const PhotoresistorConfig& config) : _config(config) {}

void PhotoresistorModule::loop() {
  unsigned long now = millis();
  if (now - _lastSensorLoop > _config.loopInterval) {
    _value = analogRead(_config.inputPin);
    if (_eventListener) {
      _eventListener->onValueChanged(_value);
    }
    if (_config.printToSerial) {
      Serial.printf("Photoresistor value: %d\n", _value);
    }
    _lastSensorLoop = now;
  }
}
