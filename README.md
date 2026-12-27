# Lemon Pip

**A desk clock you can talk to, that never goes online.** Say "ten minute pasta timer" and the lemon answers, counts and rings. Your voice is understood on the chip itself: no Wi-Fi, no account, no app and no company listening.

Lemon Pip runs on the Waveshare ESP32-S3-Touch-AMOLED-2.16.

<p align="center">
  <img src="docs/images/clock.png" width="31%" alt="The clock with the lemon standing on the ring">
  <img src="docs/images/listen.png" width="31%" alt="The lemon listens">
  <img src="docs/images/timer.png" width="31%" alt="A running timer">
</p>

*Pictures from the emulator, drawn by the same code as on the board.*

## What you can say

| | |
| --- | --- |
| Timers | "Set a timer for ten minutes" · "Pasta needs eight minutes" · "Five more minutes" · "How long is left?" |
| Several at once | "Set an egg timer for seven minutes and a pasta timer for twelve minutes" (up to four) |
| Alarm | "Wake me up at six forty" · "Set an alarm for seven thirty on weekdays" · "Snooze" |
| Reminder | "Remind me to call mom in twenty minutes" |
| Stopwatch | "Start the stopwatch" · "Stop" · "Close the stopwatch" |
| Focus | "Start a pomodoro" · "Skip this break" |
| Other | "What time is it?" · "Set the volume to two" · "Never mind" |

If half a sentence is missing, it asks: "For how long?" You can correct yourself: "Set it for ten, no, fifteen minutes."

## Install

You need the **2.16-inch Waveshare board** (480 × 480, 16 MB flash, 8 MB PSRAM) and a USB-C data cable.

> [!WARNING]
> Use a board you can spare. Installing erases the firmware, settings and files that are on it. Make a backup first.

**From the browser:** open [handeos.com/usb-lemon-pip](https://handeos.com/usb-lemon-pip) in Chrome or Edge on a computer and choose the USB port.

**From source:** you need Python 3.9 or newer and Git. The first build downloads Espressif's compiler and libraries (about 450 MB).

```sh
git clone https://github.com/BulutSolutions/lemon-pip.git
cd lemon-pip
python3 tools/build.py flash PORT
```

`PORT` is the port of your board, for example `/dev/cu.usbmodem1101` or `COM5`.

## First start

1. Hold the board so that the three keys are on the left. Press the top one (**KEY**), choose **Time** and set the hour, minute and date. The board has no internet, so it cannot know the time, and it does not change for summer time by itself.
2. Press **KEY** again and say "set a timer for one minute".

| Control | What it does |
| --- | --- |
| KEY (top) | Opens and closes the settings |
| BOOT (bottom) | Listens to you now, or stops the bell |
| Tap the screen | Pauses and continues, or stops the bell |
| PWR (middle), long press | Switches the board off |

It listens all the time. If you prefer, choose **Settings → Listen → Listens → On tap**: then it only listens after a tap or BOOT.

## Privacy

There is no Wi-Fi or Bluetooth code in use, so nothing you say can leave the board. Sound is thrown away after it was understood.

**Voice history** is off. If you switch it on (Settings → Listen) and put in a microSD card, the clock keeps what was said to it, with the sound, for 30 days in the folder `pip-log`. That helps to find out why it misunderstood something. Tell the people in the room before you use it.

## What it cannot do

- It understands English only.
- It is made for clear requests about time. In our own exam of 180 freely worded sentences (typed, never used for training) it did the right thing 131 times, did not understand 41 and did something else 8 times. Short and direct works best.
- In a room with a lot of talk it can sometimes act by mistake. On tap helps.
- One alarm, up to four timers. A running stopwatch or pomodoro is lost when the power goes, timers and the alarm are kept.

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
