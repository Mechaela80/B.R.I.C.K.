/**
 * @file Portal.cpp
 * @layer Communications
 * @brief Protected setup hotspot and owner controls at brick.local.
 * @conventions Sensitive requests must be repeated unchanged after a tap on the head.
 */
#include "Portal.h"
#include "control/Profile.h"
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

extern const char homepage[] asm("_binary_web_index_html_start");

namespace Portal
{
    using namespace Profile;
    WebServer web(80);
    DNSServer dns;
    String prompt, pairing, command, pending;
    bool approved, started;
    uint32_t requested, rebootAt, lastFailure, connectingSince, lastAttempt;
    Mode current;

    bool waiting()
    {
        return pending.length() && millis() - requested < 25000;
    }
    void confirm()
    {
        if (waiting())
            approved = true;
    }

    void send(int code, String text)
    {
        web.send(code, "text/plain; charset=utf-8", text);
    }

    bool allowed(String action)
    {
        if (waiting())
        {
            if (pending != web.arg("plain"))
            {
                send(409, "Another request is waiting. Try again in 25 seconds.");
                return false;
            }
            if (approved)
            {
                pending = "";
                prompt = "";
                return true;
            }
        }
        else
        {
            pending = web.arg("plain");
            prompt = action + "?\nTap to allow";
            approved = false;
            requested = millis();
        }
        send(202, "Tap the top of B.R.I.C.K. to confirm.");
        return false;
    }

    void restart()
    {
        send(200, "Restarting");
        rebootAt = millis() + 850;
    }

    bool validBook(JsonDocument &doc)
    {
        if (!doc["notes"].is<JsonArray>() || !doc["events"].is<JsonArray>() ||
            measureJson(doc) > BOOK_LIMIT)
            return false;
        for (const char *group : {"notes", "events"})
            for (JsonVariant row : doc[group].as<JsonArray>())
            {
                String text = row["text"] | "";
                if (!text.length() || text.length() > 180 || !row["at"].is<uint32_t>())
                    return false;
            }
        return true;
    }

    void status()
    {
        JsonDocument data;
        data["setup"] = bool(pairing.length());
        data["new"] = password.isEmpty();
        data["online"] = WiFi.isConnected();
        data["muted"] = muted;
        data["voiceReady"] = key.length() > 0;
        data["searchReady"] = searchKey.length() > 0;
        if (password.length() && !pairing.length())
        {
            // Never send a complete key, even if someone saved a short value.
            if (key.length() > 6)
                data["voicePreview"] = key.substring(0, 6) + "...";
            if (searchKey.length() > 6)
                data["searchPreview"] = searchKey.substring(0, 6) + "...";
            data["settings"] = settings;
            data["book"] = book;
        }
        data["revision"] = revision;
        const char *labels[] = {"Setup",    "Offline",  "Sleeping", "Listening",
                                "Thinking", "Speaking", "Learning"};
        data["state"] = labels[int(current)];
        String json;
        serializeJson(data, json);
        web.send(200, "application/json", json);
    }

