#include "PhotoresistorModule.h"

#include "Arduino.h"

PhotoresistorModule::PhotoresistorModule(int inputPin, unsigned long loopInterval)
    : _inputPin(inputPin), _loopInterval(loopInterval) {}

void PhotoresistorModule::loop() {
  unsigned long now = millis();
  if (now - _lastSensorLoop > _loopInterval) {
    _value = analogRead(_inputPin);
    _lastSensorLoop = now;
  }
}
