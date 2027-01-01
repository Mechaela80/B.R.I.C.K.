# B.R.I.C.K.

**Buildable Robot with Intelligence, Curiosity & Kindness**

B.R.I.C.K. is a small, desk-sized companion robot with animated eyes, a tilting head, a touch-sensitive top, and optional hands-free voice chat. It is designed to assemble like a brick kit—with prewired electronics inside—and be configured from a phone or computer browser at `brick.local` without a dedicated app or subscription.

<p align="center">
  <img src="docs/images/brick-holiday-preview.png" alt="B.R.I.C.K. Holiday Edition on its modular display base" width="680" />
</p>

> **Project status — working prototype.** Firmware, voice conversation (Gemini Live), expressive eyes, and head motion have been exercised on hardware, and the CAD files are at **v15**. Complete kit validation, BOMs, and fabrication release files are still in progress; see [compatibility](docs/compatibility.md) and [manufacturing](manufacturing/README.md) before ordering parts.

---

## What B.R.I.C.K. does

- **Expressive eyes:** Choose from **11 eye styles** (6 vector styles and 5 illustrated styles) and any custom eye color. Eyes blink organically, glance around, and react with moods (`happy`, `love`, `sad`, `angry`, `surprised`, `sleepy`, `focused`, `skeptical`, `calm`).
- **Tilting head:** A small servo in the chest tilts the head left and right to match the tone of conversation—subtle during calm moments, wider and livelier when excited or teasing.
- **Hands-free voice chat (optional):** Uses **Gemini Live** by default (free tier available, with built-in Google Search) using your own API key, with **Groq** (plus optional Brave Search) and **OpenAI** available as alternatives. Eyes, touch reactions, chimes, and settings all work without a voice key.
- **Local notebook & quiet hours:** Remembers short notes and one-time reminders on the robot itself, and supports configurable quiet hours (defaulting to Eastern time, `UTC −5:00`).
- **Modular brick shell:** Snap-on Santa hat, ears, handheld gift, and 4-stud base tiles pop off so you can swap accessories or print your own desk props.

---

## Interacting with B.R.I.C.K.

Touch controls live under the top of the head (and work with or without the hat):

| Gesture | What happens |
| --- | --- |
| **Tap once** | Wake B.R.I.C.K. from sleep to chat, or give a friendly pat while awake. |
| **Tap twice** | Politely interrupt a spoken reply. |
| **Hold 2 seconds** | Put B.R.I.C.K. to sleep. |
| **Hold 5 seconds** | Toggle microphone mute on or off. Look for **MIC OFF** on the display. |

When B.R.I.C.K. is listening for your voice, the **status LED glows solid** so the screen stays uncluttered. Sleeping and muting are separate—use the 5-second hold (**MIC OFF**) whenever you want the microphone disabled.

---

## Phone & browser controls (`brick.local`)

Everything is configured from a built-in web page served directly by the robot over your local Wi-Fi—no cloud account for the robot and no app to install.

<p align="center">
  <img src="docs/images/ui-home.png" alt="B.R.I.C.K. local web interface preview showing Home, Eyes & look, and Character controls" width="760" />
</p>

From `brick.local`, you can:
- Switch **eye styles and colors** live without restarting.
- Adjust **brightness**, **volume**, **personality sliders** (Curiosity, Playfulness, Energy, Friendliness, Sarcasm), and **quiet hours**.
- Add, pin, search, back up, or restore **memories and reminders** under **Notebook**.
- Set up or switch your **voice service** under **Voice**.

Want to try the interface without a robot? Download the repository and open [code/firmware/web/index.html](code/firmware/web/index.html) directly in any browser for an offline preview.

For step-by-step setup (Wi-Fi, password, and voice key), see the [First-Use Guide](code/firmware/FIRST_USE.md).

---

## Assembly manual

The illustrated 24-page Holiday Edition manual walks through snap-fit assembly, the M2 head-tilt linkage (with a 1:1 screw size check), first power-up, and voice setup.

<table>
  <tr>
    <td align="center" width="33%">
      <a href="docs/manuals/BRICK_Assembly_Manual_HalfLetter.pdf"><img src="docs/images/manual-cover.png" alt="Assembly Manual cover page" width="230" /></a><br />
      <sub>Cover (Page 1)</sub>
    </td>
    <td align="center" width="33%">
      <a href="docs/manuals/BRICK_Assembly_Manual_HalfLetter.pdf"><img src="docs/images/manual-linkage.png" alt="Head-tilt linkage assembly and 1:1 M2 screw gauge" width="230" /></a><br />
      <sub>Head-Tilt Linkage &amp; 1:1 Gauge (Page 8)</sub>
    </td>
    <td align="center" width="33%">
      <a href="docs/manuals/BRICK_Assembly_Manual_HalfLetter.pdf"><img src="docs/images/manual-voice.png" alt="Eyes, sound, and Gemini Live voice setup" width="230" /></a><br />
      <sub>Eyes, Sound &amp; Voice Setup (Page 20)</sub>
    </td>
  </tr>
