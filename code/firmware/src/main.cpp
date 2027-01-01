/**
 * @file main.cpp
 * @layer Application coordinator
 * @brief Coordinate the face, touch gestures, reminders and turn-based conversations.
 * @uses Head and Audio on the main loop. Voice handles HTTPS on core 0.
 */
#include <Arduino.h>
#include <WiFi.h>
#include "PinMap.h"
#include "control/Profile.h"
#include "control/Wake.h"
#include "drivers/Head.h"
#include "drivers/Audio.h"
#include "comms/Voice.h"
#include "comms/Portal.h"

using Profile::settings;
Mode mode = Mode::Offline;
bool audioOK, voiceOK, greeted, liveTurnComplete;
uint32_t since, messageAt;
String message;

bool isGemini()
{
    return String(settings["provider"] | "gemini") == "gemini";
}

void show(String text)
{
    message = text;
    messageAt = millis();
}

void enter(Mode next)
{
    if (audioOK)
    {
        Audio::stop();
        Audio::listen(false);
    }
    mode = next;
    if (next == Mode::Listen || next == Mode::Learn)
        since = millis();
}

void sleepNow()
{
    Voice::cancel();
    Voice::liveClose();
    liveTurnComplete = false;
    enter(Mode::Sleep);
    Head::react("calm", 0, 0);
}

String robotName()
{
    String n = settings["robotName"] | "";
    n.trim();
    return n.length() ? n : String("Brick");
}

void wakeUp(bool acknowledge)
{
    if (Profile::muted)
        return show("Mic off: hold 5s");
    if (!voiceOK)
        return show("Check sound board");
    if (!Profile::key.length())
        return show("Set up voice at\nbrick.local");
    if (Voice::busy())
        return show("One moment");
    if (time(nullptr) < 1700000000)
        return show("Syncing clock");
    message = "";
    if (isGemini())
    {
        liveTurnComplete = false;
        if (acknowledge)
        {
            enter(Mode::Think);
            String who = settings["owner"] | "";
            Voice::liveOpen(
                "[System event: The user just tapped your head to wake you up. Kick off the "
                "conversation yourself with a short, friendly greeting as " + robotName() +
                (who.length() ? " to " + who : String("")) +
                ". Do not respond as if they already spoke to you.]");
        }
        else
        {
            enter(Mode::Listen);
            Voice::liveOpen();
        }
        return;
    }
    if (acknowledge)
    {
        enter(Mode::Think);
        Voice::request(0, random(2) ? "Yeah?" : "What's up?");
    }
    else
        enter(Mode::Listen);
}

// Deliberately restrict what a spoken request can change.
void applyReply()
{
    JsonDocument &reply = Voice::reply;
    Profile::evolve(reply);
    JsonDocument next = settings;
    bool changed = false;
    for (const char *name :
         {"brightness", "volume", "curiosity", "friendliness", "energy", "playfulness", "sarcasm"})
    {
        if (!reply[name].is<int>())
            continue;
        next[name] = constrain(reply[name].as<int>(), 5, 100);
        changed = true;
    }
    if (changed)
    {
        if (Profile::save("settings", next))
            settings = next;
        else
            show("Settings not saved");
    }
    if (reply["remember"].is<const char *>() &&
        !Profile::remember(reply["remember"].as<String>(), reply["pin"] == true))
        show("Note not saved");
    if (reply["reminder"].is<const char *>() &&
        !Profile::reminder(reply["reminder"].as<String>(), reply["at"] | 0U))
        show("Check reminder");
    if (reply["emotion"].is<const char *>())
        Head::react(reply["emotion"] | "calm", reply["intensity"] | 50, reply["tilt"] | 0);
}

bool quietHours();

