# C3 USB tag events implementation — done

Progress: [####################] 100%

**Validation** `partial`. All three firmware builds passed. The host fixture passed the exact-byte and application state checks. Physical USB and OLED checks are pending.

**Deployment** Built locally. Flashing and publication are pending.

## Changes

- Added `esp32c3_phone`, derived from `esp32c3`, with Jewel polling, native CDC and a single buffered write per arrival or confirmed removal.
- Suppressed application diagnostics in the phone build and reused the shared presence transition, debounce and recovery logic.
- Added a static, text-free smiling manta on the phone idle screen. The revised artwork spans 66 × 32 pixels on the 72 × 40 display. Existing UID rendering runs on each changed UID.
- Updated the [reader contract](../../../../../specification/reader.md#c3-phone-usb-profile) and corrected the C3 PN532 pins in the [README](../../../../../README.md).

## Build

Source revision is local working-tree changes on `082dee1a0ed01b39af34b12a35bfa640cc5cca24`. PlatformIO Core 6.2.0 ran `pio run -e esp32c3_phone -e esp32c3 -e cucumber_s2_i2c` and returned exit code 0. The build used a workspace-local PlatformIO state directory and the existing installed packages and cached libraries.

| Environment | Board | Libraries | Image size |
| --- | --- | --- | --- |
| `esp32c3_phone` | `esp32-c3-devkitm-1` | PN532-Arduino, NDEF, U8g2 | 282,416 bytes |
| `esp32c3` | `esp32-c3-devkitm-1` | PN532-Arduino, NDEF, U8g2 | 283,472 bytes |
| `cucumber_s2_i2c` | `esp32-s2-saola-1` | PN532-Arduino, NDEF | 251,440 bytes |

All builds used Espressif32 6.12.0, Arduino `3.20017.241212+sha.dcc1105b`, PN532-Arduino `1.1.0+sha.e44820e` and its NDEF dependency `1.1.0+sha.838d3b6`. Both C3 builds used U8g2 2.36.15. The C3 RISC-V and S2 Xtensa toolchains are `8.4.0+2021r2-patch5`.

## Local verification

The MSVC host fixture compiled the production `src/main.cpp` with simulated PN532, clock, serial and OLED interfaces. It checked silent startup and retry, A held, a 249 ms gap, direct swap to B, removal at 250 ms, continued empty scans and B re-tap. The resulting writes were `TAG A`, `TAG B`, `REMOVED B`, `TAG B`. An I²C error during pending removal cleared the timer without emitting removal or rearming B. Simulated closed-port and insufficient-buffer events still updated the OLED. A removal dropped under those conditions was not replayed and still rearmed the next tap.

For UID `00 12 AB CD`, the fixture verified one 22-byte write on arrival and one 26-byte write on removal. Each row ends in a single LF.

```text
40 4D 41 4E 54 41 2F 31 20 54 41 47 20 30 30 31 32 41 42 43 44 0A
40 4D 41 4E 54 41 2F 31 20 52 45 4D 4F 56 45 44 20 30 30 31 32 41 42 43 44 0A
```

Image inspection found both MANTA event prefixes only in the phone binary. The two diagnostic binaries retained their UID and removal text. A raster preview of the revised idle drawing confirmed its bounds at x = 3–68 and y = 4–35.

## Bench validation

- Pending physical capture on the revised image covers cold boot, A held, a brief gap, direct A-to-B swap, `REMOVED B` and B re-tap. Check transport recovery in a separate run. Android parsing and UI verification are pending in the consumer workspace.
- Pending OLED observation covers idle → UID → idle, artwork at actual size and agreement with the USB bytes.
- Pending desktop and Android port-close checks cover polling and display updates while closed, followed by a reopen while a tag is held. The pinned C3 hardware CDC API reports USB transport readiness and exposes no host port-open signal. Host or driver buffering can affect when bytes reach an application.
