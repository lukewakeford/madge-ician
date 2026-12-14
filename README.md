# The Madge-ician

A USB-MIDI drum pad interface built around an **ESP32-S3**, with ten physical inputs and a web console for real-time configuration.

Inputs 1 and 2 are wired to a single stereo jack for a **Yamaha 3-zone pad** (such as the TP65S): a head piezo plus left and right rim switches. Inputs 3 to 10 are mono piezo pads.

<table>
  <tr>
    <td align="center" width="220"><a href="docs/board-built.jpg"><img src="docs/thumb-board.jpg" alt="The assembled board" width="200" height="200"></a></td>
    <td align="center" width="220"><a href="docs/pcb-render.jpg"><img src="docs/thumb-render.jpg" alt="3D render of the PCB" width="200" height="200"></a></td>
    <td align="center" width="220"><img src="docs/thumb-breadboard.jpg" alt="Breadboard test" width="200" height="200"></td>
    <td align="center" width="220"><img src="docs/thumb-pcbtest.jpg" alt="First PCB test" width="200" height="200"></td>
  </tr>
  <tr>
    <td align="center" width="220">Assembled board</td>
    <td align="center" width="220">PCB render</td>
    <td align="center" width="220">Breadboard test</td>
    <td align="center" width="220">PCB test</td>
  </tr>
</table>

