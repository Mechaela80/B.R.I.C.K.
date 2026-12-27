/**
 * @file portal_check.cpp
 * @layer Independent bench checks
 * @brief Test HTTP, confirmations and flash persistence with disposable records.
 * @conventions All requests stay on the ESP32. Never log response bodies.
 */
#ifdef CHECK_PORTAL
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <atomic>
#include "PinMap.h"
#include "control/Profile.h"
#include "comms/Portal.h"

namespace
{
    std::atomic<bool> done;
    int results[20], used;
    String body;
    bool challenge;
    bool persisted;
    String login;

    int request(String input, bool authenticated = true)
    {
        HTTPClient http;
        http.setTimeout(4500);
        http.setConnectTimeout(2500);
        const char *headers[] = {"WWW-Authenticate"};
        http.begin(input.length() ? "http://127.0.0.1/api" : "http://127.0.0.1/");
        http.collectHeaders(headers, 1);
        if (authenticated)
            http.setAuthorization("brick", login.c_str());
        http.addHeader("X-Brick", "1");
        http.addHeader("Content-Type", "application/json");
        int code = input.length() ? http.POST(input) : http.GET();
        if (code == 401)
            challenge = http.header("WWW-Authenticate").startsWith("Digest");
        body = http.getString();
        http.end();
        return code;
    }

    // The client runs between requests. Only this fixture simulates the physical confirmation.
    void exercise(void *)
    {
        const String status = R"({"op":"status"})";
        results[used++] = request("", false);
        results[used++] = body.indexOf("Everyday controls") >= 0;
        results[used++] = request(status, false);
        results[used++] = body.indexOf("\"setup\":true") >= 0;
        Profile::password = login;
        Portal::pairing = "";
        results[used++] = request(status, false);
        results[used++] = challenge;
        results[used++] = request(status);
        results[used++] = request("broken");
        results[used++] = request(R"({"op":"save","timeout":1})");
        results[used++] = request(R"({"op":"book","revision":0})");
        const String change =
            String("{\"op\":\"book\",\"revision\":") + String(Profile::revision) +
            R"(,"book":{"notes":[{"text":"Test planet","pin":true,"at":1700000000}],"events":[]}})";
        results[used++] = request(change);
        Portal::confirm();
        results[used++] = request(R"({"op":"export"})");
        results[used++] = request(change);
        results[used++] = request(change);
        results[used++] = request(R"({"op":"export"})");
        Portal::confirm();
        results[used++] = request(R"({"op":"export"})");
        results[used++] = body.indexOf("Test planet") >= 0 && body.indexOf(login) < 0;
        results[used++] = Profile::privacy(true);
        done = true;
        vTaskDelete(nullptr);
    }
} // namespace

void setup()
{
    Serial.begin(115200);
    pinMode(Pins::MIC_EN, OUTPUT);
    pinMode(Pins::AMP_EN, OUTPUT);
    digitalWrite(Pins::MIC_EN, LOW);
    digitalWrite(Pins::AMP_EN, LOW);
    if (!Profile::begin())
    {
        done = true;
        return;
    }
    persisted = Profile::muted && Profile::book["notes"][0]["text"] == "Test planet";
    login = String(esp_random()) + String(esp_random());
    Portal::begin();
    xTaskCreatePinnedToCore(exercise, "loopback", 16384, nullptr, 1, nullptr, 1);
}

void loop()
{
    if (!done)
    {
        Portal::update(Mode::Sleep);
        delay(2);
        return;
    }
    static bool stopped = false;
    if (!stopped)
    {
        WiFi.mode(WIFI_OFF);
        stopped = true;
    }
    Serial.printf("PORTAL %d", persisted);
    for (int i = 0; i < used; ++i)
        Serial.printf(" %d", results[i]);
    Serial.println();
    delay(1000);
}
#endif
