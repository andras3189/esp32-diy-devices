#include "Messages.h"

// clang-format off
// Indexing: [0 = EN, 1 = HU]
static const char* const STR_DEVICE_MENU_TITLE[]      = { "Device Menu", "Eszköz Menü" };
static const char* const STR_SETTINGS_BTN[]            = { "Settings", "Beállítások" };
static const char* const STR_FACTORY_RESET_BTN[]      = { "Factory Reset", "Gyári Visszaállítás" };
static const char* const STR_RESTART_DEVICE_BTN[]     = { "Restart Device", "Eszköz Újraindítása" };
static const char* const STR_RESTARTING_MSG_TITLE[]   = { "Restarting device...", "Eszköz újraindítása..." };
static const char* const STR_RESTARTING_MSG_TEXT[]    = { "Please wait...", "Kérjük, várjon..." };

static const char* const STR_DEVICE_SETUP_TITLE[]     = { "Device Setup", "Eszköz Beállítások" };
static const char* const STR_DEVICE_NAME_LABEL[]      = { "Device Name", "Eszköz neve" };
static const char* const STR_WIFI_HEADER[]            = { "Wi-Fi Settings", "Wi-Fi Beállítások" };
static const char* const STR_WIFI_SSID_LABEL[]        = { "SSID", "Hálózati név (SSID)" };
static const char* const STR_WIFI_PW_LABEL[]          = { "Password", "Jelszó" };
static const char* const STR_WIFI_SLEEP_LABEL[]       = {
    "Wi-Fi Power Saving (Modem Sleep)", "Wi-Fi Energiatakarékosság (Modem Sleep)" };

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
static const char* const STR_NTP_SYNC_INTERVAL[]      = { "NTP Sync Interval (minutes)", "NTP Szinkronizálási Időköz (perc)" };
static const char* const STR_HP_SYNC_HEADER[]         = { "High Precision Time Sync", "Nagy pontosságú időszinkron" };
static const char* const STR_HP_SYNC_ACTIVE[]         = { "High Precision Sync Enabled", "Nagy pontosságú szinkron bekapcsolva" };
static const char* const STR_HP_SYNC_SERVER[]         = { "NTP Server (local recommended)", "NTP Szerver (lokális ajánlott)" };
 
static const char* const STR_AUDIO_HEADER[]           = { "Audio Settings", "Audio Beállítások" };
static const char* const STR_AUDIO_HOST_PREBUFFER_SIZE[] = { "URL stream prebuffer (ms)", "Hálózati indító puffer (ms)" };
static const char* const STR_AUDIO_FILE_PREBUFFER_SIZE[] = { "File prebuffer (ms)", "Fájl indító puffer (ms)" };

static const char* const STR_AUTH_HEADER[]            = { "Web Admin Interface", "Web Adminisztrációs Felület" };
static const char* const STR_AUTH_ACTIVE_LABEL[]      = { "Authentication Enabled", "Hitelesítés bekapcsolva" };
static const char* const STR_AUTH_USER[]              = { "Administrator Username", "Adminisztrátor név" };
static const char* const STR_AUTH_PASSWORD[]          = { "Administrator Password", "Adminisztrátor jelszó" };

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

static const char* const STR_INFO_BTN[]               = { "Device Info", "Eszköz Információk" };
static const char* const STR_INFO_PAGE_TITLE[]        = { "Device Information", "Eszköz Információk" };

static const char* const STR_SYSTEM_CPU_HEADER[]      = { "System & CPU", "Rendszer & CPU" };
static const char* const STR_MEMORY_HEADER[]          = { "Memory (SRAM)", "Belső Memória (SRAM)" };
static const char* const STR_PSRAM_HEADER[]           = { "PSRAM (External RAM)", "PSRAM (Külső RAM)" };
static const char* const STR_FLASH_FS_HEADER[]        = { "Flash & Filesystem", "Flash & Fájlrendszer" };
static const char* const STR_WIFI_INFO_HEADER[]       = { "Wi-Fi Information", "Wi-Fi Információk" };
static const char* const STR_NTP_INFO_HEADER[]        = { "NTP Information", "NTP Információk" };
static const char* const STR_HP_SYNC_INFO_HEADER[]    = { "High Precision Time Sync", "Nagy pontosságú időszinkron" };

