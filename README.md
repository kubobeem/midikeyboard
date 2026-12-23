# midikeyboard

A dirt-cheap optical USB-MIDI keyboard, built around a **¥310 (~US$2) uiaoduino** board and whatever parts were lying around.

> **Status: work in progress.** The USB / MIDI / GPIO path is proven on real hardware and a single optical key passed its bench test, but the full 13-key build is not finished yet. Details below — no vaporware claims.

日本語版は [README.ja.md](README.ja.md) にあります。

## What it is

- **13 keys, 1 octave**, optical (reflective photo-sensor) key sensing — no mechanical key switches
- All keys can sound at once (full polyphony over the matrix scan)
- Fixed velocity (127), octave shift ±3, MIDI channel 1
- MIDI-IN lights the on-board LED
- USB-MIDI device, no drivers, no extra interface box

The whole point is cost: the controller board is a uiaoduino Pro Micro (CH32V003F4, RISC-V) that costs about ¥310, and the rest is photo-sensors, resistors and tact switches.

## Hardware

| Part | Qty | Notes |
| --- | ---: | --- |
| uiaoduino Pro Micro (CH32V003F4) | 1 | ~¥310 / ~US$2. The brain. |
| LBR-123F reflective photo-sensor | 13 | One per key. (One was burned during bring-up; 11 spares remain.) |
| 220 Ω resistor | 13 | LED current limit, final build (1 kΩ ×2 in parallel works as a substitute) |
| 1 kΩ resistor | a few | Bench current limiting / transistor base |
| NPN transistor (2SC1815 / S8050) | 4 | Row drivers for the final build — not yet in hand |
| Tact switch | 2 | Octave up / down |
| Breadboard, jumper wires, alligator clips | — | Current prototyping setup |

### How the keys work

Each key is an LBR-123F reflective photo-sensor. Pressing a key moves a reflector to about 3 mm from the sensor; the phototransistor side pulls a column GPIO low. Sensors are scanned as a 4×4 matrix (4 rows × 4 columns, 13 keys + octave buttons), one row lit at a time, ~1 ms per full scan with 2-sample debounce.

Pin assignment (measured and confirmed on hardware) is documented in [`wiring.md`](wiring.md). Watch out: pin "11" is SWIO (debug) — never touch it.

## Firmware

Built on [rv003usb](rv003usb/) (software USB for CH32V003) with the ch32fun framework.

- `rv003usb/testing/demo_midi_13key/` — the production firmware (3,320 bytes, build + flash-verify passed). Matrix scan, velocity 0x7F, channel 1. **Not yet verified on a full 13-key assembly.**
- `rv003usb/testing/_sb5/` — diagnostic firmware currently flashed on the board. It polls 11 pins with internal pull-ups and reports each pin's state as MIDI notes, which is how the bench tests are observed.
- `flash_verify.ps1` — flashing + readback verification (Windows / PowerShell). Success means `VERIFY OK` in the log.
- `midiin_test.exe` / `midiin_test.cs` — WinMM MIDI capture tool used for observation (argument = seconds).

### Build

```powershell
$env:PATH="$env:LOCALAPPDATA\xpack-riscv-none-elf-gcc\14.2.0-3\bin;C:\msys64\usr\bin;$env:PATH"
cd rv003usb\testing\demo_midi_13key
make PREFIX=riscv-none-elf build
```

### Flash

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash_verify.ps1 `
  -Bin .\rv003usb\testing\_sb5\demo_midi_13key.bin -WaitSec 900
```

Hold the PD7 button while plugging in USB to enter the bootloader, release after ~3 s, and let the script write and verify. Run only one copy of the script at a time. After flashing, replug without the button to start the app.

## USB compatibility

The CH32V003 has no USB hardware, so USB is done in software: [rv003usb](rv003usb/) bit-bangs a low-speed USB connection and the board enumerates as a standard USB-MIDI class device. No drivers and no extra interface box — the host's built-in USB-MIDI support is all it needs.

- **Windows: proven.** USB enumeration, MIDI in/out and the GPIO readout path are all verified on real hardware (observation via WinMM, `midiin_test.exe`).
- **macOS: not yet checked.** It's on the roadmap; until then, treat it as unverified.
- **Known quirk — enumeration can get stuck.** Occasionally the device fails to enumerate and lingers in a bad state (the capture tool then sees `midiIn devices = 0`). Fix: replug **without** holding the button, or plug straight into a different USB port. Host apps grab the device that exists at launch, so after replugging, restart the app.
- **Bootloader vs. normal use.** Holding the PD7 button while plugging in enters bootloader mode (for flashing, see above). For normal use, just plug in without the button.

## Current status

Done and proven on hardware:

- [x] USB enumeration and USB-MIDI in/out
- [x] GPIO readout path end to end (diagnostic firmware → MIDI capture)
- [x] Single photo-sensor bench test passed (paper touching = ON, removed = OFF) — 2026-10-26
- [x] Production firmware builds and flash-verifies

In progress / blocked:

- [ ] Re-pass the single-key bench test with sensor #2 (the first sensor was burned by a wiring accident; the second one's phototransistor-side connection is still unresolved)
- [ ] Detection at the real 3 mm key travel (may need more LED current)
- [ ] Full 13-key soldered build (transistors, resistors and a soldering iron still to get)
- [ ] Key levers and light baffles between keys (to stop neighbouring keys false-triggering)
- [ ] Verify production firmware risks on hardware: PC7 column, PD7 row drive, PA1/PA2 rows

## Roadmap

1. Single key on the breadboard, passing again
2. 2–4 keys sharing columns on the breadboard
3. Soldered 13-key build with NPN row drivers
4. Key levers + baffles, enclosure
5. Maybe: pseudo-velocity, macOS check

## Repository guide

| File | What |
| --- | --- |
| [`HANDOFF.md`](HANDOFF.md) | Project entry point: status, safety rules, pin map, traps (Japanese) |
| [`wiring.md`](wiring.md) | Final wiring, pin assignment, assembly steps |
| [`knowhow.md`](knowhow.md) | Reusable notes: build / flash / observe / contact tricks |
| [`now2.md`](now2.md) | Current state and history (from 2026-10-25) |
| [`now.md`](now.md) | Earlier measured logs (until 2026-10-24) |
| `rv003usb/` | USB stack + firmware (production and diagnostic) |
| `_archive/` | Old diagnostic scripts and disassembly dumps. You don't need these. |
