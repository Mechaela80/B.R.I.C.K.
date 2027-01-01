# B.R.I.C.K. firmware

Open this folder in PlatformIO. The target is the custom ESP32-S3-WROOM-1-N16R8 head. All six environments use the same partition table, native USB and the Arduino framework on pioarduino 61.04.00. No filesystem upload or OTA service is needed.

[Preview the controls](web/index.html) by opening the file in a browser. File mode never connects to a robot. [First use](FIRST_USE.md) is for the recipient.

[Phase 2 results](TEST_RESULTS.md) · Run all offline checks with `python3 test/preflight.py`. The probe and portal_check environments are bench fixtures only.

## Bench order

1. Check the [C.2 harness table](../../B.R.I.C.K_body_interface/review/README.md). The body has one nine-pin J2. The head has J1 and J2. Check continuity with power off. Leave the servo unplugged for USB programming.
2. Flash **face**. Check the image orientation, brightness and touch values with and without the hat. A tap should draw hearts. If needed, change rotation and touch ratios in `src/drivers/Head.cpp`. BOOT also works as a button **after** boot. For download recovery hold BOOT, press and release EN, then release BOOT.
3. Flash **audio** with the speaker connected. This local test turns on the microphone after a quiet chirp. Say a few words and pause for playback. Check the idle and speaking levels on USB serial. The starting threshold is 360. The mic and amp share a 16 kHz clock with two 32-bit slots. Check left-channel audio and gain on the actual assembly.
4. Flash **diagnostics**. Check USB serial at 115200 for boot, PSRAM, Wi-Fi, touch and mic readings. Send `f` for hearts, `a` for a chirp, `m` for wake training and `s` for a tilt if motion is enabled. The menu is absent in **brick**. Try the complete setup and one real conversation, then test mute through a power cycle. Use an account you control, never publish keys, and reset before gifting.
5. Head movement is enabled by default (`motion: true`), centered at `1500 µs` with a `±380 µs` range (`1120–1880 µs`) and tone-driven varied tilts during conversation. Before running loaded motion on a fresh build, verify the body supply with the actual servo and check the mechanism, wires, and hat at both limits. Always unplug the servo before USB programming. Check Wi-Fi, speech, and motion together under load.
6. Flash **brick**. Download a backup before updates. Use normal PlatformIO upload with the same partition layout. Erase-flash and factory reset remove personal data. Check a cold boot and reconnection, disconnect the router and verify recovery, then repeat first use from a cleared profile.

Run the following inside this folder. Replace the environment name for each step.

```sh
~/.platformio/penv/bin/pio run -e face -t upload
~/.platformio/penv/bin/pio device monitor -b 115200
```

## Where things live

| File | Responsibility |
| --- | --- |
| include/PinMap.h | All 16 head signals |
| include/RobotState.h | Operating modes and gesture timing |
| src/main.cpp | Setup, gesture actions, timed transitions and diagnostics |
| src/drivers | TFT, 11-style expressive eye renderer (`EyeRenderer.h`, `EyeBitmaps.h`), touch, servo, I²S capture and playback |
| src/control | Settings, notebook, clock, learned traits, wake matching |
| src/comms | Captive portal, local API, cloud requests on core 0 |
| web/index.html | Self-contained phone interface embedded by PlatformIO |

## Limits to verify before gifting

- **Gemini Live** (`models/gemini-live-1` over WebSocket) is the default voice provider, using half-duplex noise-gated streaming with built-in Google Search grounding. Free-tier quotas reset per minute and daily at midnight Pacific Time; review [Gemini API terms](https://aistudio.google.com/docs/terms) (free-tier inputs may be used to improve Google products). **Groq** (Whisper, GPT-OSS, Orpheus — check [account limits](https://console.groq.com/docs/rate-limits)) and **OpenAI** (paid; note [scheduled TTS retirement](https://developers.openai.com/api/docs/guides/text-to-speech)) remain available as turn-based alternatives with optional Brave Search. Wait for the **solid LED** before talking; double tap interrupts a reply. There is no acoustic echo cancellation or simultaneous full-duplex barge-in, and no automatic failover between providers.
- The wake experiment compares a single enrolled sound pattern locally. It can miss speech or wake accidentally. Leave it off unless it passes a quiet and noisy room test with the intended speaker. Use touch for the first demo. The robot needs internet and synchronized time for voice.
- Voice services receive speech, the previous exchange, settings relevant to character, the due reminder and up to three keyword-ranked notes. The optional Brave key enables web searches. The model classifies sensitivity. A physical tap is requested for searches and memories it does not label public. Misclassification is possible. There is no speaker authentication. Do not entrust sensitive information to it.
- The 16 KB notebook uses a dedicated 256 KB NVS partition. It stores notes, learned offsets, last mood and one-time reminders. Duplicate notes refresh their timestamp. Unpinned notes older than 180 days are pruned on the next memory write. No embeddings, automatic semantic summaries, recurring calendar sync or voice deletion. Time uses a fixed UTC offset (defaulting to Eastern, `UTC −5:00`). Check it after daylight-saving changes. Timing and alarms depend on power and time sync.
- The controls use local HTTP with Digest login and tap confirmation for sensitive changes. Use a trusted private network. Local traffic and flash storage are not encrypted. Anyone with login access can view notes. A backup is a plain JSON file without credentials. The microphone switch is firmware controlled. Muting cannot retract audio already sent.

## Repeatable checks

```sh
python3 test/pins.py
c++ -std=c++17 -Iinclude test/gestures.cpp -o /tmp/brick-gestures && /tmp/brick-gestures
~/.platformio/penv/bin/pio run -e brick -e diagnostics -e face -e audio
npm install --prefix /tmp/brick-web-check --ignore-scripts playwright-core
NODE_PATH=/tmp/brick-web-check/node_modules node test/browser.cjs
```

The browser test uses Chrome and simulated HTTP responses. It does not exercise the embedded server, Wi-Fi, device timing or paid services.
