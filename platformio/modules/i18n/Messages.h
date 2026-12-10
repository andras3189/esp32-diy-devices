#pragma once
#include <Arduino.h>

#include <esp_system.h>

#include "log/Logger.h"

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
  static const char* infoBtn(Language lang);
  static const char* factoryResetBtn(Language lang);
  static const char* restartDeviceBtn(Language lang);
  static const char* restartingMsgTitle(Language lang);
  static const char* restartingMsgText(Language lang);

  static const char* deviceSetupTitle(Language lang);
  static const char* deviceNameLabel(Language lang);
  static const char* wifiHeader(Language lang);
  static const char* wifiSsidLabel(Language lang);
  static const char* wifiPwLabel(Language lang);
  static const char* wifiSleepLabel(Language lang);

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
  static const char* ntpSyncIntervalLabel(Language lang);
  static const char* hpSyncHeader(Language lang);
  static const char* hpSyncActiveLabel(Language lang);
  static const char* hpSyncServerLabel(Language lang);

  static const char* audioHeader(Language lang);
  static const char* audioHostPrebufferSizeLabel(Language lang);
  static const char* audioFilePrebufferSizeLabel(Language lang);

  static const char* authHeader(Language lang);
  static const char* authActiveLabel(Language lang);
  static const char* authUserLabel(Language lang);
  static const char* authPasswordLabel(Language lang);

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

  // Info Page Strings
  static const char* infoPageTitle(Language lang);
  static const char* systemCpuHeader(Language lang);
  static const char* memoryHeader(Language lang);
  static const char* psramHeader(Language lang);
  static const char* flashFilesystemHeader(Language lang);
  static const char* wifiInfoHeader(Language lang);
  static const char* ntpInfoHeader(Language lang);
  static const char* hpSyncInfoHeader(Language lang);

  static const char* chipModelLabel(Language lang);
  static const char* deviceModelLabel(Language lang);
  static const char* chipTempLabel(Language lang);
  static const char* cpuFreqLabel(Language lang);
  static const char* sdkVersionLabel(Language lang);
  static const char* firmwareVersionLabel(Language lang);
  static const char* uptimeLabel(Language lang);
  static const char* systemTimeLabel(Language lang);
  static const char* resetReasonLabel(Language lang);
  static const char* cycleCountLabel(Language lang);

  static const char* totalHeapLabel(Language lang);
  static const char* freeHeapLabel(Language lang);
  static const char* minFreeHeapLabel(Language lang);
  static const char* maxAllocHeapLabel(Language lang);

  static const char* psramStatusLabel(Language lang);
  static const char* notPresentText(Language lang);
  static const char* presentText(Language lang);
  static const char* totalPsramLabel(Language lang);
  static const char* freePsramLabel(Language lang);
  static const char* minFreePsramLabel(Language lang);
  static const char* maxAllocPsramLabel(Language lang);

  static const char* flashSizeLabel(Language lang);
  static const char* flashSpeedLabel(Language lang);
  static const char* sketchSizeLabel(Language lang);
  static const char* freeSketchSpaceLabel(Language lang);
  static const char* sketchMd5Label(Language lang);
  static const char* spiffsHeaderLabel(Language lang);
  static const char* spiffsTotalLabel(Language lang);
  static const char* spiffsUsedLabel(Language lang);
  static const char* spiffsFreeLabel(Language lang);

  static const char* wifiModeLabel(Language lang);
  static const char* wifiStatusLabel(Language lang);
  static const char* ipAddressLabel(Language lang);
  static const char* subnetMaskLabel(Language lang);
  static const char* gatewayLabel(Language lang);
  static const char* dns1Label(Language lang);
  static const char* dns2Label(Language lang);
  static const char* macAddressLabel(Language lang);
  static const char* bssidLabel(Language lang);
  static const char* rssiLabel(Language lang);
  static const char* channelLabel(Language lang);
  static const char* hostnameLabel(Language lang);
  static const char* connectedClientsLabel(Language lang);

  static const char* ntpLastSyncLabel(Language lang);
  static const char* ntpNextSyncLabel(Language lang);
  static const char* ntpSyncInProgressText(Language lang);
  static const char* ntpServerLabel(Language lang);
  static const char* ntpRttLabel(Language lang);
  static const char* ntpOffsetLabel(Language lang);
  static const char* hpSyncStatusLabel(Language lang);
  static const char* hpSyncDisabledText(Language lang);

  // OTA Update Strings
  static const char* otaBtn(Language lang);
  static const char* documentationBtn(Language lang);
  static const char* languageCode(Language lang);
  static const char* otaPageTitle(Language lang);
  static const char* otaSelectFileLabel(Language lang);
  static const char* otaUploadBtn(Language lang);
  static const char* otaUpdatingTitle(Language lang);
  static const char* otaUpdatingText(Language lang);
  static const char* otaSuccessTitle(Language lang);
  static const char* otaSuccessText(Language lang);
  static const char* otaFailedTitle(Language lang);
  static const char* otaFailedText(Language lang);
  static const char* otaTryAgainBtn(Language lang);

  // Log Page Strings
  static const char* logBtn(Language lang);
  static const char* logPageTitle(Language lang);
  static const char* logRestartedMarker(Language lang);
  static const char* logMissedLinesMarker(Language lang);
  static const char* logLevelLabel(Language lang);
  static const char* logLevelName(LogLevel level, Language lang);

  static const char* resetReasonText(esp_reset_reason_t reason, Language lang);
};
