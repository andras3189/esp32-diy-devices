#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/i2s_std.h>

#include "AudioModule.h"
#include "StandardAudioConfig.h"

class StandardAudioModule : public AudioModule {
public:
    StandardAudioModule(const StandardAudioConfig& config);
    void setup();
    void playFile(const char* path) override;
    void pause() override;
    void stop() override;
    void increaseVolume() override;
    void decreaseVolume() override;
private:
    StandardAudioConfig _config;
    unsigned long _lastPrintLoop = 0;

    i2s_chan_handle_t _txChan;
    TaskHandle_t _audioTaskHandle = NULL;
    volatile bool _playing = false;
    // TODO save volume to preferences
    volatile uint8_t _volume = 1;
    uint8_t *_buf;
    const size_t BUF_SIZE = 1024;
    const uint8_t MAX_VOLUME = 100;
    void audioTask(void* arg);

    static constexpr size_t PATH_MAX_LEN = 64;
    char _pathBuf[PATH_MAX_LEN] = {0};
};
