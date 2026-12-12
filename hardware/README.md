# Hardware

The PCB was designed in EasyEDA around an **ESP32-S3-Zero** module with five 3-pin screw terminals. Each terminal carries two inputs and a ground, so one stereo (TRS) jack, or two mono jacks, can be wired to it.

![Schematic](schematic.png)

*Preview of the schematic. The editable project, Gerbers and BOM will be added here once the layout is corrected, see below.*

## Circuit per input
* A clamp diode to GND and another to 3V3, to keep the signal inside 0 V to 3.3 V
* A 1 kΩ series resistor between the clamp and the terminal (R1 to R10)
* A 1 MΩ resistor from the terminal to GND (R11 to R20)

Input *n* is on GPIO *n*. Inputs 1 and 2 share the first terminal (U1), 3 and 4 the second, and so on.

## Parts (from the schematic)
| Ref | Part | Qty |
|---|---|---|
| U | ESP32-S3-Zero module | 1 |
| U1 to U5 | KF350-3.5-3P screw terminal, 3.5 mm pitch | 5 |
| R1 to R10 | 1 kΩ | 10 |
| R11 to R20 | 1 MΩ | 10 |
| D1 to D20 | Clamp diode (check the part number in the EasyEDA BOM export) | 20 |

## Known issues in revision 1
* **Copper pour too close to traces.** On the first boards some traces ran too close to the ground pour and the copper had to be cut by hand. In EasyEDA, the clearance between the pour and other copper is the *Copper/Plane Zone* row in *Design Rules, Spacing*. It was 0.254 mm. Raise it to 0.4 mm or more, rebuild the copper regions, then run the design rule check.
* **Track to track spacing** is also tight at 0.102 mm. 0.2 mm or more gives more margin.
* **1 MΩ pulldowns are high for noisy lines.** They are fine for a piezo with a built-in shunt resistor, but an undriven line, such as the ring of a stereo jack, picks up mains hum through them. 100 kΩ to 220 kΩ would be quieter. The firmware's internal pull-up on input 2 makes this irrelevant for the rim switches of a Yamaha 3-zone pad.

## To add
* EasyEDA project export (`.epro` or JSON)
* Gerbers, for the corrected layout only
* BOM with LCSC part numbers
* Schematic PDF