static const char* const STR_CHIP_MODEL[]             = { "Chip Model & Rev", "Chip modell & revízió" };
static const char* const STR_DEVICE_MODEL[]           = { "Device Model", "Eszköz Modell" };
static const char* const STR_CHIP_TEMP[]              = { "Chip Temperature", "Chip Hőmérséklet" };
static const char* const STR_CPU_FREQ[]              = { "CPU Frequency", "CPU Órajel" };
static const char* const STR_SDK_VERSION[]           = { "SDK Version", "SDK Verzió" };
static const char* const STR_FIRMWARE_VERSION[]      = { "Firmware Version", "Firmware Verzió" };
static const char* const STR_UPTIME[]                = { "Uptime", "Működési idő (Uptime)" };
static const char* const STR_SYSTEM_TIME[]           = { "Current System Time", "Aktuális Rendszeridő" };
static const char* const STR_RESET_REASON[]          = { "Last Reset Reason", "Utolsó újraindítás oka" };
static const char* const STR_CYCLE_COUNT[]           = { "CPU Cycle Count", "CPU Ciklusszámláló" };

static const char* const STR_TOTAL_HEAP[]             = { "Total Heap", "Összes Heap" };
static const char* const STR_FREE_HEAP[]              = { "Free Heap", "Szabad Heap" };
static const char* const STR_MIN_FREE_HEAP[]          = { "Min Free Heap (Watermark)", "Legkisebb szabad Heap" };
static const char* const STR_MAX_ALLOC_HEAP[]         = { "Max Allocatable Block", "Max egybefüggő blokk" };

static const char* const STR_PSRAM_STATUS[]           = { "PSRAM Status", "PSRAM Állapot" };
static const char* const STR_NOT_PRESENT[]            = { "Not Present", "Nincs / Kikapcsolva" };
static const char* const STR_PRESENT[]                = { "Detected / Enabled", "Észlelve / Beállítva" };
static const char* const STR_TOTAL_PSRAM[]            = { "Total PSRAM", "Összes PSRAM" };
static const char* const STR_FREE_PSRAM[]             = { "Free PSRAM", "Szabad PSRAM" };
static const char* const STR_MIN_FREE_PSRAM[]         = { "Min Free PSRAM", "Legkisebb szabad PSRAM" };
static const char* const STR_MAX_ALLOC_PSRAM[]        = { "Max Alloc PSRAM", "Max alloc PSRAM" };

static const char* const STR_FLASH_SIZE[]             = { "Flash Size", "Flash Méret" };
static const char* const STR_FLASH_SPEED[]            = { "Flash Speed & Mode", "Flash Sebesség & Mód" };
static const char* const STR_SKETCH_SIZE[]            = { "Sketch Size", "Program (Sketch) méret" };
static const char* const STR_FREE_SKETCH_SPACE[]      = { "Free OTA Space", "Szabad OTA programhely" };
static const char* const STR_SKETCH_MD5[]             = { "Sketch MD5", "Sketch MD5 Hash" };
static const char* const STR_SPIFFS_HEADER[]          = { "LittleFS Partition", "LittleFS Partíció" };
static const char* const STR_SPIFFS_TOTAL[]           = { "LittleFS Total", "LittleFS Összesen" };
static const char* const STR_SPIFFS_USED[]            = { "LittleFS Used", "LittleFS Használt" };
static const char* const STR_SPIFFS_FREE[]            = { "LittleFS Free", "LittleFS Szabad" };

