# Hardware

The PCB was designed in EasyEDA around an **ESP32-S3-Zero** module with five 3-pin screw terminals. Each terminal carries two inputs and a ground, so one stereo (TRS) jack, or two mono jacks, can be wired to it.

![Schematic](schematic.png)

*The schematic. The editable project, Gerbers and BOM are listed under Files below.*

## Circuit per input
* A clamp diode to GND and another to 3V3; see the revision 1 clamp-voltage issue below
* A 1 kΩ series resistor between the clamp and the terminal (R1 to R10)
* A 1 MΩ resistor from the terminal to GND (R11 to R20)

Input *n* is on GPIO *n*. Inputs 1 and 2 share the first terminal (U1), 3 and 4 the second, and so on.

## Parts (from the schematic)
| Ref | Part | Qty |
|---|---|---|
| ESP32 | ESP32-S3-Zero module (LCSC C9900152785) | 1 |
| U1 to U5 | KF350-3.5-3P screw terminal, 3.5 mm pitch (LCSC C474893) | 5 |
| R1 to R10 | 1 kΩ, through-hole 1/4 W | 10 |
| R11 to R20 | 1 MΩ, through-hole 1/4 W | 10 |
| D1 to D20 | 1N4007 diode, DO-41 through-hole | 20 |

The full export is in [`bom.csv`](bom.csv).

## Known issues in revision 1
* **Copper pour too close to traces.** On the first boards some traces ran too close to the ground pour and the copper had to be cut by hand. In EasyEDA, the clearance between the pour and other copper is the *Copper/Plane Zone* row in *Design Rules, Spacing*. It was 0.254 mm. Raise it to 0.4 mm or more, rebuild the copper regions, then run the design rule check.
* **Track to track spacing** is also tight at 0.102 mm. 0.2 mm or more gives more margin.
* **BOM resistor parts are wrong.** In the export both resistor rows, the 1 kΩ and the 1 MΩ, list the same manufacturer part (a 1 MΩ one) and have no supplier part number. Assign the right part to each row in EasyEDA before ordering from this file.
* **1N4007 clamps higher than the ESP32 allows.** A 1N4007 starts conducting at roughly 0.6 V, so each input can rise to about 3.9 V before the diode to 3V3 takes over. The ESP32-S3's absolute maximum input is around 3.6 V, so check its datasheet. The 1 kΩ series resistor limits the current, but a Schottky diode, such as a 1N5819 or BAT85, clamps lower and is the safer choice for revision 2.
* **1 MΩ pulldowns are high for noisy lines.** They are fine for a piezo with a built-in shunt resistor, but an undriven line, such as the ring of a stereo jack, picks up mains hum through them. 100 kΩ to 220 kΩ would be quieter. The firmware's internal pull-up on input 2 makes this irrelevant for the rim switches of a Yamaha 3-zone pad. A 1 MΩ resistor was also fitted across ring and sleeve on the pictured build during testing; it is not required.

## Files
| File | What it is |
|---|---|
| [`madge-ician.epro2`](madge-ician.epro2) | The editable EasyEDA Pro project (schematic and PCB). Open it with File, then Open, in EasyEDA Pro |
| [`schematic.pdf`](schematic.pdf) | Schematic as a PDF |
| [`schematic.png`](schematic.png) | Preview of the schematic |
| [`bom.csv`](bom.csv) | Bill of materials exported from EasyEDA |
| [`gerbers/Gerber_PCB1_2026-12-12.zip`](gerbers/Gerber_PCB1_2026-12-12.zip) | Gerber and drill files, exported from EasyEDA Pro on 2026-12-12. Two copper layers, about 76 x 90 mm |
