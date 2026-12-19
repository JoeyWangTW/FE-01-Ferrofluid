# FE-01 standalone audio visualizer

This revision is for the Hosyond / LCDWiki ES3C28P ESP32-S3. Power it by USB-C from a 5 V supply or external power bank, or fit the optional [protected LiPo](../hardware/README.md#portable-mic-build). Hold it in landscape with USB on the right. MIC and FLUID are the initial defaults. The onboard mic runs locally, and the speaker amplifier stays off.

**Tap the display** to open settings. Choose a view and an input, slide sensitivity toward QUIET for more gain or LOUD for less, then tap DONE. The input, view and individual gain settings persist across power cycles. The five positions correspond to -12, -6, 0, +6 and +12 dB. On USB the scale applies to incoming normalized levels. Changing modes and sources is explicit. Select **MIC** for room sound or **USB AUDIO** for computer playback. If USB is waiting for a connection, tap **USE MIC** to switch back immediately. A saved LINE setting from an earlier build opens in MIC.

The [Corner snap-off enclosure](../hardware/snap/README.md) fits the mic and USB build. Its battery envelope uses the measured 8.1 mm pack thickness.

## Views

The device draws each frame from the current audio input. Motion settles to a still frame in silence. The first boot of the 3D update opens Fluid in 3D and keeps the existing source and sensitivity.

**Drag the fluid** in any direction in FLUID or FLOW. You can move across the full screen without changing views. To switch, start on clear space in the outer 40 pixels of either side. Swipe inward at least 48 pixels and lift. Start on the right to advance or on the left to go back. A swipe never pulls the drop. Tap anywhere for settings.

**FLUID** has three views. The selected angle is saved.

1. **3D** looks across the drop. Peaks grow upward at the crown and outward around the perimeter. The closest surfaces hide the ones behind them.
2. **TOP** looks down at the same geometry, with a slight tilt to show the sides of the spikes.
3. **CLASSIC** retains the previous centered drop with 21 angular modes. Drag to move the virtual magnet. The [wave dispersion relation](https://labo.msc.u-paris.fr/~falcon/WT/Papiers/Ferro/PhysRevLettWTFerro.pdf) informs the restoring and destabilizing terms.

The first two views draw on three desktop particle simulations. The ESP32 interpolates the stored shapes, rotates them and calculates reflections, depth and visibility live. The mic sets how fast and how far the peaks travel. The embedded renderer splits the mesh between the CPU cores. A second display page lets drawing overlap the previous transfer. All views send just the changing area when possible. See the [simulation method and comparison](../tools/physics/README.md) for details and limitations.

- **EQ** spreads frequencies from left to right across a shared pool. Bass peaks move more slowly than treble peaks. Neighboring peaks draw fluid from one another, so their width and height change together. Strong hits can pinch off a bead above or below the pool. Its return sends a ripple along the surface. MIC and native USB audio use ten bands from 50 Hz to 6.5 kHz. The optional serial app sends three bands. The levels are relative.
- **PULSE** starts as a smooth circle. A sharp attack lifts a crown of spikes that soften and rebound as the drop relaxes. The crown changes orientation and shape between hits. Overall size follows broadband RMS on MIC and native USB, or the three levels from the optional serial app.
- **FLOW** remembers the last pattern. Start a swipe on clear space at the right edge and move left to advance. Swipe inward from the left edge to go back. Drag the liquid itself to move it.

| Flow pattern | Movement |
|---|---|
| Twins | A stretched bridge breaks and reforms between two drops. |
| Ring | A pair of ripples travels around a hollow loop. |
| Orbit | Three moving heads pull viscous tails. |
| Tide | A traveling magnetic field lifts a crest. Beats send ripples back from the ends. |
| Fall | A pendant drop grows, pulls away, falls under gravity and kicks up two tips as it lands. |
| Bloom | Six lobes spread from a shared pool. Accents push individual lobes free before they return. |
| Braid | Two elastic streams cross, merge and pull apart as the bass opens the loops. |

Flow uses a shaded height field and simplified dynamics. Run `sh tools/compare.sh --flow` to preview the four new patterns together using the firmware renderer and the same synthesized music.

## Native USB audio

1. Connect FE-01 to the computer with a USB-C data cable. Tap the display, choose **USB AUDIO** and tap **DONE**.
2. Select **FE-01** as an audio output and play music. A computer can send stereo PCM directly to the device. No background app is required. FE-01 is silent and selecting it alone routes the music away from your speakers.
3. To listen through speakers on a Mac, [create a Multi-Output Device](https://support.apple.com/guide/audio-midi-setup/play-audio-through-multiple-devices-at-once-ams7c093f372/mac) in Audio MIDI Setup. Select the desired speakers as primary and FE-01 as the other output. Set both to 48 kHz and enable drift correction on FE-01. Adjust speaker volume before switching, or use the player volume.
4. Stop playback to let the fluid settle. While the host holds an open stream, digital silence will keep the USB input connected. Once the host releases it, tap **USE MIC** to resume room sound. You can also select MIC in the settings at any time.

The USB Audio Class 1.0 function accepts 48 kHz, 16-bit stereo playback. UsbMeter mixes and decimates it to 16 kHz for local analysis. The device sends no microphone audio over USB and its speaker amplifier stays off. A USB host is required. For a standalone EP-133 demo use MIC. To connect the EP-133 digitally through a Mac, use the sampler as the source in a DAW or in the optional Sidechain app.

## Optional serial bridge

The previous serial protocol is still available on the separate CDC interface. Native audio takes priority when both streams are present. To use the bridge, keep the Mac output on its regular speakers and close any audio stream to FE-01.

Run `make sidechain` from the repository root. With the board connected by USB, open **Ferrofluid Sidechain.app** in the parent folder. Choose **USB AUDIO** on the touchscreen and tap **DONE**. Select the board and one source in the app, then click **Start**.

- **Mac playback** analyzes the system mix and leaves the output route alone. Allow the [system audio permission](https://developer.apple.com/documentation/coreaudio/capturing-system-audio-with-core-audio-taps) when prompted. Protected media can be silent.
- **BlackHole 2ch** receives a dedicated DAW send. Route a send to BlackHole while keeping the master on your normal listening output.
- **Audio interface** uses the first stereo pair or mono input of the chosen Mac device. For an analog source use the interface's line input. The [board speaker connector](https://www.lcdwiki.com/res/ES3C28P/2.8inch_IPS_ESP32-S3_ES3C28P_ES3N28P_User_Manual.pdf) is an amplified output. macOS may request microphone permission for interface and virtual inputs.

The meters show the four levels sent to the ESP32. No recording is saved. During USB operation the visualizer ignores the onboard mic, even during digital silence. **Stop** releases the port. The display times out after 450 ms for serial data and about 150 ms for missing USB audio packets. Tap **USE MIC** on the waiting screen to resume standalone operation. A silent but connected stream stays in USB. Stop before flashing or opening a serial monitor. Refresh the list if devices change.

The app uses Core Audio and requires macOS 14.2 or later. Build it with `make sidechain`. For other audio software, the executable also accepts raw signed 16-bit little-endian mono PCM at 16 kHz on standard input. For example, after `make preview` run the following from the project root with the GUI stream stopped.

```sh
"./Ferrofluid Sidechain.app/Contents/MacOS/Ferrofluid" --pcm /dev/cu.usbmodem1101 < build/groove.pcm
```

This sends a timed visualization without playing the test track. The seven-byte serial format is defined in `Sidechain.h`.

## Build and run

Run these commands from the parent ESP32 folder with Arduino CLI and the Espressif Arduino ESP32 core installed. Use core 3.3.7 for the tested TinyUSB class driver API. The sketch uses only bundled libraries.

```sh
make build
make flash PORT=/dev/cu.usbmodem1101
```

Substitute the current port from `arduino-cli board list` in the examples. The running firmware creates a composite serial and audio device with a different port name from the bootloader. If upload cannot enter the bootloader automatically, hold BOOT while tapping RESET, release BOOT, then use the newly enumerated serial port. Flashing replaces the installed application and partition table. For the Arduino IDE, open `Ferrofluid.ino` and select ESP32S3 Dev Module, 16 MB flash, OPI PSRAM, USB-OTG (TinyUSB), USB CDC On Boot disabled and the 3 MB app / 9.9 MB FATFS partition scheme.

## Host checks

Run `sh tools/compare.sh` on macOS with FFmpeg and the Arial Bold font to compare all four modes on one synthesized track. The output is `FE01-motion.mp4`. The ESP32 computes each frame live and does not store or play this video.

- `make test` runs synthetic tones, envelope decay, idle, centering, band location, drop separation and return, crown variation, variable frame timing, display bounds, swipe, USB, sensitivity, seed and rendering tests with a C++17 compiler.
- `make preview` also requires FFmpeg with libx264. It creates `build/preview.mp4` from a synthesized beat passed through the firmware analyzer and renderer. The 38-second preview uses simulated taps and swipes to show the four views and settings panel. It uses no microphone recordings.

The board connections follow the [LCDWiki documentation](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display) and the [ES3C28P mic register guide](https://github.com/phodara/ESC28P_MIC_SPEC/blob/main/ES3C28P_MIC_SPEC.md). The ESP32 receives mic data on GPIO 6. Touch and audio share I²C on GPIO 16 and 15.

## Analog input

The stock build leaves the older single-channel sensing code disabled. Never connect a jack directly to GPIO2. See the [experimental interface](https://github.com/JoeyWangTW/FE-01-Ferrofluid/tree/interface) for the stereo design.
