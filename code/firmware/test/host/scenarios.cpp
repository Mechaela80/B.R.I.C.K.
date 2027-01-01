#include "Fakes.h"
#include "control/Profile.cpp"
#include "control/Wake.cpp"
#include "drivers/Audio.cpp"
#include "comms/Voice.cpp"
#include "comms/Portal.cpp"
#include "main.cpp"
namespace Head
{
    void begin() {}
    Gesture touch()
    {
        return Gesture::None;
    }
    void render(Mode, const String &, bool, int, const String &) {}
    void motion(bool) {}
    void setAppearance(int, const char *) {}
    void react(String, int, int) {}
} // namespace Head

int api(String input)
{
    Portal::web.input = input;
    Portal::web.code = 0;
    Portal::handle();
    return Portal::web.code;
}

void storage()
{
    using namespace Profile;
    assert(credentials("fixture", "fakewifi", "fakepassword", "fakevoice", "fakesearch"));
    assert(Profile::begin());
    assert(key == "fakevoice" && password == "fakepassword");
    assert(api(R"({"op":"status"})") == 200);
    assert(Portal::web.output.indexOf("Preview") < 0);
    Portal::pairing = "";
    Portal::web.auth = false;
    assert(api(R"({"op":"status"})") == 401);
    Portal::web.auth = true;
    assert(api(R"({"op":"status"})") == 200);
    const auto &status = Portal::web.output;
    assert(status.indexOf("fakevo...") >= 0 && status.indexOf("fakese...") >= 0);
    assert(status.indexOf(key) < 0 && status.indexOf(searchKey) < 0);
    assert(api("bad json") == 400);
    assert(api(R"({"op":"save","brightness":999})") == 400);
    assert(remember("pizza favorite", true));
    assert(remember("pizza favorite", false));
    assert(book["notes"].size() == 1 && book["notes"][0]["pin"] == true);
    assert(context("which pizza", book).indexOf("favorite") >= 0);
    assert(reminder("tea", time(nullptr) + 3));
    assert(!due());
    delay(3000);
    assert(due() && !due());
    assert(privacy(true));
    book.clear();
    muted = false;
    assert(Profile::begin() && muted && book["notes"].size() == 1 && !due());
    assert(privacy(false));
    auto snapshot = Preferences::data;
    assert(api(R"({"op":"book","revision":0})") == 409);
    String invalid = String("{\"op\":\"book\",\"revision\":") + String(revision) + ",\"book\":{}}";
    assert(api(invalid) == 400);
    String exportRequest = R"({"op":"export"})";
    assert(api(exportRequest) == 202);
    Portal::confirm();
    assert(api(R"({"op":"reset"})") == 409);
    delay(25001);
    assert(api(exportRequest) == 202);
    Portal::confirm();
    assert(api(exportRequest) == 200);
    assert(Portal::web.output.indexOf("fake") == -1 && Portal::web.output.indexOf("pizza") >= 0);
    assert(snapshot == Preferences::data);
    std::cout << "PASS RAM persistence, reminders, rejected updates, confirmation and export\n";
}

void feed(int blocks, int amplitude)
{
    for (int i = 0; i < blocks * Audio::FRAME; i++)
    {
        frames.push_back(int32_t(amplitude * sin(i * TWO_PI * 440 / Audio::RATE)));
        frames.push_back(INT32_MAX);
    }
}
void audioTests()
{
    using namespace Audio;
    listen(true);
    feed(100, 0);
    feed(2, 1 << 27);
    feed(40, 0);
    assert(capture(360) == 0 && level == 0);
    feed(6, 1 << 26);
    feed(40, 0);
    feed(800, 1 << 25);
    feed(40, 0);
    uint32_t seed = 42;
    for (int i = 0; i < 250 * FRAME; ++i)
    {
        seed = seed * 1664525U + 1013904223U;
        frames.push_back(int32_t(seed >> 7) - (1 << 24));
        frames.push_back(0);
    }
    feed(40, 0);
    assert(capture(360) == 0 && !capturing());
    feed(4, 1 << 27);
    feed(11, 1 << 30);
    feed(33, 0);
    int n = capture(360);
    assert(n > 0 && n < LIMIT);
    assert(*std::min_element(recording, recording + n) == -32768);
    assert(*std::max_element(recording, recording + n) == 32767);
    feed(4, 1 << 26);
    feed(LIMIT / FRAME - 4, 1 << 25);
    assert(capture(360) == LIMIT);
    assert(Wake::check(recording, RATE, true));
    assert(Wake::check(recording, RATE, false));
    std::fill_n(recording, RATE, 0);
    assert(!Wake::check(recording, RATE, false));
    listen(false);
    play(recording, LIMIT, RATE);
    assert(update(100, 0) && written == LIMIT * 8);
    delay(150);
    assert(!update(100, 0) && !pins[Pins::AMP_EN]);
    std::cout << "PASS silence, bursts, clipped tone, 15s limit, wake template and playback\n";
}