    void handle()
    {
        web.sendHeader("Cache-Control", "no-store");
        if (web.header("X-Brick") != "1" || web.arg("plain").length() > BOOK_LIMIT + 512 || rebootAt)
            return send(400, "Please reopen the page.");
        if (password.length())
        {
            if (lastFailure && millis() - lastFailure < 1200)
                return send(429, "Wait a moment and try again.");
            if (!web.authenticate("brick", password.c_str()))
            {
                if (web.header("Authorization").length())
                    lastFailure = millis();
                return web.requestAuthentication(DIGEST_AUTH, "B.R.I.C.K.",
                                                 "Use brick and your robot password.");
            }
        }
        JsonDocument input;
        if (deserializeJson(input, web.arg("plain")))
            return send(400, "Invalid request.");
        String op = input["op"] | "";
        if (op == "status")
            return status();
        if (pairing.length() && op != "access")
            return send(403, "Connect to Wi-Fi first.");
        if (op == "access")
        {
            if (!pairing.length() && password.isEmpty())
                return send(403, "Use BRICK Setup.");
            String name = input["ssid"] | "", pass = input["wifi"] | "", login = input["password"] | "";
            String api = input["key"] | "", search = input["search"] | "";
            if (!name.length())
            {
                name = ssid;
                pass = wifiPass;
            }
            if (!login.length())
                login = password;
            if (!api.length() && input["clear"] != true)
                api = key;
            if (!search.length() && input["clear"] != true)
                search = searchKey;
            if (!name.length() || name.length() > 32 || pass.length() > 63 ||
                (pass.length() && pass.length() < 8) || login.length() < 10 || login.length() > 64 ||
                api.length() > 300 || search.length() > 300 || api.indexOf('\r') >= 0 ||
                api.indexOf('\n') >= 0 || search.indexOf('\r') >= 0 || search.indexOf('\n') >= 0)
                return send(
                    400,
                    "Check the network name and passwords. Your robot password needs 10 characters.");
            if (!allowed("Save access"))
                return;
            if (!credentials(name, pass, login, api, search))
                return send(507, "Could not save access.");
            if ((input["key"] | String("")).length() > 0 && input["clear"] != true)
                Profile::setWelcome(true);
            return restart();
        }
        if (!password.length())
            return send(403, "Set up your robot first.");
        if (op == "save")
        {
            JsonDocument next = settings;
            for (const char *field :
                 {"energy", "friendliness", "playfulness", "sarcasm", "curiosity", "brightness", "volume",
                  "effect", "timeout", "voice", "zone", "threshold", "bed", "morning"})
            {
                if (!input[field].is<int>())
                    return send(400, "Check the settings and try again.");
                int value = input[field];
                int low = 0, high = 100;
                String f = field;
                if (f == "timeout")
                {
                    low = 10;
                    high = 180;
                }
                if (f == "zone")
                {
                    low = -720;
                    high = 840;
                }
                if (f == "voice")
                    high = 1;
                if (f == "threshold")
                {
                    low = 50;
                    high = 4000;
                }
                if (f == "bed" || f == "morning")
                    high = 23;
                if (f == "brightness")
                    low = 5;
                if (value < low || value > high)
                    return send(400, "A setting is out of range.");
                next[field] = value;
            }
            String owner = input["owner"] | "", provider = input["provider"] | "";
            if (owner.length() > 32 || (provider != "groq" && provider != "openai" && provider != "gemini"))
                return send(400, "Check your name and voice service.");
            bool change = provider != (settings["provider"] | "gemini");
            if (change && key.length())
                return send(400, "Remove the old service keys under Access before changing providers.");
            if ((change || (input["motion"] == true && settings["motion"] == false)) &&
                !allowed("Allow changes"))
                return;
            next["owner"] = owner;
            next["provider"] = provider;
            if (input["robotName"].is<const char *>())
            {
                String rname = input["robotName"] | "";
                rname.trim();
                if (rname.length() > 32)
                    return send(400, "Check the robot name.");
                next["robotName"] = rname;
            }
            if (input["eyeStyle"].is<int>())
            {
                int st = input["eyeStyle"];
                if (st < 0 || st > 10)
                    return send(400, "Eye style is out of range.");
                next["eyeStyle"] = st;
            }
            if (input["eyeColor"].is<const char *>())
            {
                String col = input["eyeColor"] | "";
                bool ok = col.length() == 7 && col[0] == '#';
                for (int i = 1; ok && i < 7; ++i)
                    ok = isxdigit(static_cast<unsigned char>(col[i]));
                if (!ok)
                    return send(400, "Eye color must be a hex color.");
                next["eyeColor"] = col;
            }
            for (const char *field : {"motion", "sounds", "routine", "greet", "wake"})
                next[field] = input[field] == true;
            if (!save("settings", next))
                return send(507, "Settings could not be saved.");
            settings = next;
            applyClock();
        }
        else if (op == "book")
        {
            JsonDocument next;
            if (input["revision"] != revision)
                return send(409, "The notebook changed. Reload before editing to protect new memories.");
            next.set(input["book"]);
            if (!validBook(next))
                return send(400, "Check the backup or shorten the notebook. Limit 16 KB.");
            if (!allowed("Change notebook"))
                return;
            if (!save("book", next))
                return send(507, "Could not save the notebook.");
            book = next;
            return send(200, String(revision));
        }
        else if (op == "export")
        {
            if (!allowed("Export memories"))
                return;
            String json;
            serializeJson(book, json);
            return web.send(200, "application/json", json);
        }
        else if (op == "reset")
        {
            if (!allowed("Erase everything"))
                return;
            if (!Profile::reset())
                return send(507, "Reset failed.");
            return restart();
        }
        else if (op == "smile" || op == "sound" || op == "learn")
        {
            if ((op == "sound" || op == "learn") && current != Mode::Sleep)
                return send(409, "Put B.R.I.C.K. to sleep first by holding his head for 2 seconds.");
            if (op == "learn" && (muted || !allowed("Learn Hey Brick")))
            {
                if (muted)
                    send(409, "Hold the top for 5 seconds to turn the mic back on.");
                return;
            }
            command = op;
        }
        else
            return send(400, "Unknown action.");
        send(200, "Saved");
    }