static const char* const STR_WIFI_MODE[]              = { "Wi-Fi Mode", "Wi-Fi Mód" };
static const char* const STR_WIFI_STATUS[]            = { "Status", "Állapot" };
static const char* const STR_IP_ADDRESS[]             = { "IP Address", "IP Cím" };
static const char* const STR_SUBNET_MASK[]            = { "Subnet Mask", "Alhálózati Maszk" };
static const char* const STR_GATEWAY[]                = { "Gateway", "Ajtó (Gateway)" };
static const char* const STR_DNS1[]                   = { "DNS Server 1", "DNS Szerver 1" };
static const char* const STR_DNS2[]                   = { "DNS Server 2", "DNS Szerver 2" };
static const char* const STR_MAC_ADDRESS[]            = { "MAC Address", "MAC Cím" };
static const char* const STR_BSSID[]                  = { "Router MAC (BSSID)", "Router MAC (BSSID)" };
static const char* const STR_RSSI[]                   = { "Signal Strength (RSSI)", "Térerő (RSSI)" };
static const char* const STR_CHANNEL[]                = { "Channel", "Csatorna" };
static const char* const STR_HOSTNAME[]               = { "Hostname", "Gépnév (Hostname)" };
static const char* const STR_CONNECTED_CLIENTS[]      = { "Connected Stations", "Csatlakozott Kliensek" };

static const char* const STR_NTP_LAST_SYNC[]          = { "Last Sync", "Utolsó szinkron" };
static const char* const STR_NTP_NEXT_SYNC[]          = { "Next Sync", "Következő szinkron" };
static const char* const STR_NTP_SYNC_IN_PROGRESS[]   = { "In progress", "Folyamatban" };
static const char* const STR_NTP_SERVER[]             = { "Server", "Szerver" };
static const char* const STR_NTP_RTT[]                = { "RTT", "RTT" };
static const char* const STR_NTP_OFFSET[]             = { "Time Offset (td)", "Időeltérés (td)" };
static const char* const STR_HP_SYNC_STATUS[]         = { "Status", "Állapot" };
static const char* const STR_HP_SYNC_DISABLED[]       = { "Disabled", "Kikapcsolva" };

static const char* const STR_OTA_BTN[]               = { "Firmware Update", "Firmware Frissítés" };
static const char* const STR_DOCUMENTATION_BTN[]      = { "Documentation", "Dokumentáció" };
static const char* const STR_OTA_PAGE_TITLE[]        = { "Firmware Update", "Firmware Frissítés" };
static const char* const STR_OTA_SELECT_FILE_LABEL[] = { "Select .bin firmware file:", "Válassza ki a .bin firmware fájlt:" };
static const char* const STR_OTA_UPLOAD_BTN[]        = { "Upload & Update", "Feltöltés és Frissítés" };
static const char* const STR_OTA_UPDATING_TITLE[]    = { "Updating Firmware...", "Firmware Frissítése..." };
static const char* const STR_OTA_UPDATING_TEXT[]     = { "Please wait, do not turn off the device!", "Kérjük várjon, ne kapcsolja ki az eszközt!" };
static const char* const STR_OTA_SUCCESS_TITLE[]     = { "Update Successful!", "Sikeres Frissítés!" };
static const char* const STR_OTA_SUCCESS_TEXT[]      = { "Rebooting device, please wait...", "Eszköz újraindítása, kérjük várjon..." };
static const char* const STR_OTA_FAILED_TITLE[]      = { "Update Failed!", "Sikertelen Frissítés!" };
static const char* const STR_OTA_FAILED_TEXT[]       = { "An error occurred during firmware update.", "Hiba történt a firmware frissítése során." };
static const char* const STR_OTA_TRY_AGAIN_BTN[]     = { "Try Again", "Próbálja Újra" };