String wav()
{
    uint32_t words[] = {0x46464952, 40,    0x45564157, 0x20746d66, 16, 0x10001,
                        16000,      32000, 0x100002,   0x61746164, 4,  0};
    return String((char *)words, sizeof(words));
}
void workerTurn()
{
    try
    {
        Voice::run(nullptr);
    }
    catch (Yield &)
    {
    }
    assert(Voice::state == Voice::Done);
}
void providers()
{
    for (int status : {401, 429, -11})
    {
        HTTPClient::status = status;
        auto calls = HTTPClient::calls;
        Voice::request(0, "test");
        workerTurn();
        assert(Voice::ready() && Voice::error.length() && !Voice::count && !pins[Pins::AMP_EN]);
        assert(HTTPClient::calls == calls + 1 && Voice::groq);
    }
    HTTPClient::status = 200;
    HTTPClient::payload = "not-json";
    Voice::request(320);
    workerTurn();
    assert(Voice::ready() && Voice::error.length() && Voice::count == 0);
    auto &buf = Voice::buffer;
    buf.size = 0;
    assert(buf.write((uint8_t *)"x", buf.capacity + 1) == 0);
    HTTPClient::payload = wav();
    std::cout << "PASS timeout, 401, 429, malformed transcription and oversized response\n";
}
void startup()
{
    assert(isGemini()); // Gemini Live is the default provider on a fresh profile.
    settings["provider"] = "groq";
    WiFi.online = true;
    settings["greet"] = true;
    Profile::muted = true;
    loop();
    assert(mode == Mode::Sleep && !pins[Pins::MIC_EN]);
    Profile::muted = false;
    settings["routine"] = true;
    settings["bed"] = 0;
    settings["morning"] = 23;
    loop();
    assert(quietHours() && mode == Mode::Sleep && !pins[Pins::MIC_EN]);

    greeted = false;
    settings["routine"] = false;
    loop();
    assert(mode == Mode::Think);
    workerTurn();
    loop();
    assert(mode == Mode::Speak && !pins[Pins::MIC_EN]);
    loop();
    delay(160);
    loop();
    assert(mode == Mode::Listen && pins[Pins::MIC_EN]);
    delay(30001);
    loop();
    assert(mode == Mode::Sleep && !pins[Pins::MIC_EN]);
    settings.remove("greet");
    settings.remove("routine");
    settings.remove("bed");
    settings.remove("morning");
    std::cout << "PASS startup greeting, hands-free reply, timeout, mute and quiet hours\n";
}
void backgroundNoise()
{
    int calls = HTTPClient::calls;
    enter(Mode::Listen);
    frames.clear();
    cursor = 0;
    feed(20, 0);
    feed(150, 1 << 25);
    delay(25000);
    loop();
    assert(mode == Mode::Listen && HTTPClient::calls == calls);
    feed(4, 1 << 27);
    feed(10, 1 << 26);
    feed(34, 0);
    loop();
    assert(mode == Mode::Think);
    HTTPClient::payload = R"({"text":"Thanks","segments":[{"text":"Thanks","no_speech_prob":0.96}]})";
    workerTurn();
    loop();
    assert(mode == Mode::Listen && !pins[Pins::AMP_EN] && HTTPClient::calls == calls + 1);
    delay(5001);
    feed(10, 0);
    feed(3, 1 << 26);
    loop();
    assert(mode == Mode::Sleep && !pins[Pins::MIC_EN]);
    HTTPClient::payload = wav();
    std::cout << "PASS steady noise, false transcript, brief burst and original sleep deadline\n";
}
void cycles()
{
    WiFi.online = true;
    loop();
    assert(mode == Mode::Sleep);
    for (int i = 0; i < 100; i++)
    {
        int seconds = i % 2 ? 10 : 30;
        if (i)
            settings["timeout"] = seconds;
        handleGesture(Gesture::Tap);
        assert(mode == Mode::Think);
        workerTurn();
        conversation(false);
        assert(mode == Mode::Speak && pins[Pins::AMP_EN]);
        handleGesture(Gesture::Double);
        conversation(false);
        assert(mode == Mode::Listen && pins[Pins::MIC_EN] && !pins[Pins::AMP_EN]);
        delay(seconds * 1000 - 1);
        conversation(false);
        assert(mode == Mode::Listen);
        delay(2);
        conversation(false);
        assert(mode == Mode::Sleep && !pins[Pins::MIC_EN]);
        handleGesture(Gesture::Tap);
        assert(mode == Mode::Think);
        workerTurn();
        handleGesture(Gesture::Privacy);
        int calls = HTTPClient::calls;
        handleGesture(Gesture::Tap);
        conversation(false);
        assert(Profile::muted && mode == Mode::Sleep && !pins[Pins::MIC_EN] && !pins[Pins::AMP_EN]);
        assert(HTTPClient::calls == calls && !Voice::busy());
        handleGesture(Gesture::Privacy);
    }
    handleGesture(Gesture::Tap);
    WiFi.online = false;
    loop();
    workerTurn();
    WiFi.online = true;
    loop();
    assert(mode == Mode::Sleep && !pins[Pins::AMP_EN]);
    std::cout << "PASS 100 wake, interrupt, timeout, mute and late completion cycles plus Wi-Fi loss\n";
}
// Real coordinator and JSON processing. One test turn every ten simulated seconds.
void soak()
{
    uint32_t start = tick;
    int calls = HTTPClient::calls;
    for (int turn = 0; turn < 60; ++turn)
    {
        uint32_t at = tick;
        handleGesture(Gesture::Tap);
        workerTurn();
        conversation(false);
        assert(mode == Mode::Speak);
        loop();
        delay(160);
        loop();
        assert(mode == Mode::Listen);
        frames.clear();
        cursor = 0;
        feed(20, 0);
        feed(4, 1 << 26);
        feed(21, 1 << 25);
        feed(34, 0);
        loop();
        assert(mode == Mode::Think);
        HTTPClient::replies = {
            wav(),
            R"({"choices":[{"message":{"content":"{\"say\":\"Hello\",\"emotion\":\"happy\",\"volume\":35}"}}]})",
            R"({"text":"Say hello","segments":[{"text":"Say hello","no_speech_prob":0.01}]})"};
        workerTurn();
        loop();
        assert(HTTPClient::replies.empty() && mode == Mode::Speak && settings["volume"] == 35);
        loop();
        delay(160);
        loop();
        assert(mode == Mode::Listen);
        sleepNow();
        while (tick - at < 10000)
            loop();
    }
    assert(tick - start >= 600000 && HTTPClient::calls - calls == 240);
    std::cout << "PASS 600 simulated seconds, 60 round trips, 240 mocked requests\n";
}

