# B.R.I.C.K.

B.R.I.C.K. is a small ESP32-S3 companion robot with expressive animated eyes (11 selectable styles and custom colors), a touch-sensitive head, a microphone, a speaker, and a tilting servo neck. You can use a phone at `brick.local` to customize its eyes, personality, quiet hours (defaulting to Eastern time, UTC −5:00), reminders, and voice service. The controls run on the robot; conversation uses an external voice service (Gemini Live by default).

**Build status — prototype.** The firmware builds, and Gemini Live voice and head motion have been exercised on hardware, but the complete kit has yet to pass a full integrated release check. The [assembly manual](docs/manuals/BRICK_Assembly_Manual_HalfLetter.pdf) shows **v9** and the CAD files are **v15**. There are [no approved fabrication or print files](manufacturing/README.md). Check the [compatibility table](docs/compatibility.md) before ordering parts or making anything.

## Start with your question

| I want to… | Start here |
|---|---|
| Set up an assembled robot | [First use](code/firmware/FIRST_USE.md) walks through Wi-Fi, passwords, voice and gestures. |
| See the phone controls without a robot | Download the project and open [index.html](code/firmware/web/index.html) locally for a preview. |
| Understand the electronics | See [how the boards connect](#electronics) and the [nine-wire harness](#harness). |
| Change a GPIO, touch threshold or servo setting | Use the [firmware map](#firmware-map) and compare the change against the head schematic. |
| Build, upload or diagnose firmware | Start with [build and test](#build-and-test). The [bench guide](code/firmware/README.md#bench-order) gives the order for powering and testing hardware. |
| Check what has actually worked | Compare the [bench record](code/firmware/TEST_RESULTS.md) with the [test plan](code/firmware/TEST_PLAN.md). |
| Measure a part or understand assembly | See [mechanical design](#mechanical-design) for the editable model, exchange file and manuals. |
| Find a parts list, release or licence | See [release status](#release-status) for what is available and what is missing. |

## Using the robot

On first boot, join **BRICK Setup** using the eight digits on the display. If the page does not open, visit [brick.local](http://brick.local/) while connected to that hotspot. Set up **2.4 GHz** home Wi-Fi and a separate robot password. Confirm on the robot when prompted. After restart, reconnect your phone to home Wi-Fi and sign in at [brick.local](http://brick.local/) as `brick` with the robot password.

| Action | Expected behaviour |
|---|---|
| Tap once | Wake the robot or show affection. Wait for the **solid LED** before speaking. |
| Tap twice | Interrupt a reply. |
| Hold for 2 seconds and release | Put the robot to sleep. |
| Hold for 5 seconds and release | Toggle microphone mute. Check the display for **MIC OFF**. |

**Sleep and mute are different.** Experimental wake listening can remain active during sleep. Mute is controlled by firmware. The [first-use guide](code/firmware/FIRST_USE.md) covers voice setup with **Gemini Live** (default, with built-in Google Search) as well as optional Groq (with Brave Search) and OpenAI. After saving a voice key and restarting, B.R.I.C.K. wakes up automatically with a greeting ready to chat. Voice needs internet access and synchronized time.

### What stays local?

The robot serves the controls over local HTTP and stores settings and notebook data in flash. Local traffic and flash storage are unencrypted. Use a trusted network. An exported notebook is plain JSON and excludes credentials. Keep it private.

Voice requests can include speech, the previous exchange, personality settings, a due reminder and up to three relevant notes. The optional search service receives search queries. Read the [documented limits](code/firmware/README.md#limits-to-verify-before-gifting) and inspect [Voice.cpp](code/firmware/src/comms/Voice.cpp) for request construction. Never include passwords, API keys or personal backups in a support request.

## Electronics

Open the appropriate project in KiCad 10. Keep [the shared custom libraries](pcb/libraries/) beside both board folders. Component references are local to each board, so always specify **head** or **body** along with a reference such as J2.

| Board | What it contains | Files |
|---|---|---|
| Head | U2 ESP32-S3-WROOM-1-N16R8, U3 1.54-inch ST7789V display, U4 MAX98357A amplifier, U5 INMP441 microphone and touch input | [Project](pcb/head/B.R.I.C.K.kicad_pro) · [Schematic](pcb/head/B.R.I.C.K.kicad_sch) · [Layout](pcb/head/B.R.I.C.K.kicad_pcb) |
| Body interface | J1 USB-C, F1 fuse, Q1 power switch, J2 head harness, J3 servo and J4 speaker | [Project](pcb/body-interface/B.R.I.C.K_body_interface.kicad_pro) · [Schematic](pcb/body-interface/B.R.I.C.K_body_interface.kicad_sch) · [Layout](pcb/body-interface/B.R.I.C.K_body_interface.kicad_pcb) |

Use the schematic for intended connections. Use the layout for pad numbers, connector orientation, routing and board outlines. The firmware pin map uses GPIO numbers, which differ from module pad numbers.

### Harness

Body J2 (53261-0971) splits into head J1 (53261-0571) and head J2 (53261-0471). The table uses **numbered contacts**. The wire-entry view can mirror the board view. Identify pin 1 on each connector and check the disconnected harness for continuity and shorts before applying power.

| Body J2 pin | Head contact | Signal |
|---|---|---|
| 1 | J1.1 | Servo PWM |
| 2 | J1.3 | 5V_AUDIO |
| 3 | J2.1 | 5V logic |
| 4 | J2.2 | USB ground |
| 5 | J2.4 | USB D+ |
| 6 | J2.3 | USB D− |
| 7 | J1.2 | Audio ground |
| 8 | J1.5 | SPK_N |
| 9 | J1.4 | SPK_P |

The two 5 V feeds share the body rail. The two returns share ground. Body J3 pins 1–3 are ground, 5 V and servo signal respectively. Body J4 pin 1 is SPK_N and pin 2 is SPK_P. Neither speaker lead is ground. Leave the servo disconnected for USB programming. The [bench guide](code/firmware/README.md#bench-order) explains unloaded motion checks. Safe travel limits have yet to be established.

## Build and test

Open [code/firmware](code/firmware/) as the PlatformIO project. The [build configuration](code/firmware/platformio.ini) defines the ESP32-S3 target, framework, dependencies and six environments. See [partitions.csv](code/firmware/partitions.csv) before changing flash layout.

From the repository root, with Python 3 and the PlatformIO CLI on your path, run these checks without uploading anything.

```sh
cd code/firmware
python3 test/pins.py
pio run -e brick
```

The [pin check](code/firmware/test/pins.py) compares 16 firmware assignments with U2 on the head PCB. It cannot verify harness continuity or touch sensitivity. For the full host checks, see [dependencies and commands](code/firmware/README.md#repeatable-checks) and the [Mac preflight script](code/firmware/test/preflight.py).

| PlatformIO environment | Purpose |
|---|---|
| `brick` | Normal application. Restore this after bench testing. |
| `face` | Check display orientation, brightness and touch readings. |
| `audio` | Check the speaker chirp, microphone and local playback. |
| `diagnostics` | Run the main application with a serial test menu at 115200 baud. |
| `probe` | Exercise memory, timing and persistence with synthetic audio. |
| `portal_check` | Exercise the embedded HTTP handlers with loopback requests and simulated confirmations. |

### Firmware map

| Question | Source to inspect |
|---|---|
| Which GPIO drives each signal? | [PinMap.h](code/firmware/include/PinMap.h) and the head schematic above |
| What happens at startup, on a tap or after a timeout? | [main.cpp](code/firmware/src/main.cpp) and [RobotState.h](code/firmware/include/RobotState.h) |
| How do eyes, touch and servo motion work? | [Head.cpp](code/firmware/src/drivers/Head.cpp), [EyeRenderer.h](code/firmware/src/drivers/EyeRenderer.h), and [bench.cpp](code/firmware/src/bench.cpp) |
| Where are microphone capture, playback and wake matching handled? | [Audio.cpp](code/firmware/src/drivers/Audio.cpp) and [Wake.cpp](code/firmware/src/control/Wake.cpp) |
| Where are settings, notes and reminders stored? | [Profile.cpp](code/firmware/src/control/Profile.cpp) and [partition layout](code/firmware/partitions.csv) |
| How do phone controls reach the robot? | Follow [index.html](code/firmware/web/index.html) to the request handlers in [Portal.cpp](code/firmware/src/comms/Portal.cpp). |
| Which services and models does this build call? | [Voice.cpp](code/firmware/src/comms/Voice.cpp). Check provider availability separately. |

### Troubleshooting

- **Setup keeps returning.** Rejoin the hotspot using the new display code and check the home network details. The [device test record](code/firmware/TEST_RESULTS.md) distinguishes loopback tests from phone and router tests.
- **Touch readings change but taps fail.** Compare `face` readings with and without the shell. Check GPIO3 in the pin map, sensing in Head.cpp and gesture timing in RobotState.h. An idle reading alone cannot establish sensitivity.
- **Voice fails.** Check mute and the solid listening LED. Try the local chirp and `audio` playback before investigating Wi-Fi, time sync, provider credentials or usage limits. A successful chirp tests output only.
- **A bench command does nothing.** Check the installed environment. The serial test menu is specific to `diagnostics`. See the [bench order](code/firmware/README.md#bench-order) for commands and boot recovery.

## Mechanical design

- Open [BRICK_Core.f3d](3d/BRICK_Core.f3d) in Fusion for editable features and assembly relationships. Use [BRICK_Core.step](3d/BRICK_Core.step) for geometry in other CAD tools. Both files represent the **v15** export (updated head M2 linkage bores, lowered PCB/carrier/mic duct, and snap-in PCB retention).
- The assembly includes reference parts and draft geometry. Check selected bodies and clearances before exporting individual printable solids. Do not slice the entire assembly.
- The v9 [reading copy](docs/manuals/BRICK_Assembly_Manual_HalfLetter.pdf) and [booklet](docs/manuals/BRICK_Assembly_Manual_Print_Booklet_Letter.pdf) illustrate the earlier build. See [printing instructions](docs/manuals/README.md). Confirm dimensions and fasteners against v15 before relying on an illustration.

## Release status

The [design specification](docs/specification.md) describes the intended architecture. The [compatibility table](docs/compatibility.md) identifies the versions in this tree. There is no validated release, complete set of discipline BOMs, approved manufacturing package or licence file here yet.

| Evidence | Scope and limits |
|---|---|
| KiCad checks at migration, 26 December 2026 | Both schematics passed ERC. Body DRC passed. Head DRC reported three U5 front solder-mask bridge errors, seven silkscreen warnings and one dangling track warning. Both boards reported zero unconnected items and zero schematic parity issues. Rerun checks after edits. |
| [Firmware bench record, 24–25 December 2026](code/firmware/TEST_RESULTS.md) | Includes builds, simulated conversations, a device endurance run and HTTP loopback. The endurance run predates the setup screen change. See the record for image identifiers and test conditions. |
| [Remaining test plan](code/firmware/TEST_PLAN.md) | Phone setup, router recovery, live conversation, touch through the enclosure and loaded servo travel still need integrated evidence for this combination. |

### How to check an answer

When answering a build or support question, identify the board, CAD revision or firmware environment involved. Cite the relevant file and the component, setting or test inside it. For dimensions, measure the named part in the matching CAD revision. For behaviour, trace the implementation and look for a matching test result. If sources disagree, report the discrepancy and the check needed to resolve it. When a result is missing, say what remains unverified.
# B.R.I.C.K.
