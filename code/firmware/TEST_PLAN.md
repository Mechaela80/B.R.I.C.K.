# B.R.I.C.K. firmware acceptance plan

Goal — prove a friend can set up, wake, talk to, mute and restart the assembled robot. Prioritize touch wake and one complete voice turn. Treat phrase matching, search and motion as optional until demonstrated.

## 1. Automated checks I can run

**Available now** — from this folder run `python3 test/preflight.py`. Requires the local PlatformIO, C++ compiler, Chrome and Playwright setup documented in README.md. Exit 0 means all host checks passed. The runner opens no serial port.

| Check | Evidence required |
| --- | --- |
| Board mapping | All 16 PinMap entries match U2 pads in the saved PCB. |
| Touch timing | Reject bounce, resolve single and double taps, separate sleep from privacy holds, survive timer wrap. |
| Mock phone and desktop browser | Setup including pending confirmation, settings save, tab widths, notebook save, download and restore preview, no JS exceptions. |
| Four PlatformIO builds | Each command succeeds. Images fit the app slot, partitions match, the exact page appears only in brick and diagnostics, and the menu appears only in diagnostics. |

**Connected board phase** — planned. Re-enumerate the USB device each time. Compare its identity across reconnects and stop on ambiguity or a busy port. Do not select an unrelated USB device. Start with passive serial, DTR and RTS deasserted. Accept only known telemetry fields, discard all other text. A quiet port is inconclusive. The release build has no diagnostic stream.

Before any upload, establish what is running, preserve the original image and data privately if readable, and verify the partition layout. Stop if recovery is uncertain. Never erase flash, overwrite a donor image without a recovery path, enroll over a real wake phrase, move the servo or submit real audio as part of unattended tests. Follow the USB programming conditions in README.md. If the servo is still connected or its state is unknown, defer flashing. Do not cycle through all four images just because they build.

| Test | Proposed method and pass rule |
| --- | --- |
| Hardware baseline | If diagnostics is running, observe 60 seconds after startup. Require 16 MiB flash, 8 MiB PSRAM, I²S initialized, nonzero touch baseline, at least 110 of 120 nominal reports and no USB loss or reset. Summarize min, median and max. Wi-Fi status depends on provisioning. An idle mic reading alone proves nothing. |
| Deterministic device tests | Add a test-only build if needed. Use RAM fixtures and a fake clock. Inject known tap traces and 100 wake, interrupt, timeout and mute sequences. Require expected state after every event, no mic enable or new submissions while muted, and no delayed playback after cancellation. Test the 30-second default and a custom timeout. |
| Audio and provider logic | Feed generated silence, tones, clipped audio, short speech-like bursts and a 15-second buffer into the actual capture logic. Test valid, truncated and oversized WAV, malformed JSON, timeout, 401 and 429 responses via fixtures. Require bounded writes, no playback of invalid data, a recoverable error and no provider switch. No API calls. |
| Portal and storage | Use a disposable test profile isolated from owner data. Test refused login, malformed input, expired or mismatched confirmation, stale notebook revision and invalid backup. Require no mutations on rejection. Round-trip a pinned note and reminder, reboot, confirm mute and settings persist, verify exported JSON excludes credentials. Use real HTTP only when reachable. Mock success does not establish device behavior. |
| Endurance | Run 10 minutes with synthetic turns and bounded intervals. Require no panic, brownout, watchdog, USB disconnect or stuck state. Record free heap after warm-up and each batch, investigate a sustained decline. Current serial firmware needs test-only counters for reset reason, heap, state and audio frames. |

For each case report PASS, FAIL, BLOCKED or NOT RUN. Keep only case ID, build fingerprint, measured values, expected result and first failure. No audio, transcripts, passwords, service keys, raw serial dumps or repeated model reviews. Use fixed input files, seeded cases and a process timeout. Repeat a failing case once, then investigate.

## 2. Follow-up I can handle

- Reproduce failures with the smallest fixture. Isolate hardware with face or audio only when the normal build leaves a specific uncertainty. The audio image enables the mic and plays back nearby speech, so reserve it for an attended test.
- Fix reproducible defects, rerun the failed case and host preflight, then repeat device checks on the intended release. Verify the correct final image and preserved profile. Leave optional features off if unproven.
- For a real provider test, use an already configured service only with the owner's agreement. Keep it to one harmless exchange first. Record status, latency and audio length. Model wording is not a pass criterion. Never ask for keys in chat.

## 3. One short session with Mikaela

Combine the remaining sensory checks into a single run after automation. If an earlier prerequisite blocks unattended testing, report it separately.

1. Check orientation, color and readability. On a fresh test unit complete setup from a phone using FIRST_USE.md, including the physical confirmation. Do not reset a configured unit just to test onboarding.
2. Tap once, wait for Listening and ask a short question. Check greeting, intelligibility, delay and feedback. Double tap during the answer. Hold two seconds to sleep.
3. Hold five seconds to mute. Check MIC OFF, power-cycle, verify mute remains on, then unmute. Check reconnection and the saved settings. Let a session expire without touching it.
4. If wanted, test the enrolled phrase with the recipient's voice and ordinary room sounds. Leave touch as the default if there are misses or false wakes.
5. Only with an appropriate supply and checked linkage, observe one small tilt, then simultaneous Wi-Fi, speech and movement. Stop on binding, twitching, distortion or resets. A software log cannot establish mechanical clearance or supply margin.

**Gift decision** — require real setup, touch wake, a complete intelligible conversation, reliable mute, reconnection and a clean restart on the release firmware. Record any missing evidence explicitly. A compiled binary alone does not pass this gate.
