/**
 * @file bench.cpp
 * @layer Independent bench checks
 * @brief The face test measures touch. The audio test plays a chirp and loops speech back locally.
 */
#if defined(CHECK_FACE) || defined(CHECK_AUDIO)
#include "drivers/Head.h"
#include "drivers/Audio.h"

void setup()
{
    Serial.begin(115200);
#ifdef CHECK_FACE
    Head::begin();
#else
    if (!Audio::begin())
    {
        while (true)
        {
            Serial.println("Audio init failed");
            delay(1000);
        }
    }
    Audio::chirp(330, 660);
#endif
}

void loop()
{
    static uint32_t last;
#ifdef CHECK_FACE
    if (Head::touch() != Gesture::None)
        Head::react("love", 100, 0);
    Head::render(Mode::Listen, "Tap my head", false, 55);
    if (millis() - last > 300)
    {
        Serial.printf("Touch %lu / baseline %lu\n", Head::reading, Head::baseline);
        last = millis();
    }
#else
    if (!Audio::update(15, 0))
    {
        Audio::listen(true);
        int samples = Audio::capture(360);
        if (samples)
        {
            Audio::listen(false);
            Audio::play(Audio::recording, samples, Audio::RATE);
        }
        if (millis() - last > 250)
        {
            Serial.printf("Mic %d\n", Audio::level);
            last = millis();
        }
    }
#endif
    delay(2);
}
#endif