void handleGesture(Gesture gesture)
{
    if (gesture == Gesture::None)
        return;
    if (gesture == Gesture::Privacy)
    {
        sleepNow();
        if (!Profile::privacy(!Profile::muted))
            show("Save failed");
        else
            show(Profile::muted ? "Mic off" : "Mic on");
        return;
    }
    if (Portal::waiting())
    {
        if (gesture == Gesture::Tap)
            Portal::confirm();
        return;
    }
    if (Voice::waiting() != Voice::Consent::None && gesture == Gesture::Tap)
    {
        Voice::confirm();
        return;
    }
    if (!WiFi.isConnected())
        return;
    if (gesture == Gesture::Sleep)
    {
        sleepNow();
        if (audioOK && settings["sounds"] != false && !quietHours())
            Audio::chirp(660, 240);
    }
    if (gesture == Gesture::Double && (mode == Mode::Speak || mode == Mode::Think))
    {
        if (isGemini())
            Voice::liveInterrupt();
        else
            Voice::cancel();
        liveTurnComplete = false;
        enter(Mode::Listen);
    }
    if (gesture == Gesture::Tap)
    {
        if (mode == Mode::Sleep)
            wakeUp(true);
        else if (mode != Mode::Think)
        {
            static int tapDir = 1;
            Head::react("love", 100, tapDir);
            tapDir = -tapDir;
        }
    }
}

bool quietHours()
{
    struct tm now;
    if (settings["routine"] != true || !getLocalTime(&now, 0))
        return false;
    int bed = settings["bed"] | 22, wake = settings["morning"] | 8;
    return bed > wake ? now.tm_hour >= bed || now.tm_hour < wake
                      : now.tm_hour >= bed && now.tm_hour < wake;
}

