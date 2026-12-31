#pragma once
#include <ArduinoJson.h>
#include <Arduino.h>

namespace Profile
{
    extern JsonDocument settings, book;
    extern String ssid, wifiPass, password, key, searchKey;
    extern bool muted, welcome;
    extern uint32_t revision;
    constexpr size_t BOOK_LIMIT = 16384;
    String mood();
    void evolve(const JsonDocument &reply);
    extern String notice;
    bool begin();
    bool save(const char *slot, JsonDocument &data);
    bool credentials(String network, String wifi, String login, String token, String search);
    bool privacy(bool on);
    bool setWelcome(bool on);
    bool reset();
    String context(const String &query, const JsonDocument &snapshot);
    bool remember(String text, bool pin);
    bool reminder(String text, uint32_t when);
    bool due();
    void applyClock();
} // namespace Profile
