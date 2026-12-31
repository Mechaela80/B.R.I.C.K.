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

    // Gemini Live half-duplex streaming session controls.
    void liveOpen(String greeting = "");
    void liveClose();
    void liveSpeechStart();
    void livePushAudio(const int16_t *samples, size_t count);
    void liveSpeechEnd();
    void liveInterrupt();
    bool liveActive();
    bool liveReady();
    bool liveSpeaking();
    bool liveTurnDone();
    bool liveSleepRequested();
    bool liveTakeActions();
    String liveTakeError();

    extern bool noSpeech;
    extern String error;
    extern JsonDocument reply;
    extern int16_t *samplesOut;
    extern int count, rate;
} // namespace Voice
