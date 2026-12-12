# The Madge-ician

A 10-channel interface for connecting drum pads to your computer via USB-MIDI. It uses an **ESP32-S3** to handle high-speed analog signals and features a web-based console for real-time tuning.

Inputs 1 and 2 are wired to a single stereo jack for a **Yamaha 3-zone pad** (such as the TP65S): a head piezo plus left and right rim switches. Inputs 3 to 10 are mono piezo pads.

<table>
  <tr>
    <td align="center" width="220"><a href="docs/board-built.jpg"><img src="docs/thumb-board.jpg" alt="The assembled board" width="200" height="200"></a></td>
    <td align="center" width="220"><a href="docs/pcb-render.jpg"><img src="docs/thumb-render.jpg" alt="3D render of the PCB" width="200" height="200"></a></td>
    <td align="center" width="220"><a href="docs/demo-breadboard.mp4"><img src="docs/thumb-breadboard.jpg" alt="Video: breadboard test" width="200" height="200"></a></td>
    <td align="center" width="220"><a href="docs/demo-pcb-test.mp4"><img src="docs/thumb-pcbtest.jpg" alt="Video: first PCB test" width="200" height="200"></a></td>
  </tr>
  <tr>
    <td align="center" width="220">Assembled board</td>
    <td align="center" width="220">PCB render</td>
    <td align="center" width="220"><a href="docs/demo-breadboard.mp4">Breadboard test</a></td>
    <td align="center" width="220"><a href="docs/demo-pcb-test.mp4">PCB test</a></td>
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

### 1. Connect it
1. Plug the pads into the screw terminals. Each terminal serves two inputs and is labelled in order along the board edge, for example `1`, `GND`, `2`. The middle position is the shared ground.
2. For a piezo pad, wire the signal to the input and the other wire to `GND`.
3. For a **Yamaha 3-zone pad** (such as the TP65S), use a stereo (TRS) cable on terminal 1: the tip is input 1 (head) and the ring is input 2 (rim switches). Inputs 3 to 10 are for mono pads.
4. Plug the ESP32-S3 into your computer with USB-C. It shows up as a standard USB-MIDI device called **Madge-ician**, so it needs no driver on macOS, Windows or Linux. The LED glows in the idle colour and flashes when a pad is hit.

