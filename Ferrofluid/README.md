# FE-01 Interface firmware

For connections, controls and USB modes see the [routing guide](../README.md) and [hardware checklist](../hardware/README.md). This branch uses the Pmod I2S2. Its settings are separate from Standalone.

## Views

The device draws each frame from the current audio input. Motion settles to a still frame in silence. The first boot of the 3D update opens Fluid in 3D and keeps the existing source and sensitivity.

**Drag the fluid** in any direction in FLUID or FLOW. You can move across the full screen without changing views. To switch, start on clear space in the outer 40 pixels of either side. Swipe inward at least 48 pixels and lift. Start on the right to advance or on the left to go back. A swipe never pulls the drop. Tap anywhere for settings.

**FLUID** has three views. The selected angle is saved.

1. **3D** looks across the drop. Peaks grow upward at the crown and outward around the perimeter. The closest surfaces hide the ones behind them.
2. **TOP** looks down at the same geometry, with a slight tilt to show the sides of the spikes.
3. **CLASSIC** retains the previous centered drop with 21 angular modes. Drag to move the virtual magnet. The [wave dispersion relation](https://labo.msc.u-paris.fr/~falcon/WT/Papiers/Ferro/PhysRevLettWTFerro.pdf) informs the restoring and destabilizing terms.

The first two views draw on three desktop particle simulations. The ESP32 interpolates the stored shapes, rotates them and calculates reflections, depth and visibility live. The mic sets how fast and how far the peaks travel. The embedded renderer splits the mesh between the CPU cores. A second display page lets drawing overlap the previous transfer. All views send just the changing area when possible. See the [simulation method and comparison](../tools/physics/README.md) for details and limitations.

- **EQ** spreads frequencies from left to right across a shared pool. Bass peaks move more slowly than treble peaks. Neighboring peaks draw fluid from one another, so their width and height change together. Strong hits can pinch off a bead above or below the pool. Its return sends a ripple along the surface. MIC, LINE and native USB audio use ten bands from 50 Hz to 6.5 kHz. The optional serial app sends three bands. The levels are relative.
- **PULSE** starts as a smooth circle. A sharp attack lifts a crown of spikes that soften and rebound as the drop relaxes. The crown changes orientation and shape between hits. Overall size follows broadband RMS on MIC, LINE and native USB, or the three levels from the optional serial app.
- **FLOW** uses the same side-edge swipes to change patterns. In Twins, a bridge stretches between two drops, breaks and reforms. In Ring, waves travel both ways around the loop. In Orbit, three streams trail the paths of their tips. The device remembers the last pattern.

## Host checks

Run `sh tools/compare.sh` on macOS with FFmpeg and the Arial Bold font to compare all four modes on one synthesized track. The output is `FE01-motion.mp4`. The ESP32 computes each frame live and does not store or play this video.

- `make test` runs synthetic tones, envelope decay, idle, centering, band location, drop separation and return, crown variation, variable frame timing, display bounds, swipe, USB, sensitivity, seed and rendering tests with a C++17 compiler.
- `make preview` also requires FFmpeg with libx264. It creates `build/preview.mp4` from a synthesized beat passed through the firmware analyzer and renderer. The 38-second preview uses simulated taps and swipes to show the four views and settings panel. It uses no microphone recordings.

The board connections follow the [LCDWiki documentation](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display) and the [ES3C28P mic register guide](https://github.com/phodara/ESC28P_MIC_SPEC/blob/main/ES3C28P_MIC_SPEC.md). The ESP32 receives mic data on GPIO 6. Touch and audio share I²C on GPIO 16 and 15.
