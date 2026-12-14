# Firmware

Arduino sketch for the ESP32-S3. The sketch lives in `madge-ician/`.

| File | What it does |
|---|---|
| `madge-ician.ino` | Trigger engine: sampling, scan/mask state machine, velocity, rim-switch zones, USB-MIDI output |
| `config.h` | Pin and tuning constants, the settings structs, `DEBUG_LOG` |
| `storage.cpp` | Default settings, saving to NVS, and the SysEx protocol used by the web console |

## Build setup
* **Board:** ESP32-S3 Dev Module
* **USB Mode:** USB-OTG (TinyUSB), with `USB CDC On Boot: Enabled`
* **Libraries:**
  * [Adafruit TinyUSB](https://github.com/adafruit/Adafruit_TinyUSB_Arduino)
  * [Arduino MIDI Library](https://github.com/FortySevenEffects/arduino_midi_library)

With `arduino-cli`, from the repository root:
```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc firmware/madge-ician
arduino-cli upload -p <port> --fqbn esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc firmware/madge-ician
```

## Flashing
The release build exposes only MIDI over USB, so the board can't reset itself into the bootloader. Hold **BOOT**, tap **RESET**, release **BOOT**, upload, then tap **RESET** again. The board may appear on a different port after a reset, so check with `arduino-cli board list`.

## Debug logging
Set `DEBUG_LOG` to `1` in `config.h` for a serial console at 115200 baud. It prints:
* a per-second summary of every input (enabled, note, threshold, highest reading) and the rim-switch level
* a line for each note fired, with the zone, velocity and peak
* the settings messages received from the console
* a raw waveform capture for the input set by `DEBUG_PAD`

Leave it at `0` for release builds. The waveform dump pauses sampling while it prints.

## Trigger tuning
Constants in `config.h`:
* `VEL_CEILING`: raw ADC peak that maps to velocity 127
* `NOTE_GATE_MS`: how long after a Note On the Note Off is sent
* `RIM_LEFT_MAX`, `RIM_RIGHT_MAX`: raw ADC levels below which the ring reads as the left or right rim switch (open reads about 4095)
* `RIM_LOOKBACK_US`: how recent a switch closure must be to count for a head hit

## SysEx protocol
All messages are `F0 7D <type> ... F7`. Values over 127 are sent as two 7-bit bytes, high first.

| Type | Direction | Contents |
|---|---|---|
| `01` | console to board | Pad update: input index, enabled, note, threshold, mask, scan time, RGB |
| `02` | console to board | Global update: MIDI channel, idle RGB, crosstalk, pair mask, rim switch flag, right rim note, optional right rim RGB |
| `03` | console to board | Save all settings to flash |
| `04` | board to console | Full state dump, with right rim RGB appended after the right rim note |
| `05` | console to board | Meter subscription: `01` enables/refreshes it; `00` disables it |
| `06` | board to console | Meter report: ten 12-bit peak ADC readings (two 7-bit bytes each), a 10-bit triggered-input mask (two bytes), then rim switch class (`0` open, `1` left, `2` right) |

Sending Note On 127 asks the board for a state dump. Settings are stored in NVS under the namespace `magician-v2`.
When subscribed, reports contain peaks accumulated over 50 ms, including below-threshold readings from enabled inputs. The rim-switch input has no piezo reading. The trigger mask identifies notes actually fired, independently of MIDI note assignments. The subscription expires after five seconds without a heartbeat so telemetry stops when the console closes.
Right rim RGB is stored separately from the original settings. On upgrade, if no separate color is saved, it starts with the saved left rim color. Older global updates leave the separate right color unchanged.
