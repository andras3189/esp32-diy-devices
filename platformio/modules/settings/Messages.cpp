#include "Messages.h"

// Indexing: [0 = EN, 1 = HU]
static const char* const STR_DEVICE_MENU_TITLE[]      = { "Device Menu", "Eszköz Menü" };
static const char* const STR_SETTINGS_BTN[]            = { "Settings", "Beállítások" };
static const char* const STR_FACTORY_RESET_BTN[]      = { "Factory Reset", "Gyári Visszaállítás" };
static const char* const STR_RESTART_DEVICE_BTN[]     = { "Restart Device", "Eszköz Újraindítása" };
static const char* const STR_RESTARTING_MSG_TITLE[]   = { "Restarting device...", "Eszköz újraindítása..." };
static const char* const STR_RESTARTING_MSG_TEXT[]    = { "Please wait...", "Kérjük, várjon..." };

static const char* const STR_DEVICE_SETUP_TITLE[]     = { "Device Setup", "Eszköz Beállítások" };
static const char* const STR_WIFI_HEADER[]            = { "Wi-Fi Settings", "Wi-Fi Beállítások" };
static const char* const STR_WIFI_SSID_LABEL[]        = { "SSID", "Hálózati név (SSID)" };
static const char* const STR_WIFI_PW_LABEL[]          = { "Password", "Jelszó" };

static const char* const STR_MQTT_HEADER[]            = { "MQTT Settings", "MQTT Beállítások" };
static const char* const STR_MQTT_ACTIVE_LABEL[]      = { "MQTT Active", "MQTT Aktív" };
static const char* const STR_MQTT_BROKER_LABEL[]      = { "Broker", "Broker" };
static const char* const STR_MQTT_PORT_LABEL[]        = { "Port", "Port" };
static const char* const STR_MQTT_SSL_LABEL[]         = { "Use SSL", "SSL Használata" };
static const char* const STR_MQTT_SSL_INSECURE[]      = { "Insecure SSL", "Nem biztonságos SSL" };
static const char* const STR_MQTT_BASE_TOPIC[]        = { "Base Topic", "Alap Topic" };
static const char* const STR_MQTT_COMMON_TOPIC[]      = { "Common Base Topic", "Közös Alap Topic" };
static const char* const STR_MQTT_CLIENT_ID[]         = { "Client ID", "Kliens ID" };
static const char* const STR_MQTT_USER[]              = { "Username", "Felhasználónév" };
static const char* const STR_MQTT_PASSWORD[]          = { "Password", "Jelszó" };
static const char* const STR_MQTT_KEEP_ALIVE[]        = { "Keep Alive (seconds)", "Életben tartás (másodperc)" };
static const char* const STR_MQTT_BUFFER_SIZE[]       = { "Buffer Size (bytes)", "Puffer méret (bájt)" };
static const char* const STR_MQTT_CERT[]              = { "CA Certificate (PEM)", "CA Tanúsítvány (PEM)" };

static const char* const STR_NTP_HEADER[]             = { "NTP Settings", "NTP Beállítások" };
static const char* const STR_NTP_SERVER1[]            = { "NTP Server 1", "NTP Szerver 1" };
static const char* const STR_NTP_SERVER2[]            = { "NTP Server 2", "NTP Szerver 2" };
static const char* const STR_NTP_SERVER3[]            = { "NTP Server 3", "NTP Szerver 3" };
static const char* const STR_NTP_TIMEZONE[]           = { "Timezone (POSIX TZ format)", "Időzóna (POSIX TZ formátum)" };

static const char* const STR_LANGUAGE_LABEL[]        = { "Language", "Nyelv / Language" };
static const char* const STR_SAVE_RESTART_BTN[]       = { "Save & Restart", "Mentés és Újraindítás" };
static const char* const STR_BACK_TO_MENU_BTN[]       = { "Back to Menu", "Vissza a menübe" };
static const char* const STR_SAVING_MSG_TITLE[]       = { "Saving settings...", "Beállítások mentése..." };
static const char* const STR_SAVING_MSG_TEXT[]        = { "Device is restarting...", "Az eszköz újraindul..." };

static const char* const STR_SETTINGS_SAVED_TITLE[]   = { "Settings Saved!", "Beállítások mentve!" };
static const char* const STR_DEVICE_RESTARTED_TEXT[]  = { "Device restarted.", "Az eszköz újraindult." };
static const char* const STR_REFRESH_BTN[]            = { "Refresh", "Frissítés" };

static const char* const STR_FACTORY_RESET_CONFIRM_TITLE[]    = { "Factory Reset", "Gyári Visszaállítás" };
static const char* const STR_FACTORY_RESET_CONFIRM_TEXT[]     = { "This will erase all saved settings (Wi-Fi, MQTT, NTP, and other device preferences) and restart the device in AP setup mode. This cannot be undone.", "Ez törli az összes mentett beállítást (Wi-Fi, MQTT, NTP és egyéb eszközbeállításokat) és újraindítja az eszközt AP konfigurációs módban. Ez a művelet nem vonható vissza." };
static const char* const STR_FACTORY_RESET_CONFIRM_QUESTION[] = { "This will erase ALL settings and cannot be undone. Continue?", "Ez TÖRÖLNI fogja az ÖSSZES beállítást és nem vonható vissza. Folytatja?" };

