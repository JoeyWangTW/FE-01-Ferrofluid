# FE-01 display performance

The connected ES3C28P with an ESP32-S3, OPI PSRAM and a 40 MHz display bus reported these rates while using its onboard microphone. These are firmware frame submissions, measured over short intervals under varying audio. They are not independent measurements of LCD refresh.

| Stage | Observed 3D fps |
| --- | ---: |
| Sequential rendering and screen updates | 14.7 |
| Overlap drawing and screen transfer | 25.6 |
| Send the changed region and reuse internal memory | 34.4 |
| Split triangle drawing across cores | 47–48 |
| Restore just the previous footprint of each page | 53.3–56.9 |

The final 14 one-second reports averaged 54.8 fps. Other modes, large peaks, dragging and view changes can produce different rates. Idle deliberately stops repainting. The ESP32 sends no captured audio to the host. The settings, sensitivity and audio pipeline do not require the Mac.

Run `make test` for the full-screen and partial-update comparisons. Recompile the host tests with `-DTEST_SPLIT` to run both sides of the rasterizer split on a single host thread. The host check uses the same rasterization math. Task scheduling, panel transfers and PSRAM caching require the board.