void conversation(bool playing)
{
    if (isGemini())
    {
        String err = Voice::liveTakeError();
        if (err.length())
        {
            show(err);
            sleepNow();
            return;
        }
        if (Voice::liveTakeActions())
            applyReply();
        if (mode == Mode::Think)
        {
            if (Voice::liveSpeaking())
            {
                Audio::listen(false);
                mode = Mode::Speak;
            }
            else if (Voice::liveTurnDone())
            {
                if (Voice::liveSleepRequested())
                    sleepNow();
                else
                    enter(Mode::Listen);
                return;
            }
            else if (!Voice::liveActive())
            {
                sleepNow();
                return;
            }
        }
        if (mode == Mode::Speak)
        {
            if (Voice::liveTurnDone())
                liveTurnComplete = true;
            if (!playing && (liveTurnComplete || !Voice::liveActive()))
            {
                liveTurnComplete = false;
                if (Voice::liveSleepRequested())
                    sleepNow();
                else
                    enter(Mode::Listen);
            }
        }
        if (mode == Mode::Think || mode == Mode::Speak || Profile::muted)
            return;
        if (!greeted && time(nullptr) > 1700000000 && mode == Mode::Sleep)
        {
            greeted = true;
            String name = settings["owner"] | "";
            if (Profile::welcome && Profile::key.length())
            {
                Profile::setWelcome(false);
                liveTurnComplete = false;
                enter(Mode::Think);
                Voice::liveOpen(
                    "[System event: Your voice setup just finished and you restarted. Introduce "
                    "yourself warmly and briefly as " + robotName() + " to " +
                    (name.length() ? name : String("your friend")) +
                    " and invite them to chat.]");
                return;
            }
            if (settings["greet"] == true && Profile::key.length() && !quietHours())
            {
                liveTurnComplete = false;
                enter(Mode::Think);
                Voice::liveOpen(
                    "[System event: You just powered on and connected. Start off with a short, "
                    "warm greeting as " + robotName() + " to " +
                    (name.length() ? name : String("your friend")) + ".]");
                return;
            }
        }
        if (mode == Mode::Learn || mode == Mode::Sleep)
        {
            bool wakeEnabled = settings["wake"] == true && Wake::trained() && Profile::key.length();
            Audio::listen(!playing && (mode == Mode::Learn || wakeEnabled));
            int samples = Audio::capture(settings["threshold"] | 360);
            if (mode == Mode::Learn)
            {
                if (samples || millis() - since > 9000)
                {
                    show(samples && Wake::check(Audio::recording, samples, true) ? "Phrase saved"
                                                                                 : "Try again");
                    sleepNow();
                }
            }
            else if (samples && Wake::check(Audio::recording, samples, false))
                wakeUp(true);
            return;
        }
        if (mode == Mode::Listen)
        {
            if (!Voice::liveActive())
                Voice::liveOpen();
            bool ready = Voice::liveReady();
            Audio::listen(!playing && ready);
            if (!ready)
                return;
            Audio::StreamChunk chunk;
            if (Audio::streamCapture(settings["threshold"] | 360, chunk))
            {
                since = millis();
                if (chunk.started)
                    Voice::liveSpeechStart();
                if (chunk.count)
                    Voice::livePushAudio(chunk.samples, chunk.count);
                if (chunk.ended)
                {
                    Voice::liveSpeechEnd();
                    liveTurnComplete = false;
                    enter(Mode::Think);
                }
            }
            else if (!Audio::capturing() && millis() - since > 1000U * (settings["timeout"] | 30))
                sleepNow();
        }
        return;
    }

    bool ready = Voice::ready();
    if (ready && mode == Mode::Think)
    {
        if (Voice::error.length())
        {
            show(Voice::error);
            sleepNow();
            return;
        }
        if (Voice::noSpeech)
        {
            // Keep the original deadline even when transcription took several seconds.
            mode = Mode::Listen;
        }
        else
        {
            applyReply();
            enter(Mode::Speak);
            Audio::play(Voice::samplesOut, Voice::count, Voice::rate);
            return;
        }
    }
    if (mode == Mode::Speak && !playing)
    {
        if (Voice::reply["sleep"] == true)
            sleepNow();
        else
            enter(Mode::Listen);
    }
    if (mode == Mode::Think || mode == Mode::Speak || Profile::muted || Voice::busy())
        return;
    if (!greeted && time(nullptr) > 1700000000 && mode == Mode::Sleep)
    {
        greeted = true;
        String name = settings["owner"] | "";
        if (Profile::welcome && Profile::key.length())
        {
            Profile::setWelcome(false);
            enter(Mode::Think);
            Head::react("happy", 90, 1);
            Voice::request(0, name.length()
                                  ? "Hi " + name + "! My voice is all set up and ready to chat. What's on your mind?"
                                  : "Hi there! My voice is all set up and ready to chat. What's on your mind?");
            return;
        }
        if (settings["greet"] == true && Profile::key.length() && !quietHours())
        {
            enter(Mode::Think);
            Voice::request(0, "Hello " + name + "! Brick here. Good to see you again!");
            return;
        }
    }
    bool wakeEnabled = settings["wake"] == true && Wake::trained() && Profile::key.length();
    Audio::listen(!playing && (mode == Mode::Listen || mode == Mode::Learn || wakeEnabled));
    int samples = Audio::capture(settings["threshold"] | 360);
    if (mode == Mode::Learn)
    {
        if (samples || millis() - since > 9000)
        {
            show(samples && Wake::check(Audio::recording, samples, true) ? "Phrase saved" : "Try again");
            sleepNow();
        }
    }
    else if (mode == Mode::Sleep)
    {
        if (samples && Wake::check(Audio::recording, samples, false))
            wakeUp(true);
    }
    else if (samples)
    {
        enter(Mode::Think);
        Voice::request(samples);
    }
    else if (!Audio::capturing() && millis() - since > 1000U * (settings["timeout"] | 30))
        sleepNow();
}

// ---------------------------------
//             Setup
// ---------------------------------
void setup()
{
    Serial.begin(115200);
    // Never start a new profile over an unreadable one.
    if (!Profile::begin())
    {
        Head::begin();
        while (true)
        {
            Head::render(Mode::Offline, "Storage error", true, 55);
            delay(100);
        }
    }
    Wake::begin();
    audioOK = Audio::begin();
    voiceOK = audioOK && Voice::begin();
    Head::begin();
    Portal::begin();
}