static const char* const STR_LOG_BTN[]               = { "Log", "Napló" };
static const char* const STR_LOG_PAGE_TITLE[]        = { "Device Log", "Eszköz Napló" };
// Shown as lines in the log; %d is replaced with the number of lines
static const char* const STR_LOG_RESTARTED_MARKER[]  = { "--- Device restarted ---", "--- Az eszköz újraindult ---" };
static const char* const STR_LOG_MISSED_LINES_MARKER[] = { "--- %d lines missed ---", "--- %d sor kimaradt ---" };
static const char* const STR_LOG_LEVEL_LABEL[]       = { "Log level", "Naplózási szint" };
static const char* const STR_LOG_LEVEL_ERROR[]       = { "Error", "Hiba" };
static const char* const STR_LOG_LEVEL_WARN[]        = { "Warning", "Figyelmeztetés" };
static const char* const STR_LOG_LEVEL_INFO[]        = { "Info", "Információ" };
static const char* const STR_LOG_LEVEL_DEBUG[]       = { "Debug", "Debug" };

static const char* const STR_RST_UNKNOWN[]            = { "Unknown", "Ismeretlen" };
static const char* const STR_RST_POWERON[]            = { "Power On", "Tápbekapcsolás" };
static const char* const STR_RST_EXT[]                = { "External Pin", "Külső Láb Reset" };
static const char* const STR_RST_SW[]                 = { "Software Reset", "Szoftveres Újraindítás" };
static const char* const STR_RST_PANIC[]              = { "Exception / Panic", "Hiba / Pánik Reset" };
static const char* const STR_RST_INT_WDT[]            = { "Interrupt Watchdog", "Megszakítás Watchdog" };
static const char* const STR_RST_TASK_WDT[]           = { "Task Watchdog", "Task Watchdog" };
static const char* const STR_RST_WDT[]                = { "Other Watchdog", "Egyéb Watchdog" };
static const char* const STR_RST_DEEPSLEEP[]          = { "Deep Sleep Wakeup", "Mély alvásból ébredés" };
static const char* const STR_RST_BROWNOUT[]           = { "Brownout Reset", "Feszültségesés Reset" };
static const char* const STR_RST_SDIO[]               = { "SDIO Reset", "SDIO Reset" };
// clang-format on

