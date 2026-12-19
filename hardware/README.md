# Two-jack bench prototype

The candidate is the **Digilent Pmod I2S2, 410-379**, with CS5343 stereo ADC and CS4344 stereo DAC. The similar Pmod I2S and the PCM5100 breakout only convert playback. A single ordinary stereo TRS socket can switch directions with extra circuitry, but cannot carry independent stereo input and output simultaneously. Two dedicated sockets support monitoring and recording together.

## Harness proposal

This table targets the [ES3C28P schematic](https://www.lcdwiki.com/res/ES3C28P/2.8inch_ESP32-S3_Display_Schematic.pdf), the [Pmod I2S2 schematic](https://digilent.com/reference/_media/reference/pmod/pmodi2s2/pmodi2s2_sch.pdf) and the [Pmod I2S2 Rev A pin table](https://www.fdi.ucm.es/profesor/mendias/das/docs/pmodi2s2_rm.pdf). Confirm the PCB revisions, contact numbering and continuity before applying power. Check the displayed pin labels against the physical connectors. Cable colors vary.

Power down both boards and unplug the LiPo and USB before wiring. Set **JP1 on the Pmod to SLV** before joining clock inputs. Master mode can drive the same clock lines as the ESP32. Use short conductors with ground returns. Each paired clock connection below fans one source out to two inputs.

| ES3C28P signal | Pmod J1 pin(s) | Purpose |
|---|---|---|
| P3 GPIO2 | 1 and 7 | MCLK, 12.288 MHz nominal |
| P3 GPIO21 | 2 and 8 | LRCK, 48 kHz nominal |
| P3 GPIO14 | 3 and 9 | SCLK, 3.072 MHz nominal |
| P2 TXD0, GPIO43 | 4 | ESP32 to DAC SDIN |
| P2 RXD0, GPIO44 | 10 | ADC SDOUT to ESP32 |
| P4 GND | 5 and 11 | Common ground |
| P4 3V3 | 6 and 12 | Proposed 3.3 V supply, verify rail headroom |

Leave GPIO3, both P4 I²C signals and the P2 supply disconnected. P2 UART is repurposed. Do not attach a UART adapter. USB serial logging remains available. UART boot traffic can appear on TXD0, so check startup transients before connecting speakers. GPIO2 is now a clock output. **Remove the old analog sensing circuit** if fitted. Never connect a jack directly to GPIO2 or to the amplified JP3 speaker pair.

The [display manual](https://www.lcdwiki.com/res/ES3C28P/2.8inch_IPS_ESP32-S3_ES3C28P_ES3N28P_User_Manual.pdf#page=16) describes 4-pin 1.25 mm headers. Check the mating profile and connector orientation. Use a suitable cable or adapter to the Pmod 2×6 header. The two line jacks are for line-level equipment. Use powered speakers or a mixer for listening.

## Signal path

I²S0 keeps the existing 16 kHz ES8311 mic. I²S1 uses [paired TX and RX channels](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/i2s.html) with 32-bit stereo slots. The upper 16 bits feed the router. USB Audio Class 1.0 advertises two 48 kHz, 16-bit stereo streams. The playback and recording buffers independently correct slow clock drift using linear interpolation. They target roughly 5 ms of queued audio each. This is a design target, not measured latency. The visualizer takes a separate mono tap after routing and decimates to 16 kHz. The serial Sidechain app sends levels only and cannot feed an audio output.

## First hardware checks

1. Keep speakers disconnected. With the Pmod disconnected, verify the header voltage and polarity. Confirm the regulator and USB source have headroom for the added load. With power removed, verify the harness again and set SLV. Start with a current-limited supply and check the 3.3 V rail under load before testing on a phone.
2. With the interface build, scope the three clocks, data direction and boot transients. Check for a stable 64 bit clocks per sample pair. The passive module has no discovery bus. A LINE indicator only confirms the ESP32 is reading I²S frames.
3. On a computer verify FE-01 Interface has two playback and two capture channels at 48 kHz. Confirm startup and MIC transmit digital silence. Keep DAW monitoring off. Select USB and USB OUT and record separate left and right test tones.
4. Play a quiet test tone from the host to LINE OUT. Check the green jack into a line input. Feed an independent quiet source into blue, then check LINE to USB OUT, LINE OUT and BOTH. Check for crosstalk and clipping.
5. Use DUPLEX with different tones in each direction. Verify the USB recording contains only blue input and green output contains only host playback. Confirm changing the visualization sensitivity leaves levels unchanged.
6. Exercise source changes, reconnect, sleep and wake, and all display views. Watch serial counters for overruns, underruns, I²S errors, free heap and frame rate during a long run. Measure round-trip latency. Repeat on iPhone, then check battery runtime and physical clearances before designing a case.