### 2. Turn on your inputs
Only inputs 1 and 2 are on from the factory. To use the others:
1. Open the [web console](https://madge.lukewakeford.co.uk/) in Chrome, Edge or Brave and allow MIDI access when asked.
2. Pick the input with the number row and switch **Enabled** on.
3. Hit the pad. The MIDI monitor in the middle shows each note and its velocity. If it triggers too easily or not at all, change the **Threshold** for that input.
4. Click **Save Settings** (top right) to store everything on the board. Unsaved changes are lost at power off.

### 3. Play sounds
The board sends ordinary MIDI notes, so any drum sampler or DAW can use it. With a sound-board app such as Sitala:
1. Open Sitala, or any instrument in your DAW, and choose the **Madge-ician** as its MIDI input.
2. Make sure its MIDI channel matches the board (channel 1 unless you changed it in the console).
3. Hit a pad. If the wrong sound plays, change the note for that input in the console to the note your sampler's pad listens for, or use the sampler's MIDI learn.

### About the MIDI messages
* **Note On and Note Off:** every hit sends one Note On, and a Note Off follows 50 ms later. Drum sounds are one-shots, so the length doesn't matter.
* **Velocity:** how hard you hit, from 1 to 127, taken from the highest reading during the scan window.
* **Channel:** 1 by default, set with **MIDI Channel** in the global settings.
* **Default notes:** the factory notes are not the General MIDI drum map (which starts at note 35 and puts the kick on 36). They are a C major scale going up from middle C, so any melodic instrument plays something sensible while testing: 60 (C4), 62 (D4), 64 (E4), 65 (F4), 67 (G4), 69 (A4), 71 (B4), 72 (C5), 74 (D5), 76 (E5) for inputs 1 to 10. The right rim switch on the 3-zone pad is 63 (D#4). **Reset All Inputs to Factory Defaults** in the console puts all of this back, along with the thresholds.
* **Remapping for drums:** if your sampler uses the General MIDI layout, set the notes to match it, for example 36 for a kick, 38 for a snare and 42 for a closed hi-hat.

## 🥁 How the Trigger Engine Works
1. **High-Speed Sampling:** The ESP32-S3 continuously samples the analog inputs.
2. **Threshold:** When a piezo voltage exceeds the `Threshold`, a scan window opens. Right after a hit the threshold is raised in proportion to how hard it was and decays back, which rejects after-ring without needing a huge static threshold.
3. **Peak Detection:** For the length of the `Scan Time` the highest reading is kept, and that peak sets the velocity. Peaks are measured in raw 12-bit ADC counts (0-4095).
4. **Re-trigger Masking:** After a hit the input is muted for the `Mask Time` and re-arms once the signal has settled below the threshold. This ignores the physical vibration of the pad.
5. **Note-Off:** Notes are released automatically 50 ms after the Note On.

### The 3-zone pad (inputs 1 + 2)
* **Head:** Input 1 is read as a normal piezo and sets the velocity of every hit.
* **Rim switches:** Input 2 is the ring of the stereo jack. It is read as a DC level with an internal pull-up: open at rest, about 0.5 kΩ to ground when the left side is squeezed, about 10 kΩ when the right side is.
* **Notes:** A head hit plays input 1's note. If a rim switch is closed during the hit it plays that switch's note instead: input 2's note for the left, and the separate right switch note for the right.
* **Needs a stereo (TRS) cable.** A mono cable leaves the rim switches disconnected.

## 🎛 Web Console Configuration
Instead of hardcoding settings, you can tune the hardware in real-time via the web.

* **URL:** [madge.lukewakeford.co.uk](https://madge.lukewakeford.co.uk/)
* **Live Sync:** The console pulls current settings from the ESP32-S3 via SysEx on connection.
* **Layout:** Pick an input with the number row, then edit it in the left panel. The MIDI monitor is in the middle and global settings (idle glow, MIDI channel, factory reset) are on the right.
* **Persistent Storage:** Changes apply live. Use **Save Settings** (top right) to write them to the ESP32's non-volatile storage (NVS) so they persist after power cycles.
* **Demo Mode:** Explore the interface without a board connected.
* **Works offline:** After the first visit the console is cached by a service worker (`sw.js`), so it opens with no internet connection. It checks for a newer version in the background each time, and you get the update the next time you open it.
* **Note:** Requires a Chromium-based browser (Chrome, Edge, Brave) for WebMIDI support.

## 🛠 Hardware & PCB
The hardware is designed for the voltage spikes generated by piezo-electric sensors.

* **MCU:** ESP32-S3 (chosen for native USB-MIDI support).
* **Inputs:** 10 screw terminal inputs for secure wiring. Input *n* is on GPIO *n*.
* **Protection:** The PCB includes clamping diodes to the supply rails and 1 kΩ series resistors to protect the ESP32 inputs from piezo voltage spikes.
* **Pulldowns:** Each input has a 1 MΩ resistor to ground (R11-R20 in the schematic). That is fine for a piezo with a built-in shunt (the Yamaha head piezo has about 150 kΩ), but a line with nothing driving it, such as the ring of the stereo jack, picks up mains hum through 1 MΩ. The firmware's internal pull-up on input 2 makes that irrelevant for the rim switches. A second 1 MΩ is soldered across ring and sleeve on the stereo jack of this build from early testing; it isn't needed.

## 📁 Repository Layout
* [`firmware/`](firmware/): the ESP32-S3 sketch, build and flash instructions, and the SysEx protocol
* [`hardware/`](hardware/): the schematic, parts list and known issues for the PCB
* `index.html`, `sw.js`, `CNAME`: the web console, kept at the root because GitHub Pages serves it from here

To build the firmware you need the ESP32 Arduino core plus the Adafruit TinyUSB and MIDI libraries. Setup, flashing and debug logging are in [`firmware/README.md`](firmware/README.md).

## 📜 License
Licensed under the **Apache License, Version 2.0**.

You may use, modify, and distribute this project provided that attribution to the original repository is maintained in all copies or substantial portions of the software and hardware designs.

Created by [Luke Wakeford](https://github.com/lukewakeford)