const char* Messages::deviceMenuTitle(Language lang) { return STR_DEVICE_MENU_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::settingsBtn(Language lang) { return STR_SETTINGS_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::infoBtn(Language lang) { return STR_INFO_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::factoryResetBtn(Language lang) { return STR_FACTORY_RESET_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::restartDeviceBtn(Language lang) { return STR_RESTART_DEVICE_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::restartingMsgTitle(Language lang) { return STR_RESTARTING_MSG_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::restartingMsgText(Language lang) { return STR_RESTARTING_MSG_TEXT[static_cast<uint8_t>(lang)]; }

const char* Messages::deviceSetupTitle(Language lang) { return STR_DEVICE_SETUP_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::deviceNameLabel(Language lang) { return STR_DEVICE_NAME_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiHeader(Language lang) { return STR_WIFI_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiSsidLabel(Language lang) { return STR_WIFI_SSID_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiPwLabel(Language lang) { return STR_WIFI_PW_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiSleepLabel(Language lang) { return STR_WIFI_SLEEP_LABEL[static_cast<uint8_t>(lang)]; }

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
const char* Messages::ntpSyncIntervalLabel(Language lang) { return STR_NTP_SYNC_INTERVAL[static_cast<uint8_t>(lang)]; }
const char* Messages::hpSyncHeader(Language lang) { return STR_HP_SYNC_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::hpSyncActiveLabel(Language lang) { return STR_HP_SYNC_ACTIVE[static_cast<uint8_t>(lang)]; }
const char* Messages::hpSyncServerLabel(Language lang) { return STR_HP_SYNC_SERVER[static_cast<uint8_t>(lang)]; }

const char* Messages::audioHeader(Language lang) { return STR_AUDIO_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::audioHostPrebufferSizeLabel(Language lang) { return STR_AUDIO_HOST_PREBUFFER_SIZE[static_cast<uint8_t>(lang)]; }
const char* Messages::audioFilePrebufferSizeLabel(Language lang) { return STR_AUDIO_FILE_PREBUFFER_SIZE[static_cast<uint8_t>(lang)]; }

const char* Messages::authHeader(Language lang) { return STR_AUTH_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::authActiveLabel(Language lang) { return STR_AUTH_ACTIVE_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::authUserLabel(Language lang) { return STR_AUTH_USER[static_cast<uint8_t>(lang)]; }
const char* Messages::authPasswordLabel(Language lang) { return STR_AUTH_PASSWORD[static_cast<uint8_t>(lang)]; }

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

const char* Messages::infoPageTitle(Language lang) { return STR_INFO_PAGE_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::systemCpuHeader(Language lang) { return STR_SYSTEM_CPU_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::memoryHeader(Language lang) { return STR_MEMORY_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::psramHeader(Language lang) { return STR_PSRAM_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::flashFilesystemHeader(Language lang) { return STR_FLASH_FS_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiInfoHeader(Language lang) { return STR_WIFI_INFO_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpInfoHeader(Language lang) { return STR_NTP_INFO_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::hpSyncInfoHeader(Language lang) { return STR_HP_SYNC_INFO_HEADER[static_cast<uint8_t>(lang)]; }

const char* Messages::chipModelLabel(Language lang) { return STR_CHIP_MODEL[static_cast<uint8_t>(lang)]; }
const char* Messages::deviceModelLabel(Language lang) { return STR_DEVICE_MODEL[static_cast<uint8_t>(lang)]; }
const char* Messages::chipTempLabel(Language lang) { return STR_CHIP_TEMP[static_cast<uint8_t>(lang)]; }
const char* Messages::cpuFreqLabel(Language lang) { return STR_CPU_FREQ[static_cast<uint8_t>(lang)]; }
const char* Messages::sdkVersionLabel(Language lang) { return STR_SDK_VERSION[static_cast<uint8_t>(lang)]; }
const char* Messages::firmwareVersionLabel(Language lang) { return STR_FIRMWARE_VERSION[static_cast<uint8_t>(lang)]; }
const char* Messages::uptimeLabel(Language lang) { return STR_UPTIME[static_cast<uint8_t>(lang)]; }
const char* Messages::systemTimeLabel(Language lang) { return STR_SYSTEM_TIME[static_cast<uint8_t>(lang)]; }
const char* Messages::resetReasonLabel(Language lang) { return STR_RESET_REASON[static_cast<uint8_t>(lang)]; }
const char* Messages::cycleCountLabel(Language lang) { return STR_CYCLE_COUNT[static_cast<uint8_t>(lang)]; }

const char* Messages::totalHeapLabel(Language lang) { return STR_TOTAL_HEAP[static_cast<uint8_t>(lang)]; }
const char* Messages::freeHeapLabel(Language lang) { return STR_FREE_HEAP[static_cast<uint8_t>(lang)]; }
const char* Messages::minFreeHeapLabel(Language lang) { return STR_MIN_FREE_HEAP[static_cast<uint8_t>(lang)]; }
const char* Messages::maxAllocHeapLabel(Language lang) { return STR_MAX_ALLOC_HEAP[static_cast<uint8_t>(lang)]; }

const char* Messages::psramStatusLabel(Language lang) { return STR_PSRAM_STATUS[static_cast<uint8_t>(lang)]; }
const char* Messages::notPresentText(Language lang) { return STR_NOT_PRESENT[static_cast<uint8_t>(lang)]; }
const char* Messages::presentText(Language lang) { return STR_PRESENT[static_cast<uint8_t>(lang)]; }
const char* Messages::totalPsramLabel(Language lang) { return STR_TOTAL_PSRAM[static_cast<uint8_t>(lang)]; }
const char* Messages::freePsramLabel(Language lang) { return STR_FREE_PSRAM[static_cast<uint8_t>(lang)]; }
const char* Messages::minFreePsramLabel(Language lang) { return STR_MIN_FREE_PSRAM[static_cast<uint8_t>(lang)]; }
const char* Messages::maxAllocPsramLabel(Language lang) { return STR_MAX_ALLOC_PSRAM[static_cast<uint8_t>(lang)]; }

const char* Messages::flashSizeLabel(Language lang) { return STR_FLASH_SIZE[static_cast<uint8_t>(lang)]; }
const char* Messages::flashSpeedLabel(Language lang) { return STR_FLASH_SPEED[static_cast<uint8_t>(lang)]; }
const char* Messages::sketchSizeLabel(Language lang) { return STR_SKETCH_SIZE[static_cast<uint8_t>(lang)]; }
const char* Messages::freeSketchSpaceLabel(Language lang) { return STR_FREE_SKETCH_SPACE[static_cast<uint8_t>(lang)]; }
const char* Messages::sketchMd5Label(Language lang) { return STR_SKETCH_MD5[static_cast<uint8_t>(lang)]; }
const char* Messages::spiffsHeaderLabel(Language lang) { return STR_SPIFFS_HEADER[static_cast<uint8_t>(lang)]; }
const char* Messages::spiffsTotalLabel(Language lang) { return STR_SPIFFS_TOTAL[static_cast<uint8_t>(lang)]; }
const char* Messages::spiffsUsedLabel(Language lang) { return STR_SPIFFS_USED[static_cast<uint8_t>(lang)]; }
const char* Messages::spiffsFreeLabel(Language lang) { return STR_SPIFFS_FREE[static_cast<uint8_t>(lang)]; }

const char* Messages::wifiModeLabel(Language lang) { return STR_WIFI_MODE[static_cast<uint8_t>(lang)]; }
const char* Messages::wifiStatusLabel(Language lang) { return STR_WIFI_STATUS[static_cast<uint8_t>(lang)]; }
const char* Messages::ipAddressLabel(Language lang) { return STR_IP_ADDRESS[static_cast<uint8_t>(lang)]; }
const char* Messages::subnetMaskLabel(Language lang) { return STR_SUBNET_MASK[static_cast<uint8_t>(lang)]; }
const char* Messages::gatewayLabel(Language lang) { return STR_GATEWAY[static_cast<uint8_t>(lang)]; }
const char* Messages::dns1Label(Language lang) { return STR_DNS1[static_cast<uint8_t>(lang)]; }
const char* Messages::dns2Label(Language lang) { return STR_DNS2[static_cast<uint8_t>(lang)]; }
const char* Messages::macAddressLabel(Language lang) { return STR_MAC_ADDRESS[static_cast<uint8_t>(lang)]; }
const char* Messages::bssidLabel(Language lang) { return STR_BSSID[static_cast<uint8_t>(lang)]; }
const char* Messages::rssiLabel(Language lang) { return STR_RSSI[static_cast<uint8_t>(lang)]; }
const char* Messages::channelLabel(Language lang) { return STR_CHANNEL[static_cast<uint8_t>(lang)]; }
const char* Messages::hostnameLabel(Language lang) { return STR_HOSTNAME[static_cast<uint8_t>(lang)]; }
const char* Messages::connectedClientsLabel(Language lang) { return STR_CONNECTED_CLIENTS[static_cast<uint8_t>(lang)]; }

const char* Messages::ntpLastSyncLabel(Language lang) { return STR_NTP_LAST_SYNC[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpNextSyncLabel(Language lang) { return STR_NTP_NEXT_SYNC[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpSyncInProgressText(Language lang) { return STR_NTP_SYNC_IN_PROGRESS[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpServerLabel(Language lang) { return STR_NTP_SERVER[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpRttLabel(Language lang) { return STR_NTP_RTT[static_cast<uint8_t>(lang)]; }
const char* Messages::ntpOffsetLabel(Language lang) { return STR_NTP_OFFSET[static_cast<uint8_t>(lang)]; }
const char* Messages::hpSyncStatusLabel(Language lang) { return STR_HP_SYNC_STATUS[static_cast<uint8_t>(lang)]; }
const char* Messages::hpSyncDisabledText(Language lang) { return STR_HP_SYNC_DISABLED[static_cast<uint8_t>(lang)]; }

const char* Messages::otaBtn(Language lang) { return STR_OTA_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::documentationBtn(Language lang) { return STR_DOCUMENTATION_BTN[static_cast<uint8_t>(lang)]; }

const char* Messages::languageCode(Language lang) {
  switch (lang) {
  case Language::HU:
    return "hu";
  case Language::EN:
  default:
    return "en";
  }
}
const char* Messages::otaPageTitle(Language lang) { return STR_OTA_PAGE_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::otaSelectFileLabel(Language lang) { return STR_OTA_SELECT_FILE_LABEL[static_cast<uint8_t>(lang)]; }
const char* Messages::otaUploadBtn(Language lang) { return STR_OTA_UPLOAD_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::otaUpdatingTitle(Language lang) { return STR_OTA_UPDATING_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::otaUpdatingText(Language lang) { return STR_OTA_UPDATING_TEXT[static_cast<uint8_t>(lang)]; }
const char* Messages::otaSuccessTitle(Language lang) { return STR_OTA_SUCCESS_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::otaSuccessText(Language lang) { return STR_OTA_SUCCESS_TEXT[static_cast<uint8_t>(lang)]; }
const char* Messages::otaFailedTitle(Language lang) { return STR_OTA_FAILED_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::otaFailedText(Language lang) { return STR_OTA_FAILED_TEXT[static_cast<uint8_t>(lang)]; }
const char* Messages::otaTryAgainBtn(Language lang) { return STR_OTA_TRY_AGAIN_BTN[static_cast<uint8_t>(lang)]; }

const char* Messages::logBtn(Language lang) { return STR_LOG_BTN[static_cast<uint8_t>(lang)]; }
const char* Messages::logPageTitle(Language lang) { return STR_LOG_PAGE_TITLE[static_cast<uint8_t>(lang)]; }
const char* Messages::logRestartedMarker(Language lang) { return STR_LOG_RESTARTED_MARKER[static_cast<uint8_t>(lang)]; }
const char* Messages::logMissedLinesMarker(Language lang) { return STR_LOG_MISSED_LINES_MARKER[static_cast<uint8_t>(lang)]; }
const char* Messages::logLevelLabel(Language lang) { return STR_LOG_LEVEL_LABEL[static_cast<uint8_t>(lang)]; }

const char* Messages::logLevelName(LogLevel level, Language lang) {
  uint8_t l = static_cast<uint8_t>(lang);
  switch (level) {
  case LogLevel::ERROR: return STR_LOG_LEVEL_ERROR[l];
  case LogLevel::WARN:  return STR_LOG_LEVEL_WARN[l];
  case LogLevel::INFO:  return STR_LOG_LEVEL_INFO[l];
  case LogLevel::DEBUG: return STR_LOG_LEVEL_DEBUG[l];
  default:              return "?";
  }
}

const char* Messages::resetReasonText(esp_reset_reason_t reason, Language lang) {
  uint8_t l = static_cast<uint8_t>(lang);
  switch (reason) {
  case ESP_RST_POWERON:   return STR_RST_POWERON[l];
  case ESP_RST_EXT:       return STR_RST_EXT[l];
  case ESP_RST_SW:        return STR_RST_SW[l];
  case ESP_RST_PANIC:     return STR_RST_PANIC[l];
  case ESP_RST_INT_WDT:   return STR_RST_INT_WDT[l];
  case ESP_RST_TASK_WDT:  return STR_RST_TASK_WDT[l];
  case ESP_RST_WDT:       return STR_RST_WDT[l];
  case ESP_RST_DEEPSLEEP: return STR_RST_DEEPSLEEP[l];
  case ESP_RST_BROWNOUT:  return STR_RST_BROWNOUT[l];
  case ESP_RST_SDIO:      return STR_RST_SDIO[l];
  default:                return STR_RST_UNKNOWN[l];
  }
}