static const char* const STR_FACTORY_RESET_COMPLETE_TITLE[]   = { "Factory Reset Complete", "Gyári Visszaállítás Kész" };
static const char* const STR_FACTORY_RESET_COMPLETE_TEXT[]    = { "All settings have been erased.", "Minden beállítás törölve lett." };
static const char* const STR_FACTORY_RESET_AP_NOTICE[]        = { "The device is restarting in AP setup mode.<br>Connect to the Wi-Fi network starting with <b>ESP32_AP_</b> to set it up again.", "Az eszköz újraindul AP konfigurációs módban.<br>Csatlakozzon az <b>ESP32_AP_</b> kezdetű Wi-Fi hálózathoz az ismételt beállításhoz." };

static const char* const STR_DEVICE_RESTARTED_TITLE[] = { "Device Restarted", "Eszköz Újraindítva" };
static const char* const STR_RESTART_CONFIRM_QUESTION[] = { "Restart the device now?", "Újraindítja az eszközt most?" };

const char* Messages::deviceMenuTitle(Language lang) { return STR_DEVICE_MENU_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::settingsBtn(Language lang) { return STR_SETTINGS_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::factoryResetBtn(Language lang) { return STR_FACTORY_RESET_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::restartDeviceBtn(Language lang) { return STR_RESTART_DEVICE_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::restartingMsgTitle(Language lang) { return STR_RESTARTING_MSG_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::restartingMsgText(Language lang) { return STR_RESTARTING_MSG_TEXT[static_cast<uint8_t>(lang)]; }

const char* Messages::deviceSetupTitle(Language lang) { return STR_DEVICE_SETUP_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiHeader(Language lang) { return STR_WIFI_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiSsidLabel(Language lang) { return STR_WIFI_SSID_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiPwLabel(Language lang) { return STR_WIFI_PW_LABEL[static_cast<uint8_t>(lang)]; }

const char* Messages::mqttHeader(Language lang) { return STR_MQTT_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttActiveLabel(Language lang) { return STR_MQTT_ACTIVE_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttBrokerLabel(Language lang) { return STR_MQTT_BROKER_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttPortLabel(Language lang) { return STR_MQTT_PORT_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttSslLabel(Language lang) { return STR_MQTT_SSL_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttSslInsecureLabel(Language lang) { return STR_MQTT_SSL_INSECURE[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttBaseTopicLabel(Language lang) { return STR_MQTT_BASE_TOPIC[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttCommonBaseTopicLabel(Language lang) { return STR_MQTT_COMMON_TOPIC[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttClientIdLabel(Language lang) { return STR_MQTT_CLIENT_ID[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttUserLabel(Language lang) { return STR_MQTT_USER[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttPasswordLabel(Language lang) { return STR_MQTT_PASSWORD[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttKeepAliveLabel(Language lang) { return STR_MQTT_KEEP_ALIVE[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttBufferSizeLabel(Language lang) { return STR_MQTT_BUFFER_SIZE[static_cast<uint8_t>(lang)]; }
const char* Messages::mqttCertLabel(Language lang) { return STR_MQTT_CERT[static_cast<uint8_t>(lang)]; }

const char* Messages::ntpHeader(Language lang) { return STR_NTP_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpServer1Label(Language lang) { return STR_NTP_SERVER1[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpServer2Label(Language lang) { return STR_NTP_SERVER2[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpServer3Label(Language lang) { return STR_NTP_SERVER3[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpTimezoneLabel(Language lang) { return STR_NTP_TIMEZONE[static_cast<uint8_t>(lang)]; }

const char* Messages::languageLabel(Language lang) { return STR_LANGUAGE_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::saveAndRestartBtn(Language lang) { return STR_SAVE_RESTART_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::backToMenuBtn(Language lang) { return STR_BACK_TO_MENU_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::savingMsgTitle(Language lang) { return STR_SAVING_MSG_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::savingMsgText(Language lang) { return STR_SAVING_MSG_TEXT[static_cast<uint8_t>(lang)]; }

const char* Messages::settingsSavedTitle(Language lang) { return STR_SETTINGS_SAVED_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::deviceRestartedText(Language lang) { return STR_DEVICE_RESTARTED_TEXT[static_cast<uint8_t>(lang)]; }
const char* Messages::refreshBtn(Language lang) { return STR_REFRESH_BTN[static_cast<uint8_t>(lang)]; }

const char* Messages::factoryResetConfirmTitle(Language lang) { return STR_FACTORY_RESET_CONFIRM_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::factoryResetConfirmText(Language lang) { return STR_FACTORY_RESET_CONFIRM_TEXT[static_cast<uint8_t>(lang)]; }
const char* Messages::factoryResetConfirmQuestion(Language lang) { return STR_FACTORY_RESET_CONFIRM_QUESTION[static_cast<uint8_t>(lang)]; }

const char* Messages::factoryResetCompleteTitle(Language lang) { return STR_FACTORY_RESET_COMPLETE_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::factoryResetCompleteText(Language lang) { return STR_FACTORY_RESET_COMPLETE_TEXT[static_cast<uint8_t>(lang)]; }
const char* Messages::factoryResetApNotice(Language lang) { return STR_FACTORY_RESET_AP_NOTICE[static_cast<uint8_t>(lang)]; }

const char* Messages::deviceRestartedTitle(Language lang) { return STR_DEVICE_RESTARTED_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::restartConfirmQuestion(Language lang) { return STR_RESTART_CONFIRM_QUESTION[static_cast<uint8_t>(lang)]; }
