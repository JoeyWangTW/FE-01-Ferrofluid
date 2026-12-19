# FE-01 Corner · hard power off

Choose **one** graphite tray. Keep the original [light gray bezel](../corner/A1/02-light-gray.3mf) and [orange post](../corner/A1/03-orange.3mf). Both versions stay at 93 × 61.6 × 21.6 mm and retain the four snap clips, mic and USB-C opening.

| Option | Best use | A1 plate | CAD assembly | Estimate |
|---|---|---|---|---|
| A · recessed slide switch | Daily use | [Tray](A1/FE01-A.3mf) | [STEP](cad/FE01-A.step) | 28.87 g · 1 h 19 min |
| B · rear plug access | Occasional storage, no switch wiring | [Tray and hatch](A1/FE01-B.3mf) | [STEP](cad/FE01-B.step) | 29.11 g · 1 h 21 min |

The board's [power circuit](https://www.lcdwiki.com/res/ES3C28P/2.8inch_ESP32-S3_Display_Schematic.pdf) uses one battery connection for both discharge and charging. With that connection open the board draws no power from the pack. The cell still self-discharges and its protection circuit stays connected. USB-C can run the display independently.

| Battery connection | USB-C unplugged | USB-C powered |
|---|---|---|
| Off or disconnected | Device off | USB operation only |
| On or connected | Battery operation | USB operation and charging available |

## A · daily switch

![Switch on the left end](switch.png)

The recess sits below the lid release on the left end. The separate orange corner remains a PCB stop. The nominal actuator tip sits 0.25 mm inside the case outline. Check that both positions are reachable with a fingertip or nail before installing any electronics.

![Switch location and pack envelope, with PCB removed](inside.png)

**Parts** — The pocket assumes an [E-Switch 600SP1S2M1Q](https://www.mouser.com/datasheet/2/140/600SP1S2M1Q-3452395.pdf), a matching insulated battery extension, thin mounting tape and heat shrink. Check availability and fit before printing. The housing is 14 × 7.8 mm in front view and 8.46 mm deep, with a 3 × 3 mm stem, 2.8 mm projection and 4 mm travel. Similar switches can differ.

**Make the harness off the device.** Remove USB and unplug the pack. Work only on the loose extension with both ends disconnected. Never cut live battery wires or solder directly to a cell. Use this switch as a two-terminal disconnect.

```
Pack +  ─── extension ─── 2 (common) ─╱ ─ 1 ─── extension ─── BAT+  JP1 pin 1
                                      3     unused, insulated
Pack −  ─────────────── continuous extension ────────────── GND   JP1 pin 2
```

1. Use the drawing to identify the terminals. The switch joins 2 to 1 in one position and 2 to 3 in the other. Insulate each joint and the spare terminal separately. With the harness disconnected, meter both positions, verify the negative path stays continuous and check for shorts between conductors.
2. Dry-fit the switch first with the actuator through the slot. Seat it against the stops between the rails. The model allows 0.2 mm of mounting tape under the switch. Check that tape retains it during repeated operation. Do not let the leads hold it in place.
3. Run flexible insulated leads around the pack perimeter, through the break in the left guide toward the near long wall. Keep them clear of the clips, PCB pins and pouch. Allow strain relief and secure the mating connector in free space. Verify there is enough room for the actual bends, insulation and connector before fitting the battery.
4. Set the switch to off before connecting the verified pack. For storage unplug USB and turn the switch off. To charge, switch on and connect USB-C.

## B · occasional plug access

![Rear access with the cover beside the case and the socket empty](access.png)

Use the plug directly only if it mates correctly. With USB removed, lift the cover at its recess using a plastic pick, keeping the tip at the rim. The socket faces the nearest long edge. Grip the plug housing and slide it parallel to the board toward that edge. Never pull the wires or lever against the PCB or pack. Keep disconnected contacts protected and clear of the hatch ribs.

The aperture is about 17 × 19 mm, with only about 6 mm from the socket face to the wall. Try an unpowered mating plug before installing a battery. If you can't grip, withdraw and stow it easily, open the snap-on face instead. The cover is a friction fit with small pads at nominal line contact. Check retention and removal before use.

## Dry fit and battery checks

- Test with an inert 46 × 33 × 8.1 mm spacer first. Allow an additional 0.5 mm underneath for mounting material. With the screen facing up and USB on the right, center the spacer 3.5 mm left of center for A or 11.7 mm left for B. Leads exit to the right. Verify the real wrapped cell dimensions, protection PCB, lead exit and pack manufacturer's clearance requirements.
- Use a [protected single-cell pack](https://learn.adafruit.com/li-ion-and-lipoly-batteries/protection-circuitry) compatible with the board's charger. Confirm the charge voltage and permitted current against the pack documentation and [board specifications](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display). Verify actual polarity at a shrouded breakout in DC voltage mode before mating. The two-pin 1.25 mm pitch alone cannot establish housing fit or polarity. Stop if unsure.
- Fit the bare PCB and check the cable, clips and orange stop with the spacer. Nothing should press on the cell or display. Retain the pack with suitable pack-safe mounting material. Never squeeze or fold the pouch to close the case. Avoid charging unattended. Stop using any hot, damaged or swollen cell.
- To reopen the assembly use the upper pick recess on the left end. Keep the tool away from the lower switch. See the [original Corner instructions](../corner/README.md) for bezel and orange stop orientation. The tray positions above replace the original battery offset.

## Verification

Bambu Studio sliced the 0.4 mm A1 projects in graphite PLA Basic on textured PEI at 0.16 mm with four walls, 20% infill, no supports and no in-print filament changes. Startup priming still consumes material. Print at 100%. Check the USB bridge and the two roofs over the switch before assembly. The sliced switch slot first spans about 7.2 mm at Z 7.72 mm. The wider finger recess is 13.8 mm across before corner rounding. For B, the toolpaths retain the ledge and both raised rails. Check for first-layer expansion, sag and tight spots with electronics removed.

[Geometry checks](fit.log) cover single watertight meshes, nominal enclosure fit, the [vendor board model](https://www.lcdwiki.com/res/ES3C28P/ES3C28P_3D.zip), the pack envelope and switch geometry. Minimum pack-to-board distances are 1.442 mm for A and 1.701 mm for B. These are digital prototypes. Wire routing, mounting tape, connector extraction, switch feel, charging and long-term retention still need physical testing. Renders use the print meshes and simplified electronics with wiring omitted.

Run design.py with Python 3.11 and CadQuery 2.8, optionally supplying the extracted board STEP as the first argument. Run check.py with trimesh and NumPy. Blender 5 renders the assembled switch view with render.py by default. Pass --inside or --access after the Blender argument separator for the other views.
