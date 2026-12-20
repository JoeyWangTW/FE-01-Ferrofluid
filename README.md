# FE-01 · Ferrofluid

A palm-sized music visualizer built around an ESP32-S3 and a 2.8-inch touchscreen. Set it next to a sampler, drum machine or speaker and the onboard microphone moves a pool of virtual ferrofluid in time with the music. Drag the liquid to move the magnet. In silence it settles and the display stops repainting.

**[Explore the interactive rendering guide](https://joeywangtw.github.io/FE-01-Ferrofluid/)**

Follow one pulse from the particle simulation to the LCD. Pause on a spike, switch camera angles, or touch the surface to see where its reflections come from. Play the test beat to see how sound drives the display. **Copy link** shares the current step and time.

![CAD render of FE-01 with its light gray bezel, dark tray and orange insert](hardware/snap/FE01-C.png)

**[Build the firmware](#get-started) · [Print a case](hardware/README.md) · [See the physics](tools/physics/README.md) · [Explore the interface prototype](https://github.com/JoeyWangTW/FE-01-Ferrofluid/tree/interface)**

## What moves

| View | Response |
|---|---|
| **Fluid** | A central drop grows spikes in depth. Swipe between an angled view, a view from above and the original surface model. |
| **EQ** | Ten frequency bands share one pool. Bass lives on the left. Peaks grow above and below the center, exchange volume and occasionally shed a bead. |
| **Pulse** | A smooth circle pulls into a spiky crown on an attack and relaxes with the sound. |
| **Flow** | Seven patterns explore liquid bridges, traveling waves, gravity and orbiting streams. |

![Tide, Fall, Bloom and Braid rendered together using the same synthesized beat](media/flow.webp)

*Four Flow patterns running on the same test beat. This preview uses the firmware renderer on a computer. The enclosure images are CAD renders.*

## Get started

The standalone build needs a **touch-enabled [LCDWiki ES3C28P](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display)** with 16 MB flash and OPI PSRAM, plus a USB-C data cable. It uses the onboard microphone and display. No soldering, battery, companion app or external audio module is required. Other ESP32-S3 displays may have different pin assignments.

[2.8-inch LCDWiki ES3C28P touchscreen on Amazon](https://link.amazon/B00NBEFKk) **(affiliate link)**. As an Amazon Associate I earn from qualifying purchases.

1. Install [Arduino CLI](https://arduino.github.io/arduino-cli/) and a C++17 compiler. The Makefile targets the Espressif Arduino core **3.3.7**. The custom USB driver uses this version's TinyUSB APIs.
2. Clone the repo and compile from its root. The first two Arduino commands add the Espressif package index for this installation.

```sh
git clone https://github.com/JoeyWangTW/FE-01-Ferrofluid.git
cd FE-01-Ferrofluid
INDEX=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$INDEX"
arduino-cli core install esp32:esp32@3.3.7 --additional-urls "$INDEX"
make test
make build
arduino-cli board list
```

3. Identify the board's port. Uploading replaces its firmware and partition table. Substitute your port for the example below.

```sh
make flash PORT=/dev/cu.usbmodem1101
```

4. Hold the display with USB-C on the right. Tap once, select **MIC**, choose a view and tap **DONE**. Move the sensitivity slider toward **QUIET** for a softer source or **LOUD** if room noise makes the liquid jitter.

If the port changes during upload, hold **BOOT**, tap **RESET**, release **BOOT** and run `arduino-cli board list` again. Use the bootloader port for the upload. The running device reappears as FE-01. See the [full firmware guide](Ferrofluid/README.md) for Arduino IDE settings and troubleshooting.

## Play with it

Drag anywhere on the liquid to pull it. In Fluid and Flow, start on clear space near the right edge and swipe left to advance. Swipe inward from the left edge to go back. The board remembers the last view, input, sensitivity and pattern.

**Flow order** — Twins → Ring → Orbit → Tide → Fall → Bloom → Braid. Each boot uses a new random seed. Sound drives the motion, with springs smoothing transitions. The [firmware guide](Ferrofluid/README.md#views) describes each pattern.

**USB audio** — Choose USB AUDIO on the display and select FE-01 as the playback device on a USB host. The standalone firmware accepts 48 kHz, 16-bit stereo PCM and analyzes it locally. **FE-01 is silent.** Selecting it alone can take sound away from your speakers. For audible playback on a Mac, use a multi-output device or build the [optional Sidechain app](Ferrofluid/README.md#optional-serial-bridge) with `make sidechain`. For a sampler playing through speakers, MIC is the simplest setup.

## How it works

- [Microphone capture](Ferrofluid/Microphone.h) and the [USB meter](Ferrofluid/UsbMeter.h) feed the [envelope analyzer](Ferrofluid/Analyzer.h) and [spectrum](Ferrofluid/Spectrum.h) at 16 kHz. Microphone samples stay on the board.
- [Fluid in 3D](Ferrofluid/Relief.h) interpolates surfaces baked from three desktop particle simulations. The ESP32 responds to audio, deforms the surface and shades the visible triangles live. The desktop solver uses an artistic force field. It does not calculate magnetic interactions. [Simulation method and validation](tools/physics/README.md)
- [Flow](Ferrofluid/Flow.h), [EQ](Ferrofluid/Pool.h) and [Pulse](Ferrofluid/Droplet.h) use smaller dynamic models with a [shared surface shader](Ferrofluid/Fluid.h). [Touch handling](Ferrofluid/Instrument.h) assigns each gesture at touch-down so a drag stays a drag.
- [Display transfers](Ferrofluid/Panel.h) overlap rendering and update changed regions. [Performance notes](tools/physics/performance.md) document the earlier 3D benchmark and its limits.

Run `make test` for the host checks, `make preview` for a walkthrough and `sh tools/compare.sh --flow` for the four-way audio preview. The previews need FFmpeg with libx264. The labeled comparison uses the macOS Arial Bold font and FFmpeg drawtext.

## Print and assemble

The [snap-off case](hardware/snap/README.md) fits a modeled 46 × 33 × 8.1 mm pack and keeps the mic and USB-C accessible. Print the three parts separately or by object. The A1 project uses a 0.4 mm nozzle and two in-print color changes. [Compare all tray options](hardware/README.md) for the switch, access hatch and original snap fit.

## Project status

The **main** firmware has been flashed to an ES3C28P. Microphone, touch and startup were verified after the seven-pattern update. The new patterns have software rendering and gesture tests. Arduino CLI reports a low-memory warning at 76% static RAM usage. Long-duration stability is still being evaluated. Native playback visualization was previously tested on Mac and iPhone. Physical fit and long-term snap durability of the easy-open tray still need validation.

The **[interface branch](https://github.com/JoeyWangTW/FE-01-Ferrofluid/tree/interface)** is an earlier experimental fork for a stereo ADC and DAC with separate 3.5 mm jacks. It includes routing, host tests and a proposed wiring plan. It has three Flow patterns and has not been bench-tested with the converter. Start with main for the stock display.
