#include "FactoryResetModule.h"

#include <LittleFS.h>
#include <nvs_flash.h>

FactoryResetModule::FactoryResetModule(uint8_t ledPin, unsigned long millisToRestart, Logger& logger)
    : _ledPin(ledPin), _millisToRestart(millisToRestart), _logger(logger) {}

void FactoryResetModule::checkAndPerformFactoryReset(int buttonPin) {
  unsigned long startMillis = millis();
  unsigned long nextLedBlink = startMillis + 1000;

  while (digitalRead(buttonPin) == LOW) {
    unsigned long now = millis();
    if (startMillis + _millisToRestart < now) {
      factoryReset();

      delay(1000);
      ESP.restart();
    }
    if (nextLedBlink < now) {
      digitalWrite(_ledPin, HIGH);
      delay(100);
      digitalWrite(_ledPin, LOW);
      nextLedBlink = now + 1000;
    } else {
      delay(50);
    }
  }
}

void FactoryResetModule::factoryReset() {
  _logger.info("Performing factory reset\n");

  nvs_flash_erase();
  nvs_flash_init();

  if (LittleFS.begin(true)) {
    _logger.info("Formatting LittleFS\n");
    LittleFS.format();
  }

  for (uint8_t i = 0; i < 5; i++) {
    digitalWrite(_ledPin, HIGH);
    delay(100);
    digitalWrite(_ledPin, LOW);
    delay(100);
  }

  digitalWrite(_ledPin, HIGH);
}
