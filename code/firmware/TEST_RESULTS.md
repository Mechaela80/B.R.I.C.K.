# B.R.I.C.K. Phase 2 bench record

24–25 December 2026 · ESP32-S3 rev 0.2 · USB JTAG/serial · Servo disconnected for programming

The installed application before testing differed from the four project images. A private full flash backup was taken before writing. Both original ESP image checksums were validated. Bootloader and partition bytes matched the project. Only the app slot was programmed. Storage tests used separate scratch namespaces on the originally blank brickdata partition.

## Independent results

| Check | Outcome | Scope |
| --- | --- | --- |
| Preflight | Pass | Pin assignments, gesture edges and rollover, mocked Chrome flows, all six builds, partition and image checks |
| Host scenarios | Pass | Production C++ with a fake clock, RAM preferences and simulated I/O. AddressSanitizer and UndefinedBehaviorSanitizer enabled |
| Conversation state | Pass | 100 wake, interrupt, timeout, mute and late-response cycles. Wi-Fi loss simulated. Another 60 simulated turns made 240 mock HTTP requests over 600 simulated seconds |
| Audio processing | Pass | Silence, short bursts, clipped samples, full 15-second recording, matching and rejecting test sounds, playback length, malformed data, 401, 429, timeout, oversized and truncated responses |
| Device identification | Pass | Bootloader reported 16 MB flash and 8 MB PSRAM. Host and firmware reported the expected device family |
| On-device web server | Pass | 19 numeric checks using HTTP loopback and synthetic data. Served the embedded page, rejected anonymous access, advertised Digest, used an authenticated test client, rejected invalid and stale updates, enforced confirmation matching, exported notes and preserved mute and a pinned note across restart |
| Wi-Fi | Partial | Radio scan completed and setup was exercised on the board. No phone association, home network or router reconnection test |
| Physical operation | Pending | Screen appearance, actual finger sensitivity, speech intelligibility, acoustic feedback, live provider, wake phrase in a room and servo travel |

## Completed device run and handoff

25 December · Corrected probe e2633bd302de · **PASS**. 600.479 seconds, 1,202 reports, 120 synthetic buffer and notebook cycles. No observed reset or USB loss. I²S and voice worker initialization succeeded. The 2 MiB PSRAM pattern test passed. Mic and amp enable pins stayed low. Free heap and PSRAM after warm-up were 219,944 and 6,163,144 bytes respectively with zero median decline. Raw touch readings ranged from 19,558 to 19,638. The median of the longest loop per reporting interval was 66 ms, with a single-run maximum of 507 ms. This test cannot establish real-time audio performance. Check for clipped syllables and missed quick taps in the attended run.

**Initial release** — brick, SHA-256 prefix adda45a76589. The 1,455,120-byte application at 0x10000 passed write verification and a separate esptool verify-flash digest comparison, then rebooted. No owner profile was provisioned. Network names were redacted on the Mac, so confirm BRICK Setup from a phone. See [First use](FIRST_USE.md).

**Setup screen revision** — installed brick, SHA-256 prefix a66ea76cc22c, 1,455,632 bytes. The original and updated images both passed separate device comparisons before and after upload. All six builds, host tests and the 240 × 240 text bounds check passed. The temporary hotspot now uses eight digits. The full endurance run above predates this UI change.

## Defects and reruns

- **Truncated speech.** A cut-off WAV could play its remaining samples. The decoder now validates RIFF and data lengths, alignment and PCM format. Valid streams with unknown lengths remain accepted. The failing case reproduced twice before the change.
- **Touch.** The original Arduino touch mapping returned zero for every reading. The compiled core selected its unsupported path. The project now uses ESP-IDF continuous touch sensing directly on GPIO3. The observed idle baseline is about 19,600. A nonzero baseline does not establish finger sensitivity through the shell.
- **Timing.** The original diagnostic schedule drifted to about 108 reports per minute during display updates. The first long USB observation ended with a port disconnect after at least 469 seconds. Its cause was not established. The revised schedule keeps a half-second cadence and the repeat run prevents Mac idle sleep.

## Repeat the checks

From the firmware directory run `python3 test/preflight.py`. This runs host checks and builds without touching USB. Use the dependencies listed in [README.md](README.md).

For bench use only, follow the power precautions in the [bench guide](README.md) and re-identify the port after any reset. Both scripts below open the serial port, which can restart the device. They print counters only. Each requires the corresponding test application already installed.

- **probe** — `caffeinate -i ~/.platformio/penv/bin/python test/observe.py PORT 600`. The first boot creates a scratch marker. Observe the following boot to verify it survived. A synthetic audio buffer exercises RAM. The mic and amplifier stay disabled.
- **portal_check** — `~/.platformio/penv/bin/python test/portal.py PORT`. Let the first run finish, then check the following boot for persisted values. The fixture uses a random local login, simulated tap approvals, a temporary setup access point and internal loopback. No personal credentials are needed.

Return to **brick** after bench tests. Do not leave either test fixture installed for the recipient.
