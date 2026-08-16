#pragma once
#include <Arduino.h>

enum class Language : uint8_t {
  EN = 0,
  HU = 1
};

#ifndef DEFAULT_LANGUAGE
#define DEFAULT_LANGUAGE Language::EN
#endif

class Messages {
public:
  static const char* deviceMenuTitle(Language lang);
  static const char* settingsBtn(Language lang);
  static const char* factoryResetBtn(Language lang);
  static const char* restartDeviceBtn(Language lang);
  static const char* restartingMsgTitle(Language lang);
  static const char* restartingMsgText(Language lang);
  
  static const char* deviceSetupTitle(Language lang);
  static const char* wifiHeader(Language lang);
  static const char* wifiSsidLabel(Language lang);
  static const char* wifiPwLabel(Language lang);
  
  static const char* mqttHeader(Language lang);
  static const char* mqttActiveLabel(Language lang);
  static const char* mqttBrokerLabel(Language lang);
  static const char* mqttPortLabel(Language lang);
  static const char* mqttSslLabel(Language lang);
  static const char* mqttSslInsecureLabel(Language lang);
  static const char* mqttBaseTopicLabel(Language lang);
  static const char* mqttCommonBaseTopicLabel(Language lang);
  static const char* mqttClientIdLabel(Language lang);
  static const char* mqttUserLabel(Language lang);
  static const char* mqttPasswordLabel(Language lang);
  static const char* mqttKeepAliveLabel(Language lang);
  static const char* mqttBufferSizeLabel(Language lang);
  static const char* mqttCertLabel(Language lang);
  
  static const char* ntpHeader(Language lang);
  static const char* ntpServer1Label(Language lang);
  static const char* ntpServer2Label(Language lang);
  static const char* ntpServer3Label(Language lang);
  static const char* ntpTimezoneLabel(Language lang);
  
  static const char* languageLabel(Language lang);
  static const char* saveAndRestartBtn(Language lang);
  static const char* backToMenuBtn(Language lang);
  static const char* savingMsgTitle(Language lang);
  static const char* savingMsgText(Language lang);
  
  static const char* settingsSavedTitle(Language lang);
  static const char* deviceRestartedText(Language lang);
  static const char* refreshBtn(Language lang);
  
  static const char* factoryResetConfirmTitle(Language lang);
  static const char* factoryResetConfirmText(Language lang);
  static const char* factoryResetConfirmQuestion(Language lang);
  
  static const char* factoryResetCompleteTitle(Language lang);
  static const char* factoryResetCompleteText(Language lang);
  static const char* factoryResetApNotice(Language lang);
  
  static const char* deviceRestartedTitle(Language lang);
  static const char* restartConfirmQuestion(Language lang);
};
