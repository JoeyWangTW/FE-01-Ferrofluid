# FE-01 enclosures

All four Corner trays share a 93 × 61.6 × 21.6 mm external envelope, a light gray bezel and an orange insert. Choose **one** tray. The display, microphone and USB-C work without a battery. The orange square locates the PCB and has no electrical function.

| Tray | When to choose it | Files |
|---|---|---|
| C · easy-open | Disconnect the pack by lifting the bezel. No switch or loose hatch. | [Assembly](snap/README.md) · [Three-color A1 plate](snap/A1/FE01-C-trio.3mf) · [Tray only](snap/A1/FE01-C-tray.3mf) |
| Original Corner | Firm four-clip closure and shallow pick recess | [Parts, latch coupons and guide](corner/README.md) |
| B · access hatch | Reach the plug through the back | [Tray and cover](power/README.md) |
| A · recessed switch | Daily power control using a separate harness | [Tray and wiring](power/README.md) |

![Exploded illustration of the snap-off case](snap/stack.png)

## Portable mic build

Start with USB power. For a battery build, confirm the exact board revision, charger compatibility, connector orientation, polarity, permitted charge current and pack clearance against the [board documentation](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display) and your protected pack's data sheet. The CAD envelope is a fit reference only. Use an inert spacer before fitting electronics. Leave space for the leads and avoid compressing the pack. The [display schematic](https://www.lcdwiki.com/res/ES3C28P/2.8inch_ESP32-S3_Display_Schematic.pdf) shows the battery connection and USB power path.

## Printing

The Bambu Studio projects target an A1 with a 0.4 mm nozzle. Verify the target printer, plate, filament mapping and clearance and slice locally before printing. Use the oriented STL files on other printers. CAD models use millimeters. The [original tray generator](corner/design.py) creates the starting geometry used by the other designs. The electronics in the renders are simplified. None of the cases has a mounting bay for the experimental two-jack module.
