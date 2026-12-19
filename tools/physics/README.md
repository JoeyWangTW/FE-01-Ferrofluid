# FE-01 motion reference

The desktop solver moves about 14,470 markers per run in three dimensions. It deposits velocity onto staggered faces, applies gravity, damping, a central restoring force and a cluster of prescribed potential wells, then projects velocities using a pressure solve. A blend of PIC and FLIP updates advects the particles. The slip plane is at z = 0. The pulse lasts 320 ms and the reference continues to 1.2 seconds. See [Bridson and Müller-Fischer’s fluid simulation notes](https://www.cs.ubc.ca/~rbridson/fluidsimulation/) for the underlying grid method.

This is a fluid simulation under an artistic force field. The prescribed wells set the preferred spike directions. It does not solve the magnetic interaction of the particles, model contact angles or use calibrated viscosity and surface tension. [Huang et al.](https://computationalsciences.org/publications/huang-2019-ferrofluids/huang-2019-ferrofluids.pdf) describe a fuller magnetic calculation. These checks measure fidelity to our simulated surface. They cannot establish physical accuracy against real ferrofluid.

## Reproduce

From the ESP32 project root with a C++17 compiler, Python 3.11, NumPy, SciPy and Pillow installed, run the following. The comparison video uses FFmpeg with libx264 and the macOS Arial Bold font.

```sh
python3 tools/physics/bake.py
python3 tools/physics/validate.py
```

The first command regenerates the embedded radius data. The second builds the C++ firmware renderer for the host and generates FE01-physics.mp4, CSV traces and checks.json under build/physics. The MP4 itself is in the project root. The clip plays at one quarter speed. It shows direct particle-density projection on the left and two views of the corresponding firmware mesh.

For each of three reference runs, the device stores 31 half-sphere surfaces sampled every 40 ms, each with 25 rings and 96 sectors at 1/12 cell radial resolution. Total storage is 223,200 bytes. This representation smooths sharp tips and cannot retain detached droplets or undercuts. Audio selects, blends and rotates the surfaces. Attack, release and rotation depend on the input.

## What was checked

For each 20 ms step, including times between stored samples, the reference projects a thresholded 3D particle-density grid along the camera rays. The firmware side is the oblique rasterizer output on a computer, with enclosed highlights filled for the silhouette measurement. Comparison uses the same source pulse and angle, before live music remaps time or blends different runs.

| Run | Mean silhouette IoU | Maximum height in cells, reference / mesh | Maximum radius in cells, reference / mesh |
| --- | ---: | ---: | ---: |
| 1 | 97.21% | 20.5 / 20.33 | 18.20 / 16.66 |
| 2 | 97.51% | 19.5 / 18.83 | 17.33 / 16.26 |
| 3 | 97.20% | 21.0 / 20.00 | 19.04 / 17.68 |

The mean intersection over union was 97.3% across 183 side views. Peak growth occurred within 40 ms of the reference. The longest lateral tips were shortened by about 6–8%. See checks.json for values in the order reference height, mesh height, reference radius, mesh radius.
