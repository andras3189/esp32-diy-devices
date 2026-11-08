#pragma once

#include "mqtt/MqttPublisher.h"
#include "PhotoresistorEventListener.h"
#include "PhotoresistorStatusCollector.h"

class MqttPhotoresistorEventListener : public PhotoresistorEventListener {

public:
  explicit MqttPhotoresistorEventListener(MqttPublisher& mqtt, PhotoresistorStatusCollector& statusCollector);
  void onValueChanged(uint16_t value) override;

private:
  MqttPublisher& _mqtt;
  PhotoresistorStatusCollector& _statusCollector;
  void sendStatusUpdate();
};
