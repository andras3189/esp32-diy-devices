#pragma once

#include "MqttSender.h"
#include "PhotoresistorEventListener.h"
#include "PhotoresistorStatusCollector.h"

class MqttPhotoresistorEventListener : public PhotoresistorEventListener {

public:
  explicit MqttPhotoresistorEventListener(MqttSender& mqtt, PhotoresistorStatusCollector& statusCollector);
  void onValueChanged(uint16_t value) override;

private:
  MqttSender& _mqtt;
  PhotoresistorStatusCollector& _statusCollector;
  void sendStatusUpdate();
};
