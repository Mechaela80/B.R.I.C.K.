/**
 * @file Profile.cpp
 * @layer Control
 * @brief Keep credentials outside portable memories. Each save replaces one NVS value.
 */
#include "Profile.h"
#include <Preferences.h>
#include <time.h>

namespace Profile
{
    Preferences store;
    JsonDocument settings, book;
    String ssid, wifiPass, password, key, searchKey, notice;
    bool muted, welcome;
    uint32_t revision;

    void applyClock()
    {
        int minutes = settings["zone"] | -300;
        configTime(minutes * 60, 0, "pool.ntp.org", "time.google.com");
    }

    bool begin()
    {
#ifdef CHECK_PORTAL
        constexpr auto profileName = "brick_http_test";
#else
        constexpr auto profileName = "brick";
#endif
        if (!store.begin(profileName, false, "brickdata"))
            return false;
        revision = esp_random();
        JsonDocument secrets;
        if (deserializeJson(secrets, store.getString("access", "{}")))
            return false;
        ssid = secrets["ssid"] | "";
        wifiPass = secrets["wifi"] | "";
        password = secrets["password"] | "";
        key = secrets["key"] | "";
        searchKey = secrets["search"] | "";
        muted = store.getBool("muted", false);
        welcome = store.getBool("welcome", false);
        if (deserializeJson(settings, store.getString("settings", "{}")))
            return false;
        size_t bytes = store.getBytesLength("book");
        if (bytes > BOOK_LIMIT)
            return false;
        if (bytes)
        {
            auto copy = (char *)ps_malloc(bytes);
            bool loaded = copy && store.getBytes("book", copy, bytes) == bytes &&
                          !deserializeJson(book, static_cast<const char *>(copy), bytes);
            free(copy);
            if (!loaded)
                return false;
        }
        if (!book["notes"].is<JsonArray>())
            book["notes"].to<JsonArray>();
        if (!book["events"].is<JsonArray>())
            book["events"].to<JsonArray>();
        return !book.overflowed();
    }

    bool save(const char *slot, JsonDocument &data)
    {
        bool notebook = strcmp(slot, "book") == 0;
        if (data.overflowed() || measureJson(data) > (notebook ? BOOK_LIMIT : 3500))
            return false;
        String json;
        serializeJson(data, json);
        if (json.length() != measureJson(data))
            return false;
        if (!notebook)
            return store.putString(slot, json) == json.length();
        if (store.putBytes(slot, json.c_str(), json.length()) != json.length())
            return false;
        ++revision;
        return true;
    }

    bool credentials(String network, String wifi, String login, String token, String search)
    {
        JsonDocument access;
        access["ssid"] = network;
        access["wifi"] = wifi;
        access["password"] = login;
        access["key"] = token;
        access["search"] = search;
        return save("access", access);
    }

    bool privacy(bool on)
    {
        muted = on;
        return store.putBool("muted", on);
    }

    bool setWelcome(bool on)
    {
        welcome = on;
        return store.putBool("welcome", on);
    }

    bool reset()
    {
        return store.clear();
    }

    // ponytail: Small local notebook. Rank by overlapping words, pin and age until embeddings fit.
    String context(const String &query, const JsonDocument &snapshot)
    {
        String words = query;
        words.toLowerCase();
        String result;
        int best[3] = {};
        String matches[3];
        for (JsonObjectConst note : snapshot["notes"].as<JsonArrayConst>())
        {
            String original = note["text"] | "";
            String text = original;
            text.toLowerCase();
            int hits = 0;
            for (unsigned int i = 0; i < words.length();)
            {
                unsigned int start = i;
                while (i < words.length() && isAlphaNumeric(words[i]))
                    ++i;
                if (i - start > 3 && text.indexOf(words.substring(start, i)) >= 0)
                    ++hits;
                ++i;
            }
            if (!hits)
                continue;
            int score =
                hits * 10 + (note["pin"] == true ? 3 : 0) + (time(nullptr) - (note["at"] | 0L) < 604800);
            for (int i = 0; i < 3; ++i)
            {
                if (score <= best[i])
                    continue;
                for (int j = 2; j > i; --j)
                {
                    best[j] = best[j - 1];
                    matches[j] = matches[j - 1];
                }
                best[i] = score;
                matches[i] = original;
                break;
            }
        }
        for (String &s : matches)
            if (s.length())
                result += "\n" + s;
        return result;
    }

    // Keep the owner's slider choices separate from gradual learned offsets.
    String mood()
    {
        time_t now = time(nullptr);
        struct tm local;
        localtime_r(&now, &local);
        int hours = (now - (book["lastChat"] | int64_t(now))) / 3600;
        if (local.tm_hour >= 22 || local.tm_hour < 7)
            return "sleepy";
        if (hours > 24)
            return "curious";
        if (hours > 3)
            return "restless";
        return book["mood"] | "cheerful";
    }

    void evolve(const JsonDocument &reply)
    {
        JsonDocument next = book;
        if (!reply["say"].is<const char *>())
            return;
        String emotion = reply["emotion"] | "calm";
        bool changed = time(nullptr) - (book["lastChat"] | 0L) > 1800 || next["mood"] != emotion;
        next["mood"] = emotion;
        next["lastChat"] = time(nullptr);
        for (const char *name : {"curiosity", "friendliness", "playfulness", "energy", "sarcasm"})
        {
            int step = reply["adapt"][name] | 0;
            if (step != 1 && step != -1)
                continue;
            int previous = next["learned"][name] | 0;
            next["learned"][name] = constrain(previous + step, -15, 15);
            changed = true;
        }
        if (changed && save("book", next))
            book = next;
    }

    bool remember(String text, bool pin)
    {
        if (!text.length() || text.length() > 180)
            return false;
        JsonDocument next = book;
        JsonArray notes = next["notes"];
        // Expire unpinned notes after six months without reinforcement.
        for (int i = int(notes.size()) - 1; i >= 0; --i)
        {
            if (notes[i]["pin"] != true && time(nullptr) - (notes[i]["at"] | 0L) > 180L * 86400)
                notes.remove(i);
        }
        size_t index = 0;
        for (JsonObject n : notes)
        {
            if (n["text"] == text)
            {
                pin |= n["pin"] == true;
                notes.remove(index);
                break;
            }
            ++index;
        }
        JsonObject note = notes.add<JsonObject>();
        note["text"] = text;
        note["pin"] = pin;
        note["at"] = time(nullptr);
        if (!save("book", next))
            return false;
        book = next;
        return true;
    }

    bool reminder(String text, uint32_t when)
    {
        if (!text.length() || text.length() > 120 || when <= time(nullptr))
            return false;
        JsonDocument next = book;
        JsonObject item = next["events"].add<JsonObject>();
        item["text"] = text;
        item["at"] = when;
        if (!save("book", next))
            return false;
        book = next;
        return true;
    }

    bool due()
    {
        bool ring = false;
        notice = "";
        for (JsonObject item : book["events"].as<JsonArray>())
        {
            if ((item["at"] | 0L) > time(nullptr))
                continue;
            notice = item["text"] | "";
            if (item["shown"] != true)
            {
                item["shown"] = true;
                ring = true;
            }
        }
        if (ring)
            save("book", book);
        return ring;
    }
} // namespace Profile
