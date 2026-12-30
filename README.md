# Lemon Pip

**An offline desk clock you can talk to, with its own AI on the chip.** Say "ten minute pasta timer" and the lemon answers, counts down and rings. Two small AI models, trained for exactly this job, run on the board itself: no Wi-Fi, no account, no app and no company listening.

Lemon Pip runs on the Waveshare ESP32-S3-Touch-AMOLED-2.16.

[Watch the 49-second demo](https://github.com/BulutSolutions/lemon-pip/raw/main/docs/lemon-pip.mp4)

<p align="center">
  <img src="docs/images/clock.png" width="31%" alt="The clock with the lemon standing on the ring">
  <img src="docs/images/listen.png" width="31%" alt="The lemon listens">
  <img src="docs/images/timer.png" width="31%" alt="A running timer">
</p>

*Pictures from the emulator, drawn by the same code as on the board.*

## Its own AI, on one small chip

Most voice assistants send your voice to a data center. Lemon Pip has no way to do that. We trained two small AI models for this one job, and both run on the ESP32-S3 itself, next to the program that draws the lemon.

| | The ear | The understanding |
| --- | --- | --- |
| Job | Turns sound into words | Turns words into a command |
| Size | 9.6 million numbers in 5.9 MB, 4 bits each | 1,094,172 numbers, in two parts |
| Where it comes from | An open speech model by NVIDIA, made small for this chip by the [Oído](https://github.com/lokutor-ai/oido) project. We trained it further on about 70,000 spoken examples, most of them timer and alarm requests: roughly 50,000 from people and 20,000 from computer voices | Made and trained from scratch for Lemon Pip |

The result is a clock that knows one subject well. It hears "ten, no, fifteen minutes" and sets fifteen. It has no general knowledge and cannot chat, and that is why it fits on a board this small.

We tested this training with 818 spoken requests, each time on people whose voices had been left out. 762 led to the right action, 16 to a wrong one, and 40 were not understood. [More about the models](models/README.md).

## What you can say

| | |
| --- | --- |
| Timers | "Set a timer for ten minutes" · "Pasta needs eight minutes" · "Five more minutes" · "How long is left?" |
| Several at once | "Set an egg timer for seven minutes and a pasta timer for twelve minutes" (up to four) |
| Alarm | "Wake me up at six forty" · "Get me up at quarter past seven on weekdays" · "Snooze" |
| Reminder | "Remind me to call mom in twenty minutes" |
| Stopwatch | "Start the stopwatch" · "Stop" · "Close the stopwatch" |
| Focus | "Start a pomodoro" · "Skip this break" |
| Other | "What time is it?" · "Set the volume to two" · "Never mind" |

If a detail is missing, it asks: "For how long?" You can correct yourself: "Set it for ten, no, fifteen minutes."

## Install

You need the **2.16-inch Waveshare board** (480 × 480, 16 MB flash, 8 MB PSRAM) and a USB-C data cable.

> [!WARNING]
> Use a board you can spare. Installing erases all existing firmware, settings and files on it. Make a backup first.

**From the browser:** open [handeos.com/usb-lemon-pip](https://handeos.com/usb-lemon-pip) in Chrome or Edge on a computer and choose the USB port.

**From source:** you need Python 3.9 or newer and Git. The first build downloads Espressif's compiler and libraries (about 450 MB).

```sh
git clone https://github.com/BulutSolutions/lemon-pip.git
cd lemon-pip
python3 tools/build.py flash PORT
```

`PORT` is the port of your board, for example `/dev/cu.usbmodem1101` or `COM5`.

## First start

1. Hold the board with the three keys on the left. Press the top one (**KEY**), choose **Time** and set the hour, minute and date. Because the board is offline, it cannot fetch the time and does not adjust for daylight saving time automatically.
2. Press **KEY** again and say "set a timer for one minute".

| Control | What it does |
| --- | --- |
| KEY (top) | Opens and closes the settings |
| BOOT (bottom) | Listens to you now, or stops the bell |
| Tap the screen | Pauses or resumes, or stops the bell |
| PWR (middle), long press | Switches the board off |

It listens all the time. If you prefer, choose **Settings → Listen → Listens → On tap** so it only listens when you tap the screen or press BOOT.

## Privacy

No Wi-Fi or Bluetooth code runs on the board, so nothing you say is sent anywhere. Audio is discarded as soon as it is processed.

**Voice history** is off by default. If you switch it on (Settings → Listen) with a microSD card inserted, the clock saves the recognized words and audio for 30 days in the `pip-log` folder so you can check why something was misunderstood. Let people in the room know before turning it on.

## What it cannot do

- It understands English only.
- It is built for clear, time-related requests. In our own last two tests of 636 freely worded sentences (typed, written by an AI, never seen before the test), it got 623 right, failed to understand 6 and got 7 wrong after a press of BOOT. When it listens all the time it is more careful: 597 right, 21 not understood and 18 wrong, 12 of those because it asked first instead of acting. If you press BOOT and then talk to somebody else, it may take that for a command. Short, direct phrasing works best.
- You can give several commands in one sentence ("cancel the timer, start the stopwatch and tell me the time"). In our last test of 132 such new sentences it got every part of 119 right after a press of BOOT, and 113 when it listens all the time.
- It minds what is going on: with two named timers, while something rings, or right after it set something ("no, fifteen"). In a test of 348 new sentences of that kind it got 313 right. Spoken by computer voices in a simulated room, 222 of 274.
- After a press of BOOT it says so when you ask for something it cannot do, such as weather, music or calls.
- In a room with a lot of talk it can sometimes act by mistake. On tap helps.
- One alarm and up to four timers. Timers and the alarm survive a restart, a running stopwatch or pomodoro does not.

Tell us what it did not understand: [open an issue](https://github.com/BulutSolutions/lemon-pip/issues) with the sentence and what you expected.

## How it works

```
microphones → ear model (5.9 MB, 4 bits) → words → small text model + rules → clock → screen and voice
```

- `src/` the clock itself in plain C: timers, commands, pictures, voice, settings. It also runs on a computer.
- `board/` everything that touches the hardware.
- `lib/tinyasr` the speech engine from the [Oído](https://github.com/lokutor-ai/oido) project.
- `python3 tools/build.py test` runs the tests on your computer.

## License

The program is free software under the [GNU GPL v3](LICENSE). **The speech model is for non-commercial use only** ([CC BY-NC-SA 4.0](models/README.md)): it is based on Oído by Lokutor and a model by NVIDIA. So you may use, change and share Lemon Pip, but you may not sell devices with this speech model. Everything else is listed in the [third-party notices](THIRD_PARTY_NOTICES.md).

Lemon Pip is a hobby project by [Bulut Solutions](https://handeos.com). More free projects for the same display: [GeoQuake](https://github.com/BulutSolutions/geoquake), [GeoMap](https://github.com/BulutSolutions/geomap), [Framini](https://github.com/BulutSolutions/framini), [MemoFrame](https://github.com/BulutSolutions/memoframe).
