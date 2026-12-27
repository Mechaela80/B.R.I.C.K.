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
}
