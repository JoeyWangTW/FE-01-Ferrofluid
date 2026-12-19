# FE-01 Corner

![Assembled enclosure](FE01-Corner.png)

This version follows the lower-left study. Its raised light gray bezel steps down 1.9 mm at the front and projects forward 1.1 mm on the right. A solid orange square sits 0.46 mm below the face. It doubles as the fourth PCB stop. The small round opening aligns with the board microphone. The case measures **93 × 61.6 × 21.6 mm**. Use these three parts together. Earlier lids and trays have different joints.

## Model and print files

Open [the colored STEP assembly](cad/FE01-Corner.step) to inspect or modify the design. The individual STEP files use the same assembled coordinates. The STL files in print are already oriented for the bed.

Each file in A1 is a separate single-color Bambu Studio project, sliced for the A1 with a 0.4 mm nozzle, PLA Basic, textured PEI, 0.16 mm layers, four walls, 20% infill and supports off. Use 100% size. Confirm filament and plate mapping before printing. Colors are approximate.

| Plate | Color | Orientation | Estimated mass | Total time |
| --- | --- | --- | ---: | ---: |
| [01-graphite](A1/01-graphite.3mf) | Graphite #56585B | Floor down | 28.87 g | 1 h 18 min |
| [02-light-gray](A1/02-light-gray.3mf) | Light gray #CBCCC9 | Display face down | 8.04 g | 41 min |
| [03-orange](A1/03-orange.3mf) | Orange #FF5500 | Square down, post up | 0.36 g | 11 min |

All three jobs have zero in-print color changes. Printer startup still uses time and material. The tiny orange part can share a plate with other orange parts. The four snap arms on 02 print upright. The narrowest exterior strip near each rear clip is a single extrusion. Do not pry at the long edges. Two optional latch coupons, 04 and 05, are provided in print. They test the snap engagement and spacing, independently of the full cosmetic rim.

## Dry fit

1. Try the two latch coupons in the intended filaments. Check the USB roof on the tray for bridge sag. The sliced opening has an approximately 11.2 mm unsupported span. Verify your cable reaches the recessed connector. The fit check used a rounded 15 × 7.6 mm plug shell.
2. With the front face down, seat the orange part from behind. The square goes into the aperture. The round post points toward the board and sits closer to the center of the right edge than the top edge. The post must line up with the upper-right mounting hole. Rotating the insert half a turn puts the post in the wrong position. Hold it in place while closing the case. The shoulders capture it when assembled.
3. Use a 46 × 33 × 8.1 mm inert spacer with a 0.5 mm allowance for adhesive first. Center it between the guides, 8 mm left of center, with room for the lead on the right. Confirm your actual wrapped pack, wiring and connector fit without pressure. Verify pack-specific clearance requirements before installing a cell.
4. Dry-fit the unpowered PCB on the four pins with USB-C on the right. Align the microphone at upper left. Press the perimeter near each latch to close. Avoid pressure on the display. Stop if there is resistance or the face will not sit flat. Use the short left-edge recess and a plastic pick to open it.

![Exploded view](stack.png)

The board and pack in the render are simplified envelopes. The render uses all three manufacturing meshes and a frame of the FE-01 firmware. Leads are omitted.

## Checks

The five STL files were checked for watertightness, single-body geometry and bed contact. CAD checks found no nominal solid overlap with the [ES3C28P board](https://www.lcdwiki.com/res/ES3C28P/ES3C28P_3D.zip), modeled battery or plug. The screen clearance is 0.40 mm. The closest battery-to-board gap is 1.701 mm. The PCB stops have 0.14 mm nominal clearance. See [fit log](fit.log). These are modeled values. The clip force, insert fit, cable and real pack clearances still need physical verification.

Rebuild with CadQuery 2.8 and Python 3.11. Run design.py with the extracted board STEP path as the optional first argument. Run check.py with trimesh and NumPy. Render in Blender 5.2 with render.py and optionally pass --top or --exploded after the argument separator.
