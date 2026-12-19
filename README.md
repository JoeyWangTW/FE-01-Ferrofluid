# FE-01 Interface

Experimental stereo USB audio interface and ferrofluid visualizer for the ES3C28P. The bench design adds a [Digilent Pmod I2S2](https://digilent.com/shop/pmod-i2s2-stereo-audio-input-and-output/) with a stereo ADC, a stereo DAC and two 3.5 mm TRS jacks. The ESP32 supplies the clocks. The microphone stays local. Use the [main branch](https://github.com/JoeyWangTW/FE-01-Ferrofluid) for the unmodified display and all seven Flow patterns. This fork retains the original three patterns. The shared printable cases have no provision for the two jacks.

**Status** — Firmware and host tests are included. The converter, cable, power margin, host enumeration and end-to-end audio are unverified. No enclosure fit has been established. Read the [wiring and bring-up guide](hardware/README.md) before connecting anything.

## Using the interface

Tap the visualizer. Choose **LINE** or **USB** under INPUT for the signal that moves the fluid. Tap **ROUTING** at the top. Selections take effect immediately. Tap **DONE** to return to the visualizer. A change of source or a restart mutes both outputs. The routing choice stays active when a host closes and reopens its stream. Select MUTE before changing hosts.

| Routing | LINE selected | USB selected |
|---|---|---|
| MUTE | Visualize line only | Visualize USB only |
| LINE OUT | Monitor the instrument on speakers | Play the phone or computer on speakers |
| USB OUT | Record the instrument on the host | Return playback to a recording app on the same host |
| BOTH | Monitor and record the instrument | Play on speakers and return to the host |
| DUPLEX | Record line while playing USB on speakers | Same audio paths, visualize USB instead |

**MIC** always visualizes the onboard mic locally with both outputs silent. The built-in speaker amplifier stays off. Sensitivity changes the animation only. The analog output has a fixed digital pad of about 6 dB. Start with the destination volume low. USB recording uses a full-level feed.

**USB OUT** means the host sees FE-01 Interface as a recording input. A recording app must open that input. When returning USB playback to the same host, disable software input monitoring first to avoid feedback. The single USB-C connection cannot relay sound to a second USB peripheral. iPhone support depends on the recording app and still needs a hardware test.

**LINE to LINE** passes through the converters and needs power. There is no passive bypass. For an EP-133, connect its line output to the blue input and the green output to powered speakers. Choose LINE and BOTH to record that setup. Avoid returning the green output to the same signal chain feeding the blue input.

## Build and verify

Use Arduino ESP32 core 3.3.7 and Arduino CLI. Run `make test` and `make build` here. Output goes to `build/interface/`. Use `make flash PORT=/dev/cu.usbmodem…` only after checking the port and harness. Interface settings use the separate `fe01_io` namespace. Reinstall the main branch to go back to the no-solder version.

- [Controls and renderer](Ferrofluid/README.md)
- [Wiring, signal path and hardware acceptance tests](hardware/README.md)
- [Host checks for routing, descriptors, buffering and touch](tools/interface_test.cpp)