// ---------------------------------
//            Main loop
// ---------------------------------
void loop()
{
    Portal::update(mode);
    bool online = WiFi.isConnected();
    if (!online)
    {
        if (mode != Mode::Offline && mode != Mode::Setup)
            sleepNow();
        mode = Portal::pairing.length() ? Mode::Setup : Mode::Offline;
        Voice::ready();
    }
    else if (mode == Mode::Offline || mode == Mode::Setup)
        enter(Mode::Sleep);

    Gesture gesture = Head::touch();
    handleGesture(gesture);
    Head::motion(online && settings["motion"] != false);
    Head::setAppearance(settings["eyeStyle"] | 0, settings["eyeColor"] | "#33f7ff");
    if (Portal::command == "smile")
    {
        static bool heartNext = false;
        Head::react(heartNext ? "love" : "happy", 95, heartNext ? -1 : 1);
        heartNext = !heartNext;
    }
    if (Portal::command == "sound" && audioOK && mode == Mode::Sleep)
        Audio::chirp(440, 930);
    if (Portal::command == "learn" && voiceOK && online && !Voice::busy() && !Profile::muted)
        enter(Mode::Learn);
    Portal::command = "";
    static uint32_t checkAt;
    if (online && millis() - checkAt > 1000)
    {
        checkAt = millis();
        if (Profile::due() && mode == Mode::Sleep && audioOK && settings["sounds"] != false &&
            !quietHours())
            Audio::chirp(660, 1050);
    }
    bool playing = audioOK && Audio::update(settings["volume"] | 28, settings["effect"] | 0);
    if (voiceOK && online)
        conversation(playing);

    String text;
    if (mode == Mode::Offline)
        text = "Finding Wi-Fi";
    else if (mode == Mode::Learn)
        text = "Say Hey Brick";
    else if (mode == Mode::Listen && isGemini() && !Voice::liveReady())
        text = "Connecting";
    else if (mode == Mode::Sleep && Profile::notice.length())
        text = Profile::notice;
    if (message.length() && millis() - messageAt < 4500)
        text = message;
    if (Voice::waiting() == Voice::Consent::Search)
        text = "Personal search?\nTap to allow";
    if (Voice::waiting() == Voice::Consent::Memory)
        text = "Save memory?\nTap to allow";
    if (Portal::waiting())
        text = Portal::prompt;
    Head::render(mode, text, Profile::muted, settings["brightness"] | 60, Portal::pairing);

#ifdef DIAGNOSTICS
    if (Serial.available())
    {
        switch (Serial.read())
        {
        case 'f':
            Head::react("love", 100, 0);
            break;
        case 'a':
            if (audioOK)
                Audio::chirp(420, 840);
            break;
        case 'm':
            if (audioOK && !Profile::muted)
                enter(Mode::Learn);
            break;
        case 's':
            if (settings["motion"] != false)
                Head::react("happy", 100, 1);
            break;

        default:
            Serial.println("f face | a audio | m learn | s tilt if enabled");
        }
    }
    static uint32_t report;
    uint32_t elapsed = millis() - report;
    if (elapsed >= 500)
    {
        // Stay on the half-second schedule even when a display update takes time.
        report += elapsed - elapsed % 500;
        Serial.printf("Network %d %d %d %d %d %d\n", bool(Profile::ssid.length()),
                      bool(Profile::wifiPass.length()), bool(Profile::password.length()),
                      int(WiFi.status()), bool(Portal::pairing.length()), WiFi.RSSI());
        Serial.printf("Touch %lu / %lu  Mic %d  I2S %d  Wi-Fi %d  PSRAM %lu  Flash %lu\n", Head::reading,
                      Head::baseline, Audio::level, audioOK, online, ESP.getPsramSize(),
                      ESP.getFlashChipSize());
    }
#endif
    delay(2);
}
