# PN532 reader diagnostics implementation — done

Progress: [####################] 100%

## C3 UID display

The C3 uses U8g2 2.36.15 on a separate software I²C bus for the OLED. Both `esp32c3` and `cucumber_s2_i2c` built successfully. Visual confirmation of digit size and alignment on the panel is pending.

## Back-to-back Topaz polling

The shared defaults now select Jewel only, zero scheduled delay and 250 ms of removal debounce. A first successful UID reports immediately. An empty scan starts the removal timer and a later valid empty scan confirms removal once the timer expires. A valid tag read or an exchange failure clears the pending timer.

Both targets passed `pio run -e esp32c3 -e cucumber_s2_i2c` using Espressif32 6.12.0 and Seeed PN532-Arduino 1.1.0. Bench timing and removal behavior await the owner's upload.

## Topaz-only bench build

Both targets built with Jewel only and a 500 ms interval in `kDefaultScanConfig`. Startup prints the active mode and interval. `pio run -e esp32c3 -e cucumber_s2_i2c` passed with the pinned Arduino ESP32 and Seeed PN532 dependencies. The owner confirmed that Topaz detection worked.

## Jewel tag polling

The owner identified the working tag as ISO/IEC 14443A and the unread WhizTags tag as Topaz 512 using NXP TagInfo. Both ESP32 targets now use the same primary Type A scan and run `InListPassiveTarget` with mode `0x04` after a valid empty Type A response. Jewel response IDs come from the four bytes following the target number and SENS_RES. UID and removal tracking are independent, and the Type A console event text is preserved. The polling cycle targets 500 ms start-to-start. [PN532 user manual, Jewel polling](https://www.nxp.com/docs/en/user-guide/141520.pdf#page=120)

**Validation** `partial`. `pio run -e esp32c3 -e cucumber_s2_i2c` passed for both targets. No hardware was flashed for this change. Topaz identification and Type A regression testing await the next bench run.

## Console output after startup

The shared sketch keeps its startup diagnostics through the first successful reader initialization. After that, the serial console prints only `Tag UID:` and `Tag removed` events. Polling and recovery retain their existing timings. Both targets built with `pio run -e esp32c3 -e cucumber_s2_i2c`.

The owner confirmed that the bundled white card works. The Electro project describes that card as S50. WhizTags sold both the Type 2 NTAG203 and the legacy Type 1 Topaz 512. The owner's other tags have yet to be identified by chip. [WhizTags seller listing](https://www.ozbargain.com.au/node/167997)

**Validation** `partial`. Both shared continuous-polling targets built. The Cucumber is running the new firmware on COM8. ESP32-C3 hardware validation remains pending.

## Continuous UID polling

Both targets run the same firmware. It polls one ISO/IEC 14443A target with a 500 ms pause, prints a newly detected UID once, and confirms removal after two valid empty polls. Transport errors interrupt the empty-poll sequence. The console reports the current state independently every ten seconds while polling is active.

The 74-byte and 20-byte fixed reads reproduced timeouts while polling repeatedly. The final build uses the configured hardware I²C controller for setup, command writes and command ACKs. It uses open-drain GPIO reads for the poll response so it can choose the read length after seeing the ready bit and frame header. It issues STOP after the complete frame, then restores the hardware controller. Both targets built with `pio run -e esp32c3 -e cucumber_s2_i2c`. The Cucumber upload on COM8 passed image hash verification. [NXP PN532 I²C transfer rules](https://www.nxp.com/docs/en/user-guide/141520.pdf#page=43)

After a full reader power cycle the Cucumber passed the address probe, reported PN532 firmware 1.6, and logged consecutive empty-field status reports without poll errors. The capture contains no UID or removal event from the final build. The first presentation, hold suppression, removal and re-presentation checks remain pending.

## Card-present single-read experiment

The shared sketch reads the complete 20-byte response observed for the card in one I²C transaction. It validates the checksum and prints the four-byte UID. `pio run -e esp32c3 -e cucumber_s2_i2c` passed for both targets.

**Deployment** `pio run -e cucumber_s2_i2c -t upload --upload-port COM8` completed with the image hash verified. Serial capture at 115200 baud showed PN532 firmware 1.6 and `Tag poll PASS: UID 0D 72 08 07, valid checksum (32 ms)`. Three additional resets returned the same UID with valid checksums in 33, 33 and 32 ms. The card stayed in range for this check. Removal and re-presentation without rebooting remain outside this one-shot experiment. The ESP32-C3 build was not uploaded.

## Shared I²C firmware

The two active environments build the same one-shot test in `src/main.cpp` with the same PN532 I²C transport. `esp32c3` selects GPIO5/GPIO6 and native USB. `cucumber_s2_i2c` selects GPIO16/GPIO17 and DEBUG UART0. The former HSU and separate one-shot environments, legacy source and OLED dependency were removed. The [shared firmware specification](../../../../../specification/reader.md#shared-i²c-bench-diagnostic) and [return handoff](handoff-back.md) describe the active test.

`pio run -e esp32c3 -e cucumber_s2_i2c` passed with PlatformIO Core 6.2.0, `espressif32@6.12.0`, Arduino `3.20017.241212+sha.dcc1105b`, and Seeed PN532 `1.1.0+sha.e44820e`. Boards are `esp32-c3-devkitm-1` and `esp32-s2-saola-1`. The images are `.pio/build/esp32c3/firmware.bin` (277,504 bytes) and `.pio/build/cucumber_s2_i2c/firmware.bin` (258,752 bytes).

**Deployment** The owner ran the consolidated image on the Cucumber. The ESP32-C3 bench run is pending.

**Cucumber card-present result** The analyzer captured `01 00 00 FF 0C F4 D5 4B 01 01 00` after `InListPassiveTarget`. The ready flag and `D5 4B 01` show that the PN532 detected one target. The PN532 length byte `0C` indicates a 20-byte I²C read including status and frame overhead. The 11-byte diagnostic read stopped before the UID and checksum, so its invalid-frame result (`-3`, 29 ms) is consistent with the expected-length check. A complete UID and checksum remain pending.

## Empty-field single-read experiment

The owner supplied two logic-analyzer traces in which the PN532 returned an ACK and a ready response prefix `01 00 00 FF 03 FD` for `InListPassiveTarget`. Neither decoded interval shows a full tag response after the resend request and before the next command.

The separate `cucumber_s2_i2c_empty_poll` target attempts reader initialization and one tag poll at boot. The owner confirmed that resetting the Cucumber keeps DEBUG connected, so the earlier 15-second delay was removed. The tag response is acquired with an 11-byte read, covering the status and complete expected zero-target frame. The sketch validates the header, response code, checksum and zero target count, prints one result, and waits for reset. This test expects an empty antenna. Address, version and setup exchanges still use the baseline transport. The I²C clock, timeouts and RF settings match the I²C baseline.

**Validation** `partial`. `pio run -e cucumber_s2_i2c_empty_poll -e cucumber_s2_i2c -e cucumber_s2_hsu -e esp32c3` built all four targets using the recorded Cucumber toolchain and PN532 library versions. Offline image validation passed for `.pio/build/cucumber_s2_i2c_empty_poll/firmware.bin` (258,832 bytes). The DEBUG bridge enumerated as `COM8`. One empty-field bench run passed.

After removing the startup delay, `pio run -e cucumber_s2_i2c_empty_poll` passed and rebuilt the image at the same path. The bench captures below use the earlier image.

**Deployment** The owner ran the one-shot firmware on the Cucumber. The first reported run stopped at an invalid version-command ACK. A subsequent run accepted firmware version 1.6 and logged `Empty-field test PASS: D5 4B 00, valid checksum (26 ms)`. The corresponding I²C trace showed busy status `00` followed by a complete read of `01 00 00 FF 03 FD D5 4B 00 E0 00`. Repeatability, the intermittent startup failure and the card-present response remain open. See the [return handoff](handoff-back.md#empty-field-single-read-experiment).

With the supplied card held over the antenna, the owner captured the same complete zero-target frame and a 21 ms elapsed time on the original image. This verifies that this poll reported zero targets with the card in place. A detected card response has yet to be captured.

## I²C and HSU baseline

**Validation** `partial`. All three firmware targets built and the offline I²C image checksum and validation hash passed. Windows enumerated the DEBUG bridge as `COM8`. The electrical measurements and reader exchanges await bench testing.

**Deployment** The I²C image is available locally. Upload and capture await the explicit flash request.

## ESP32-S2 Cucumber v1.1 I²C diagnostic

The [I²C handoff](handoff-cucumber-i2c.md) and [firmware specification](../../../../../specification/reader.md#cucumber-v11-i²c-bench-diagnostic) define the comparison. The new environment shares the Cucumber DEBUG console, reader configuration and tag handling with HSU.

The pinned stock `PN532_I2C::begin()` calls argument-free `Wire.begin()`. The pinned Arduino core retains an already started bus, but the stock driver narrows negative response-length results to unsigned and can advance after a short read. The new target initializes Wire once with GPIO16, GPIO17 and 100 kHz and explicitly applies a 25 ms transaction timeout. Its local transport preserves signed errors, checks complete ACK and response frames, and uses a 50 ms ready wait for the ACK and a shared 150 ms response wait across the length read and full-frame retransmission. [NXP PN532 User Manual](https://www.nxp.com/docs/en/user-guide/141520.pdf)

| Setting | Value |
| --- | --- |
| PlatformIO Core and platform | `6.2.0`, `espressif32@6.12.0` |
| I²C environment and board | `cucumber_s2_i2c`, `esp32-s2-saola-1`, ESP32-S2 with 4 MB flash |
| Framework and S2 compiler | `framework-arduinoespressif32@3.20017.241212+sha.dcc1105b`, `toolchain-xtensa-esp32s2@8.4.0+2021r2-patch5` |
| Libraries | Wire from the Arduino framework, Seeed Studio `PN532-Arduino@1.1.0+sha.e44820e` for command definitions, and its transitive `NDEF@1.1.0+sha.838d3b6` |
| Build | `pio run -e esp32c3 -e cucumber_s2_hsu -e cucumber_s2_i2c` returned exit code 0 |
| Images | `.pio/build/cucumber_s2_i2c/firmware.bin` (258,912 bytes), `.pio/build/cucumber_s2_hsu/firmware.bin` (240,720 bytes), `.pio/build/esp32c3/firmware.bin` (316,752 bytes) |

### I²C bench validation

The owner reported that the switches are set to I²C. The reader power cycle, supply suitability and 3.3 V SDA/SCL pull-ups remain unverified. Pending serial evidence includes the address ACK, command ACK, valid firmware version and two complete S50 UID reads separated by removal. If a stage fails, record the first error and measured SDA/SCL idle voltages. The [return handoff](handoff-back.md#i²c-comparison) contains the COM8 commands.

## Earlier HSU results

**Validation** `partial`. Both builds passed, and the connected FTDI bridge enumerated as COM8. The S2 startup and PN532 exchanges await bench validation.

**Deployment** The Cucumber firmware is staged for local bench use. Upload and serial capture are pending.

## ESP32-S2 Cucumber v1.1 HSU diagnostic

The [Cucumber handoff](handoff-cucumber-hsu.md) and [firmware contract](../../../../../specification/reader.md#cucumber-v11-hsu-bench-diagnostic) cover startup and polling. The C3 remains the default PlatformIO environment and shares the existing version check with the S2. The S2 runs its own sketch with no OLED dependency.

| Setting | Value |
| --- | --- |
| PlatformIO Core | `6.2.0` |
| Environment | `cucumber_s2_hsu` |
| Platform | `espressif32@6.12.0` |
| Board | `esp32-s2-saola-1`, ESP32-S2 at 240 MHz, 4 MB QSPI flash configured at 80 MHz. The diagnostic uses internal RAM. See the [ESP32-S2-WROVER datasheet](https://documentation.espressif.com/esp32-s2-wrover_esp32-s2-wrover-i_datasheet_en.html). |
| Framework | Arduino, `framework-arduinoespressif32@3.20017.241212+sha.dcc1105b` |
| S2 toolchain | `toolchain-xtensa-esp32s2@8.4.0+2021r2-patch5` |
| PN532 | Seeed Studio `PN532-Arduino@1.1.0+sha.e44820e` with HSU. Its transitive NDEF dependency resolved to `1.1.0+sha.838d3b6`. |
| Build command | `pio run -e cucumber_s2_hsu -e esp32c3` returned exit code 0 with both environments passing. |
| S2 image | `.pio/build/cucumber_s2_hsu/firmware.bin`, 240,656 bytes |
| C3 image | `.pio/build/esp32c3/firmware.bin`, 316,752 bytes |

The first S2 compile surfaced that the pinned core calls UART0 `Serial` when USB CDC is disabled. The sketch now binds to that hardware UART explicitly through a `HardwareSerial` reference. Normal SAM configuration and finite passive activation use the HSU transport directly to accept the documented empty configuration responses and validate the UID response length. [NXP PN532 User Manual](https://www.nxp.com/docs/en/user-guide/141520.pdf)

The offline `esptool` image check confirmed ESP32-S2, 4 MB flash at 80 MHz and the PlatformIO-generated DIO image header. The image checksum and validation hash both passed.

### Bench validation

- `pio device list` reported FTDI USB serial on `COM8` with VID/PID `0403:6015`.
- Pending electrical checks cover continuity, common ground, PN532 supply suitability and 3.3 V-compatible UART levels. Pending serial evidence covers the startup banner, two successful version replies and the same complete S50 UID on two presentations without rebooting. See the [Electro return handoff](handoff-back.md) for the upload and monitor commands.

## ESP32-C3 OLED and HSU diagnostic

**Validation** `partial`. The HSU build passed and reports on COM5. The OLED acknowledges its I²C address. The PN532 timed out waiting for a command ACK at the default HSU rate. Visual OLED confirmation is pending.

**Deployment** A live COM5 capture confirms the HSU revision with the `OK` and NFC status display test is running on the board.

## Scope

This entry covers display and reader communications diagnostics for the [bring-up plan](plan.md). The OLED remains on GPIO5/GPIO6 at 100 kHz and alternates a large `OK` with `NFC-YES` or `NFC-NO` every five seconds. `NFC-YES` requires a valid firmware-version response. The PN532 uses hardware UART1 at 115200 baud, 8N1. ESP32 TX GPIO21 connects to PN532 RXD, and ESP32 RX GPIO20 connects to PN532 TXD, with common ground. Every ten seconds, native USB serial reports the OLED `0x3C` acknowledgement and the PN532 firmware version or the failed stage of the UART exchange. See the [reader contract](../../../../../specification/reader.md).

## Build

| Setting | Value |
| --- | --- |
| PlatformIO Core | 6.2.0 |
| Environment | `esp32c3` |
| Platform | `espressif32@6.12.0` |
| Board | `esp32-c3-devkitm-1` |
| Framework | Arduino, `framework-arduinoespressif32@3.20017.241212+sha.dcc1105b` |
| Display library | `olikraus/U8g2@2.36.15` |
| PN532 library | Seeed Studio PN532-Arduino `1.1.0+sha.e44820e`, HSU transport |
| Build | `pio run -e esp32c3` passed and produced `.pio/build/esp32c3/firmware.bin` |

## Bench validation

- On COM5 at 115200 baud, the ESP32-C3 ROM trace reported `SPI_FAST_FLASH_BOOT`. The initial sketch had no application serial output. An `esptool verify_flash` comparison of the initial Hello World binary against the board's `app0` at `0x10000` and `app1` at `0x150000` returned a digest mismatch for both. The check did not write flash.
- The owner observed an increasing counter on the OLED before the upload. `pio run -e esp32c3 -t upload --upload-port COM5` completed with `[SUCCESS]`. A separate `esptool verify_flash` check at `0x10000` returned `verify OK (digest matched)` for the 278864-byte Hello World image and reset the board.
- After the owner switched between the sketches, a read-back at `0x10000` matched the sibling `oled_042_hello/02_pio_hello_oled` build. That sketch draws `Hello OLED` and updates its count every second. The cause of the reported blank OLED with the earlier Hello World build remains unverified.
- The owner confirmed repeating `Hello World` messages over USB with the USB serial revision and observed bars on the OLED. The next build uses the counter demo's text placement and repeats the display transfer. Pending checks include the reported `0x3C` acknowledgement and readable text on the panel.
- The two-device diagnostic compiled with `pio run -e esp32c3`. The assembled-bus test requires the Electro bench checks for continuity, PN532 supply suitability and 3.3 V-compatible pull-ups. The OLED image and the PN532 firmware-version response are pending.
- The owner's COM5 trace showed four OLED acknowledgements at `0x3C`. The PN532 at `0x24` returned firmware `1.6` and IC code `0x32` once, then failed two address probes with Wire status 2. On a later cycle it acknowledged its address but returned no valid command ACK, and `requestFrom()` logged a timeout (263). Repeatability, the electrical checks and visual OLED confirmation remain pending.
- The alternating OLED test passed `pio run -e esp32c3`. After upload, verify that the centered `Hello` fits, the blank phase clears the whole visible panel, and each phase lasts about five seconds.
- The owner reported rewiring the PN532 to HSU with switches at 0/0. The HSU build passed `pio run -e esp32c3`. Pending checks include UART signal-level compatibility, repeated firmware-version responses on COM5 and both OLED phases. Card reads remain a later milestone.
- A live COM5 capture still showed `PN532 0x24: probe failed`, which identifies the older I²C firmware. The new `OK` and NFC status build passed locally and awaits upload and on-board verification.
- A later COM5 capture showed the `OK` and NFC status build running, with OLED address acknowledgements and repeated `PN532 HSU: no valid command ACK (-2)` after firmware-version queries at 115200 baud, 8N1. The baud rate was kept at the HSU default because the PN532 baud-rate change command requires a working exchange at the current rate.
