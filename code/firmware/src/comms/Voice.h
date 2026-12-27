#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace Voice
{
    bool begin();
    bool busy();
    enum class Consent
    {
        None,
        Search,
        Memory,
        Allowed
    };
    Consent waiting();
    void confirm();
    void cancel();
    void request(int samples, String localText = "");
    bool ready();
    extern bool noSpeech;
    extern String error;
    extern JsonDocument reply;
    extern int16_t *samplesOut;
    extern int count, rate;
} // namespace Voice
