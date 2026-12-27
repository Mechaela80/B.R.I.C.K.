/**
 * @file probe.cpp
 * @layer Independent bench checks
 * @brief Exercise real allocations, touch, display and local radio without loading owner settings.
 */
#ifdef CHECK_BOARD
#include <WiFi.h>
#include <Preferences.h>
#include "drivers/Audio.h"
#include "drivers/Head.h"
#include "comms/Voice.h"
#include "control/Profile.h"
#include "PinMap.h"

bool audioOK, voiceOK, ramOK, patternOK, stored;
int networks = -2;
unsigned cycles;
uint32_t bootId;

// Check a separate block in addition to the real audio and HTTP allocations.
bool checkRam()
{
    constexpr size_t words = 512 * 1024;
    auto *block = static_cast<volatile uint32_t *>(ps_malloc(words * sizeof(uint32_t)));
    if (!block)
        return false;
    bool valid = true;
    for (uint32_t i = 0; i < words; ++i)
        block[i] = i ^ 0xa55aa55a;
    for (uint32_t i = 0; i < words; ++i)
        if (block[i] != (i ^ 0xa55aa55a))
            valid = false;
    free(const_cast<uint32_t *>(block));
    return valid;
}

void setup()
{
    Serial.begin(115200);
    bootId = esp_random();
    audioOK = Audio::begin();
    voiceOK = Voice::begin();
    Head::begin();
    ramOK = checkRam();
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.scanNetworks(true, false, true);
    // Use only our own scratch namespace. A second boot should see the marker.
    Preferences test;
    if (test.begin("brick_check", false, "brickdata"))
    {
        stored = test.getUInt("marker", 0) == 0x42524943;
        if (!stored)
            test.putUInt("marker", 0x42524943);
        test.end();
    }
    if (audioOK)
    {
        for (int i = 0; i < Audio::RATE; i++)
            Audio::recording[i] = 9000 * sinf(TWO_PI * 440 * i / Audio::RATE);
        patternOK = true;
    }
}

void loop()
{
    static uint32_t last, turn, previous, longestLoop;
    static unsigned loops;
    uint32_t now = millis();
    if (previous) longestLoop = max(longestLoop, now - previous);
    previous = now;
    ++loops;
    Head::touch();
    if (networks < 0)
    {
        networks = WiFi.scanComplete();
        if (networks >= 0)
            WiFi.scanDelete();
    }
    if (now - turn >= 5000 && audioOK)
    {
        turn += 5000;
        // Verify the synthetic audio buffer and recall a synthetic note. Nothing is recorded.
        for (int i = 0; i < Audio::RATE; i++)
            if (Audio::recording[i] != int16_t(9000 * sinf(TWO_PI * 440 * i / Audio::RATE)))
                patternOK = false;
        JsonDocument notes;
        notes["notes"][0]["text"] = "Synthetic speech";
        if (Profile::context("speech", notes).indexOf("Synthetic") < 0)
            patternOK = false;
        JsonDocument envelope;
        envelope["turn"] = ++cycles;
        envelope["text"] = "Synthetic speech";
        String data;
        serializeJson(envelope, data);
        JsonDocument received;
        if (deserializeJson(received, data) || received["turn"] != cycles)
            patternOK = false;
        Head::react(cycles % 2 ? "love" : "happy", 80, 0);
    }
    Head::render(Mode::Listen, "USB check", false, 35);
    if (now - last >= 500)
    {
        uint32_t elapsed = now - last;
        last += elapsed - elapsed % 500;
        Serial.printf("TIMING %u %lu\n", loops, longestLoop);
        loops = longestLoop = 0;
        Serial.printf("PROBE %lu %lu %d %lu %lu %d %d %d %d %d %d %lu %lu %lu %lu %u %d %d\n", bootId,
                      now, int(esp_reset_reason()), ESP.getFlashChipSize(), ESP.getPsramSize(), ramOK,
                      audioOK, voiceOK, patternOK, stored, networks, Head::reading, Head::baseline,
                      ESP.getFreeHeap(), ESP.getFreePsram(), cycles, digitalRead(Pins::MIC_EN),
                      digitalRead(Pins::AMP_EN));
    }
    delay(2);
}
#endif