int main()
{
    std::cout << std::unitbuf;
    setup();
    assert(Portal::pairing.length() == 8 && Portal::pairing.find_first_not_of("0123456789") == String::npos);
    storage();
    audioTests();
    providers();
    startup();
    backgroundNoise();
    cycles();
    soak();
    WiFi.online = false;
    Portal::update(Mode::Offline);
    delay(9999);
    Portal::update(Mode::Offline);
    assert(WiFi.retries == 0);
    delay(1);
    Portal::update(Mode::Offline);
    assert(WiFi.retries == 1);
    delay(10000);
    Portal::update(Mode::Offline);
    assert(WiFi.retries == 2 && Portal::pairing.isEmpty());
    WiFi.online = true;
    Portal::update(Mode::Sleep);
    delay(30001);
    Portal::update(Mode::Sleep);
    assert(Portal::started && Portal::pairing.isEmpty());
    WiFi.online = false;
    Portal::update(Mode::Offline);
    delay(30000);
    Portal::update(Mode::Offline);
    assert(!Portal::started && Portal::pairing.length() == 8);
    std::cout << "PASS Wi-Fi retry, reconnection and hotspot fallback\n";
    for (unsigned n : {43, 45, 46, 47})
    {
        HTTPClient::payload = wav().substr(0, n);
        Voice::request(0, "test");
        workerTurn();
        assert(Voice::ready() && Voice::error.length() && !Voice::count);
    }
    String bad = wav();
    bad[40] = 6;
    HTTPClient::payload = bad;
    Voice::request(0, "test");
    workerTurn();
    assert(Voice::ready() && !Voice::count);
    memset(&bad[4], 255, 4);
    memset(&bad[40], 255, 4);
    HTTPClient::payload = bad;
    Voice::request(0, "test");
    workerTurn();
    assert(Voice::ready() && Voice::count == 2);
    std::cout << "PASS truncated WAV rejection\n";
    // Noise-gated streaming capture tests for Gemini Live.
    {
        Audio::listen(false);
        Audio::listen(true);
        frames.clear();
        cursor = 0;
        // 1) Settle + steady constant-amplitude hum + short bang + high-ZCR hiss must NOT trigger.
        feed(12, 0);
        feed(25, 1 << 25); // constant hum
        feed(2, 1 << 27);  // brief 40 ms click
        feed(10, 0);
        uint32_t seed = 99;
        for (int i = 0; i < 25 * Audio::FRAME; ++i)
        {
            seed = seed * 1664525U + 1013904223U;
            // High-frequency alternating hiss (high ZCR)
            int32_t s = ((i & 1) ? 1 : -1) * int32_t((seed >> 8) & 0x03ffffff);
            frames.push_back(s);
            frames.push_back(0);
        }
        feed(10, 0);
        Audio::StreamChunk ch;
        assert(!Audio::streamCapture(360, ch) && !Audio::capturing());

        // 2) Modulated speech-like burst followed by silence MUST start, stream, and end cleanly.
        for (int b = 0; b < 14; ++b)
            feed(1, (b % 2 ? 1 << 26 : 1 << 28));
        feed(35, 0);
        bool sawStart = false, sawEnd = false;
        size_t totalSamples = 0;
        while (Audio::streamCapture(360, ch))
        {
            if (ch.started)
                sawStart = true;
            totalSamples += ch.count;
            if (ch.ended)
                sawEnd = true;
        }
        assert(sawStart && sawEnd && totalSamples > Audio::FRAME * 14 && !Audio::capturing());
        std::cout << "PASS Gemini noise-gated streaming capture\n";
    }
    // End-to-end Gemini Live WebSocket handshake, setup, audio streaming, and tool calls.
    {
        auto pushWs = [](uint8_t op, const std::string &payload) {
            NetworkClientSecure::wsRx.push_back(0x80 | op);
            if (payload.size() < 126)
                NetworkClientSecure::wsRx.push_back(uint8_t(payload.size()));
            else
            {
                NetworkClientSecure::wsRx.push_back(126);
                NetworkClientSecure::wsRx.push_back(uint8_t((payload.size() >> 8) & 0xff));
                NetworkClientSecure::wsRx.push_back(uint8_t(payload.size() & 0xff));
            }
            NetworkClientSecure::wsRx.insert(NetworkClientSecure::wsRx.end(), payload.begin(),
                                             payload.end());
        };
        auto decodeClientFrames = []() {
            std::vector<std::string> out;
            const auto &tx = NetworkClientSecure::wsTx;
            std::string raw(tx.begin(), tx.end());
            size_t pos = raw.find("\r\n\r\n");
            assert(pos != std::string::npos);
            assert(raw.find("BidiGenerateContent?key=") != std::string::npos);
            pos += 4;
            while (pos + 2 <= tx.size())
            {
                uint8_t op = tx[pos] & 0x0f;
                bool masked = (tx[pos + 1] & 0x80) != 0;
                assert(masked);
                size_t len = tx[pos + 1] & 0x7f;
                pos += 2;
                if (len == 126)
                {
                    len = (size_t(tx[pos]) << 8) | tx[pos + 1];
                    pos += 2;
                }
                else if (len == 127)
                {
                    len = 0;
                    for (int i = 0; i < 8; ++i)
                        len = (len << 8) | tx[pos + i];
                    pos += 8;
                }
                uint8_t mask[4];
                memcpy(mask, tx.data() + pos, 4);
                pos += 4;
                std::string body(len, '\0');
                for (size_t i = 0; i < len; ++i)
                    body[i] = char(tx[pos + i] ^ mask[i & 3]);
                pos += len;
                if (op == 0x01 || op == 0x02)
                    out.push_back(body);
            }
            return out;
        };
        NetworkClientSecure::wsTx.clear();
        NetworkClientSecure::wsRx.clear();
        NetworkClientSecure::wsRxPos = 0;
        const char *handshake = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n\r\n";
        NetworkClientSecure::wsRx.insert(NetworkClientSecure::wsRx.end(), handshake,
                                         handshake + strlen(handshake));
        pushWs(0x02, R"({"setupComplete":{}})");
        pushWs(0x02,
               R"({"toolCall":{"functionCalls":[{"id":"c1","name":"react","args":{"emotion":"happy","intensity":90,"tilt":1}},{"id":"c2","name":"remember","args":{"text":"likes tea","publicMemory":true,"pin":true}}]}})");
        int16_t pcm[4800];
        for (int i = 0; i < 4800; ++i)
            pcm[i] = int16_t(8000 * sin(i * TWO_PI * 440 / 24000.0));
        String b64 = Voice::b64Encode(reinterpret_cast<const uint8_t *>(pcm), sizeof(pcm));
        std::string audioMsg =
            std::string(R"({"serverContent":{"modelTurn":{"parts":[{"inlineData":{"mimeType":"audio/pcm;rate=24000","data":")") +
            b64 + R"("}}]},"turnComplete":true}})";
        pushWs(0x02, audioMsg);
        pushWs(0x08, std::string("\x03\xe8", 2)); // normal close 1000

        Profile::settings["provider"] = "gemini";
        assert(isGemini());
        Voice::liveOpen();
        Voice::liveSpeechStart();
        int16_t micChunk[1600]{};
        Voice::livePushAudio(micChunk, 1600);
        Voice::liveSpeechEnd();
        NetworkClientSecure ws;
        Voice::liveWantOpen.store(true);
        assert(Voice::wsConnect(ws));
        assert(Voice::sendLiveSetup(ws));
        assert(Voice::wsPollMessage(ws) == 1);
        Voice::handleLiveServerMessage(ws);
        assert(Voice::liveReady());
        assert(Voice::drainLiveUpload(ws));
        assert(Voice::wsPollMessage(ws) == 1); // toolCall
        Voice::handleLiveServerMessage(ws);
        assert(Voice::liveTakeActions());
        assert(Voice::reply["emotion"] == "happy" && Voice::reply["remember"] == "likes tea");
        assert(Voice::wsPollMessage(ws) == 1); // audio + turnComplete
        Voice::handleLiveServerMessage(ws);
        assert(Voice::liveSpeaking() && Voice::liveTurnDone());
        size_t beforeWritten = written;
        while (Audio::update(100, 0))
            delay(20);
        assert(written > beforeWritten);
        assert(Voice::wsPollMessage(ws) == -1); // close frame

        auto framesOut = decodeClientFrames();
        assert(framesOut.size() >= 5);
        assert(framesOut[0].find("models/gemini-live-1") != std::string::npos);
        assert(framesOut[0].find("googleSearch") != std::string::npos);
        assert(framesOut[0].find("automaticActivityDetection") != std::string::npos);
        assert(framesOut[1].find("activityStart") != std::string::npos);
        assert(framesOut[2].find("audio/pcm;rate=16000") != std::string::npos);
        assert(framesOut[3].find("activityEnd") != std::string::npos);
        assert(framesOut[4].find("toolResponse") != std::string::npos);
        Voice::liveClose();
        std::cout << "PASS Gemini Live WS handshake, setup, search tool, function calls and 24kHz audio\n";
    }
    // Regression test: odd/short 24 kHz stream lengths must never wrap tail past head and loop.
    {
        for (size_t n : {size_t(1), size_t(2), size_t(3), size_t(4801), size_t(4803), size_t(9601)})
        {
            std::vector<int16_t> samples(n, 4000);
            Audio::startStream(24000);
            assert(Audio::pushStream(samples.data(), samples.size()));
            Audio::endStream();
            size_t before = written;
            int ticks = 0;
            while (Audio::update(100, 0))
            {
                delay(20);
                assert(++ticks < 40);
            }
            size_t bytesWritten = written - before;
            // Expect roughly n * (16/24) frames * 8 bytes/frame, never a 6-second ring wrap (~768 KB).
            assert(bytesWritten < (n * 8 + 4096));
        }
        std::cout << "PASS streaming playback odd-length wraparound regression\n";
    }
    // Verify one-shot welcome greeting flag persists across restart and clears once used.
    {
        Profile::setWelcome(true);
        Profile::welcome = false;
        assert(Profile::begin() && Profile::welcome);
        Profile::settings["provider"] = "groq";
        Profile::settings["greet"] = false;
        Profile::muted = false;
        WiFi.online = true;
        greeted = false;
        mode = Mode::Sleep;
        HTTPClient::status = 200;
        HTTPClient::payload = wav();
        conversation(false);
        assert(mode == Mode::Think && !Profile::welcome);
        workerTurn();
        conversation(false);
        assert(mode == Mode::Speak);
        conversation(false);
        assert(mode == Mode::Listen);
        // Confirm flag stays cleared after next reboot.
        assert(Profile::begin() && !Profile::welcome);
        std::cout << "PASS post-key-save welcome greeting wakes robot once and enters Listen\n";
    }
}
