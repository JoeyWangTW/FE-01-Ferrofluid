# FE-01 C · Snap-off back

![Assembled FE-01 showing the release on its left edge](FE01-C.png)

This 93 × 61.6 × 21.6 mm enclosure uses the same light gray bezel and orange insert as the other Corner trays. There is no switch, hatch, screw or extra wiring. The case has a solid back with an 18 mm wide, 2.2 mm deep opening at the left seam for a fingernail or plastic pick. The left snaps overlap by 0.32 mm and the right snaps by 0.48 mm in CAD. The smaller overlap is intended to ease removal. Retention and repeated openings need a physical test.

## Choose one print

| Parts | A1 project | Estimate | Changes during print |
|---|---|---|---|
| Already have the Corner bezel and orange square | [Graphite tray only](A1/FE01-C-tray.3mf) | 1 h 18 min · 28.75 g | 0 |
| Starting from scratch | [Three parts, print by object](A1/FE01-C-trio.3mf) | 1 h 51 min · 37.50 g | 2 |

The estimates come from Bambu Studio for an A1, 0.4 mm nozzle, PLA Basic on textured PEI, 0.16 mm layers, four walls, 20% infill, supports off. Startup priming is separate from color changes. The three-part plate uses light gray, orange and graphite. Check filament mapping and print-head clearance in your slicer before printing. Re-slice for your own machine. Keep the tray floor down, the bezel face down and the orange post up. The [STLs](print) are oriented for the bed. Use [the STEP assembly](cad/FE01-C.step) to modify the fit.

## Assemble and open

1. Dry-fit the empty tray, bezel and insert first. Check that the USB opening clears your cable and that the roughly 11 mm roof span printed cleanly. Check that the left edge releases without levering hard. Stop if the snaps bind or stress whitening appears.
2. Test the battery recess with a 46 × 33 × 8.1 mm inert spacer and 0.5 mm allowance for adhesive. The guides and board stops are unchanged from [Corner](../corner/README.md). Check the actual pack, lead routing and adequate clearance before installing electronics. The battery is optional.
3. Place the orange square through the back of the bezel with its post aligned to the upper-right PCB mounting hole. Seat the board on the tray pins with USB-C to the right. Seat the right clips first, then press the bezel edges near the left clips. Keep pressure off the glass.
4. To disconnect for storage, remove USB power, keep the case face up and lift at the **left recess** with a shallow plastic pick. Release the left pair first, then the right. Catch the loose orange insert. Lift the board only far enough to reach the plug without straining the leads. Grip the plug housing and slide it along its mating direction. [Connector handling guide](https://www.ifixit.com/Guide/Recognizing%2B%26%2BDisconnecting%2BCable%2BConnectors/25629)
5. Check the unplugged lead is clear of the clips, posts and case seam before closing. Reconnect the battery before charging it through the board. If the lead cannot reach comfortably, use the [rear access tray](../power/README.md) instead.

![Assembly with simplified board and battery envelopes](stack.png)

The images use the printable meshes with simplified electronics. Wires are omitted. The [CAD checks](check.log) show no nominal intersections with the board, pack, bezel or insert. The tray is a subtractive change to the original. Slicer checks confirmed the left release and inner relief in the generated paths. The real latch force, lead length, USB bridge and pack fit still require testing.

To regenerate the tray, keep the sibling corner directory, install CadQuery 2.8, trimesh and NumPy in Python 3.11 and run `python design.py` here. Optionally pass the path to the [board STEP](https://www.lcdwiki.com/res/ES3C28P/ES3C28P_3D.zip) for collision checks. Render with Blender 5 using `blender -b --factory-startup -P render.py` and add `-- --exploded` for the second view.
