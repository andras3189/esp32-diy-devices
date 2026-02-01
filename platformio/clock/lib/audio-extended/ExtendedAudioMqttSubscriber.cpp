#include "ExtendedAudioMqttSubscriber.h"

ExtendedAudioMqttSubscriber::ExtendedAudioMqttSubscriber(MqttModule& mqttModule, ExtendedAudioModule& audioModule, const char* baseTopic,
const char* openAiApiKey)
    : AudioMqttSubscriber(mqttModule, audioModule, baseTopic),
      _extendedAudioModule(audioModule),
      _openAiApiKey(openAiApiKey) {

  snprintf(_playSpeechOpenAiTopic, sizeof(_playSpeechOpenAiTopic), "%s/%s", _baseTopic, "command/audio/playSpeechOpenAi");

  _topics[_topicCount++] = _playSpeechOpenAiTopic;
}

void ExtendedAudioMqttSubscriber::mqttCallback(char* topic, byte* payload, unsigned int length) {
  AudioMqttSubscriber::mqttCallback(topic, payload, length);

  if (strcmp(topic, _playSpeechOpenAiTopic) == 0) {
    if (length == 0) {
      return;
    }

    const size_t maxLength = 256;
    if (length >= maxLength) {
      Serial.println("Error: Play audio: Text too long");
      return;
    }

    char text[maxLength];
    memcpy(text, payload, length);
    text[length] = '\0';

    Serial.print("Reading text: ");
    Serial.println(text);

    _extendedAudioModule.playSpeechOpenAi(_openAiApiKey, text);
  }
}