    void hotspot()
    {
        WiFi.disconnect();
        WiFi.mode(WIFI_AP);
        pairing = String(10000000 + esp_random() % 90000000);
        WiFi.softAP("BRICK Setup", pairing.c_str(), 1, false, 1);
        dns.start(53, "*", WiFi.softAPIP());
        MDNS.begin("brick");
        MDNS.addService("http", "tcp", 80);
    }

    void begin()
    {
#ifdef DIAGNOSTICS
        WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
            Serial.printf("WiFi disconnect %u\n", info.wifi_sta_disconnected.reason);
        }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
#endif
        WiFi.persistent(false);
        if (!ssid.length())
            hotspot();
        else
        {
            WiFi.mode(WIFI_STA);
            // Check all radios advertising the saved network before choosing one.
            WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
            WiFi.setAutoReconnect(true);
            connectingSince = lastAttempt = millis();
            WiFi.begin(ssid.c_str(), wifiPass.c_str());
        }
        const char *headers[] = {"X-Brick"};
        web.collectHeaders(headers, 1);
        web.on("/", HTTP_GET, [] {
            web.sendHeader("X-Frame-Options", "DENY");
            web.sendHeader("Cache-Control", "no-store");
            web.send_P(200, "text/html; charset=utf-8", homepage);
        });
        web.on("/api", HTTP_POST, handle);
        web.onNotFound([] {
            if (pairing.length())
                web.sendHeader("Location", "http://brick.local/");
            send(pairing.length() ? 302 : 404, "Open B.R.I.C.K.");
        });
        web.begin();
    }

    void update(Mode mode)
    {
        current = mode;
        if (rebootAt && int32_t(millis() - rebootAt) >= 0)
            ESP.restart();
        if (!waiting())
        {
            pending = "";
            prompt = "";
        }
        if (!pairing.length() && !started && WiFi.isConnected())
        {
            MDNS.begin("brick");
            MDNS.addService("http", "tcp", 80);
            applyClock();
            started = true;
        }
        if (started && !WiFi.isConnected())
        {
            MDNS.end();
            started = false;
            connectingSince = lastAttempt = millis();
        }
        if (!started && !pairing.length())
        {
            // The core stops auto-retrying after some authentication failures.
            if (millis() - connectingSince >= 30000)
            {
                web.stop();
                hotspot();
                web.begin();
            }
            else if (millis() - lastAttempt >= 10000)
            {
                lastAttempt = millis();
                WiFi.reconnect();
            }
        }
        if (pairing.length())
            dns.processNextRequest();
        web.handleClient();
    }
} // namespace Portal