**Jump to:**
* [How to Use](#-how-to-use)
* [How the Trigger Engine Works](#-how-the-trigger-engine-works)
* [Web Console Configuration](#-web-console-configuration)
* [Hardware & PCB](#-hardware--pcb)
* [Repository Layout](#-repository-layout)
* [License](#-license)
* [Hardware README](hardware/README.md): schematic, BOM, Gerbers and known issues
* [Firmware README](firmware/README.md): build, flash, debug logging and the SysEx protocol

## 🚀 How to Use

1. **Connect.** Wire each pad to a screw terminal (signal and `GND`; each terminal serves two inputs, e.g. `1`, `GND`, `2`). A Yamaha 3-zone pad goes on terminal 1 with a stereo (TRS) cable: tip is input 1, ring is input 2. Plug the board in with USB-C. It shows up as a USB-MIDI device called **Madge-ician**, with no driver needed.
2. **Enable inputs.** Open the [web console](https://madge.lukewakeford.co.uk/) in Chrome, Edge or Brave, pick an input and switch **Enabled** on (only the three-zone pad starts enabled). Hit the pad to see it in the MIDI monitor, adjust the **Threshold** if needed, then click **Save Settings** to keep the changes.
3. **Play sounds.** In a sampler such as [Sitala](https://decomposer.de/sitala/) or a DAW instrument, choose Madge-ician as the MIDI input and match the channel (1 by default). Hit a pad.

### The MIDI messages
* With a note configured, each accepted hit sends a Note On with velocity 1 to 127, followed by a Note Off 50 ms later. Leave the note empty for utility-only output.
* Configure each input's note in the console. The list button offers General MIDI drum presets, including kick 36, snare 38 and closed hi-hat 42.
* The factory notes are 60, 62 and 63 for the three-zone pad's center, left and right, then 64, 65, 67, 69, 71, 72, 74 and 76 for console inputs 2–9. Choose notes that match the sounds in your instrument. **Reset All Inputs to Factory Defaults** restores these values.

## 🥁 How the Trigger Engine Works
1. **High-Speed Sampling:** The ESP32-S3 continuously samples the analog inputs.
2. **Threshold:** When a piezo voltage exceeds the `Threshold`, a scan window opens. After a hit, the threshold temporarily rises in proportion to the peak and decays back to reduce after-ring.
3. **Peak Detection:** For the length of the `Scan Time` the highest reading is kept, and that peak sets the velocity. Peaks are measured in raw 12-bit ADC counts (0-4095).
4. **Re-trigger Masking:** After a hit the input is muted for the `Mask Time` and re-arms once the signal has settled below the threshold. This ignores the physical vibration of the pad.
5. **Note-Off:** Notes are released automatically 50 ms after the Note On.

### The 3-zone pad (inputs 1 + 2)
* **Head:** Input 1 is read as a normal piezo and sets the velocity of every hit.
* **Rim switches:** Input 2 is the ring of the stereo jack. It is read as a DC level with an internal pull-up: open at rest, about 0.5 kΩ to ground when the left side is squeezed, about 10 kΩ when the right side is.
* **Notes and colors:** Console input 1 contains separate notes and flash colors for the center and each rim. The rim switches can be enabled or disabled together; rim hits require the center input to be enabled.
* **Needs a stereo (TRS) cable.** A mono cable leaves the rim switches disconnected.

## 🎛 Web Console Configuration
Configure inputs, notes, colors and trigger settings in real time through the web console.

![Web console showing three-zone settings, input meters, MIDI monitor and global settings](docs/web-console.png)

* **URL:** [madge.lukewakeford.co.uk](https://madge.lukewakeford.co.uk/)
* **Live Sync:** The console pulls current settings from the ESP32-S3 via SysEx on connection.
* **Layout:** Pick an input with the number row, then edit it in the left panel. Console input 1 combines physical inputs 1 and 2 for the three-zone pad; console inputs 2–9 correspond to physical inputs 3–10. The input meters and MIDI monitor are in the middle and global settings are on the right.
* **Input tabs:** **Notes & Colors** contains the MIDI notes and hit colors. **Utilities** configures one optional utility action per input, with separate actions for the center, left rim and right rim of input 1. **Trigger** contains threshold, mask time and scan time; these settings are shared by all three zones of input 1.
* **Utility actions:** Choose a fixed-value CC, velocity CC, alternating-value CC, or Program Change. Utility messages use their own MIDI channel or follow the global channel. They are sent alongside notes; clear a zone's note field to send only its utility action. An empty note does not disable triggering or the hit color. Both the input and, for rim actions, the rim switches must be enabled.
* **Utility values:** CC numbers and fixed values range from 0 to 127; velocity CC uses the hit velocity (1–127). Toggle CC starts with **Value**, then alternates with **Alternate Value**; restarting the board or editing the action resets the toggle. Program Change uses values 0–127, which some software displays as programs 1–128. Utility actions and empty notes require updated firmware. New and upgraded boards default to notes enabled and utilities off.
* **MIDI monitor:** Displays Note On, CC and Program Change messages. Utility actions use the same threshold, scan, mask and crosstalk filtering as notes. Clock and tap-tempo output are not included.
* **Input meters:** Switch on **Monitoring** above the MIDI monitor to see each enabled piezo's recent raw peak (0–4095) and base threshold marker, including signals below the threshold. The three-zone pad uses its center piezo for all zones. Monitoring starts off, pauses while the tab is hidden, and stops when the console closes. The threshold may temporarily rise after a hit; masking and crosstalk can also prevent a note. Metering and separate right rim color require updated firmware.
* **Persistent Storage:** Changes apply live. Use **Save Settings** (top right) to write them to the ESP32's non-volatile storage (NVS) so they persist after power cycles.
* **Demo Mode:** Explore the interface without a board connected.
* **Works offline:** After the first visit the console is cached by a service worker (`sw.js`), so it opens with no internet connection. It checks for a newer version in the background each time, and you get the update the next time you open it.
* **Note:** Requires a Chromium-based browser (Chrome, Edge, Brave) for WebMIDI support.

## 🛠 Hardware & PCB
The hardware connects piezo-electric drum pads to the ESP32-S3.

* **MCU:** ESP32-S3 with native USB-MIDI.
* **Inputs:** 10 screw terminal inputs for secure wiring. Input *n* is on GPIO *n*.
* **Input circuitry:** Each input has supply-rail clamping diodes, a 1 kΩ series resistor and a 1 MΩ pulldown.

**Hardware notice:** Revision 1's clamp diodes may allow input voltage to exceed the ESP32-S3's absolute maximum. Review the [known hardware issues](hardware/README.md#known-issues-in-revision-1) before building or using the board.

## 📁 Repository Layout
* [`firmware/`](firmware/): the ESP32-S3 sketch, build and flash instructions, and the SysEx protocol
* [`hardware/`](hardware/): the schematic, parts list and known issues for the PCB
* `index.html`, `sw.js`, `CNAME`: the web console, kept at the root because GitHub Pages serves it from here

To build the firmware you need the ESP32 Arduino core plus the Adafruit TinyUSB and MIDI libraries. Setup, flashing and debug logging are in [`firmware/README.md`](firmware/README.md).

## 📜 License
Licensed under the **Apache License, Version 2.0**.

You may use, modify, and distribute this project provided that attribution to the original repository is maintained in all copies or substantial portions of the software and hardware designs.

Created by [Luke Wakeford](https://github.com/lukewakeford)