</table>

- **Read on screen:** [BRICK_Assembly_Manual_HalfLetter.pdf](docs/manuals/BRICK_Assembly_Manual_HalfLetter.pdf) (24 single pages, `5.5 × 8.5 in`)
- **Print & fold at home:** [BRICK_Assembly_Manual_Print_Booklet_Letter.pdf](docs/manuals/BRICK_Assembly_Manual_Print_Booklet_Letter.pdf) (6 double-sided US Letter sheets; see [printing instructions](docs/manuals/README.md))

---

## Privacy & what stays local

- **Local controls & storage:** Settings, memories, reminders, and credentials are stored in flash on the robot and served over local HTTP with Digest login (`brick` + your robot password) plus physical head-tap confirmation for sensitive actions. Use it on a trusted home network.
- **Exports exclude secrets:** Downloading a notebook backup saves plain JSON of your notes and reminders only—Wi-Fi passwords and API keys are never exported.
- **Cloud voice:** When you talk to B.R.I.C.K., your speech, personality settings, due reminders, and relevant notes are sent to the voice service you selected. Free-tier providers (such as Gemini free tier) may use audio to improve their services, so keep private information out of voice conversations.

---

## For builders & developers

Everything needed to inspect, modify, or build B.R.I.C.K. is organized below:

| Area | What’s inside | Links |
| --- | --- | --- |
| **Firmware** | ESP32-S3 PlatformIO project (6 environments: `brick`, `face`, `audio`, `diagnostics`, `probe`, `portal_check`), 11-style eye renderer, Gemini Live / Groq / OpenAI voice, and host test suite | [code/firmware/](code/firmware/) · [Firmware README](code/firmware/README.md) · [Test Results](code/firmware/TEST_RESULTS.md) · [Test Plan](code/firmware/TEST_PLAN.md) |
| **3D / CAD** | Editable Fusion 360 assembly (`v15`) and universal STEP export with M2 linkage bores, snap-in PCB retention, and holiday accessories | [BRICK_Core.f3d](3d/BRICK_Core.f3d) · [BRICK_Core.step](3d/BRICK_Core.step) |
| **Electronics (KiCad 10)** | Two-board design: **Head** (ESP32-S3-WROOM-1-N16R8, 1.54" ST7789V display, MAX98357A amp, INMP441 mic, touch pad) and **Body Interface** (USB-C, power switch, 9-pin neck harness, servo, speaker), plus shared libraries | [Head PCB](pcb/head/) · [Body PCB](pcb/body-interface/) · [Shared Libraries](pcb/libraries/) |
| **Docs & status** | Architecture specification, cross-discipline version compatibility, and current manufacturing status | [Specification](docs/specification.md) · [Compatibility](docs/compatibility.md) · [Manufacturing](manufacturing/README.md) |

### Quick firmware build & checks

From the repository root, with Python 3 and PlatformIO installed (unplug the servo before flashing over USB):

```sh
cd code/firmware
python3 test/pins.py
sh test/host/run.sh
pio run -e brick
```

<details>
<summary>Firmware &amp; harness quick map</summary>

- **Pin map:** [PinMap.h](code/firmware/include/PinMap.h) (16 signals checked against Head U2 by `test/pins.py`)
- **App loop & states:** [main.cpp](code/firmware/src/main.cpp), [RobotState.h](code/firmware/include/RobotState.h)
- **Eyes, touch & servo:** [Head.cpp](code/firmware/src/drivers/Head.cpp), [EyeRenderer.h](code/firmware/src/drivers/EyeRenderer.h), [EyeBitmaps.h](code/firmware/src/drivers/EyeBitmaps.h)
- **Audio & wake word:** [Audio.cpp](code/firmware/src/drivers/Audio.cpp), [Wake.cpp](code/firmware/src/control/Wake.cpp)
- **Web UI & local API:** [index.html](code/firmware/web/index.html), [Portal.cpp](code/firmware/src/comms/Portal.cpp)
- **Voice providers:** [Voice.cpp](code/firmware/src/comms/Voice.cpp)
- **Settings & notebook:** [Profile.cpp](code/firmware/src/control/Profile.cpp), [partitions.csv](code/firmware/partitions.csv)
- **9-wire neck harness:** Body `J2` (53261-0971) splits into Head `J1` (5-pin: Servo PWM, Audio GND, 5V Audio, SPK_P, SPK_N) and Head `J2` (4-pin: 5V Logic, USB GND, USB D−, USB D+). Verify pin 1 orientation and continuity before powering on.

</details>
