#pragma once

#ifndef UNIT_TEST
#include "PhotoresistorEventListener.h"
#include "PhotoresistorStatusCollector.h"
#include "MqttModule.h"

class MqttPhotoresistorEventListener : public PhotoresistorEventListener {

public:
  explicit MqttPhotoresistorEventListener(MqttModule& mqtt, PhotoresistorStatusCollector& statusCollector);
  void onValueChanged(uint16_t value) override;

private:
  MqttModule& _mqtt;
  PhotoresistorStatusCollector& _statusCollector;
  void sendStatusUpdate();
};
#endif
