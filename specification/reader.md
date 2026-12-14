# NFC reader firmware specification

## C3 phone USB profile

The unified `esp32c3` firmware uses native USB CDC at 115200 baud. The PN532 uses hardware I²C on GPIO0 SDA and GPIO1 SCL at 100 kHz and address `0x24`, with separate 3.3 V pull-ups. The 72 by 40 OLED uses software I²C on GPIO5 SDA and GPIO6 SCL. It shows a smiling manta when idle and renders the full UID in two rows on detection.

Each event uses one ASCII frame with single spaces and a trailing LF (`0A`). The UID is uppercase hexadecimal in read order, including leading zeros. Jewel IDs use eight digits. Type A UIDs use eight, fourteen or twenty digits.

| Event | Example for UID bytes `00 12 AB CD` | Bytes including LF |
| --- | --- | --- |
| Arrival | `@MANTA/1 TAG 0012ABCD\n` | 22 |
| Confirmed removal | `@MANTA/1 REMOVED 0012ABCD\n` | 26 |

In the examples, `\n` denotes a single LF byte. Reserve `@MANTA/1` for tag event frames. The Android parser accepts 8, 14 and 20 hexadecimal digits. Use `mode jewel` for Jewel tags and `mode typea` or `mode mixed` for Type A tags. The USB console and OLED show the full seven-byte NTAG215 UID.

The first valid UID emits `TAG` and holding it suppresses repeats. A direct swap within one technology emits only `TAG` for the new UID. A valid empty scan starts the 250 ms removal debounce. A later valid empty scan at or after 250 ms emits `REMOVED` once and rearms the UID. A valid tag read clears pending removal for that technology. A transport failure clears pending removals and schedules reader recovery. Events are sent at their transition when CDC can accept the full frame. Polling and OLED updates continue with the port closed. There is no application backlog, replay or handshake.

## Bluetooth LE profile

The `esp32c3_ble` environment keeps the USB console and adds the Manta NFC Reader BLE service. USB and BLE share the PN532 polling state and UID widths. BLE discovery advertises the Manta service UUID. Clients subscribe to acknowledged indications and can read the complete current presence at any time.

The [integration plan](../../../VectorMind/electro-context/plans/2026-12/06/nfc-reader-ble/plan.md#ble-contract) specifies the byte layout and bench checks.

## ESP32-C3 SuperMini V2 profile

The `esp32c3_supermini` environment uses the same BLE service and USB CDC console at 115200 baud. It uses hardware I²C on GPIO4 SDA and GPIO3 SCL at 100 kHz and address `0x24`. It performs no display initialization or updates. Type A is the initial mode when there is no valid NVS setting and scans NTAG215 stickers.

## Shared I²C bench diagnostic

Use lowercase commands over the same USB port, terminated by LF, CR or CRLF. Each valid command replies with `OK mode=... debug=... reader=...` and includes the PN532 firmware version when ready. Invalid commands and failed saves reply with `ERR`.

| Command | Behavior |
| --- | --- |
| `mode typea` | Scan ISO/IEC 14443 Type A only. This is the default on all profiles when NVS has no valid saved mode. |
| `mode jewel` | Scan Jewel/Topaz only. |
| `mode mixed` | Scan Type A first and scan Jewel in the same cycle after a valid empty Type A reply. |
| `mode` or `status` | Show the current mode, diagnostics setting and reader state. |
| `debug`, `diagnose` or `debug on` | Enable human-readable PN532 diagnostics and tag logs for this boot. |
| `debug off` | Disable human-readable diagnostics and tag logs. |

The firmware saves the selected mode in ESP32 NVS before applying it between scan cycles. A failed save leaves the current mode active. Sending the already saved mode does not rewrite it or clear presence. On a mode change the reader emits `REMOVED` for tracked UIDs, clears the display and starts polling the selected mode. A reboot restores the saved mode and starts with diagnostics off. PN532 polls are back-to-back. The command console remains available during the two-second recovery wait.

Application startup and recovery are silent with diagnostics off, while tag events and replies to commands remain available. The platform can emit boot text. With diagnostics on, the console logs reader initialization and transport failures and prints human-readable tag arrival and removal information alongside event frames. Follow the [Electro bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#bench-checks) for reader supply and pull-up checks.

## Earlier ESP32-C3 OLED and HSU diagnostic

**Delivery state** Retired from the active build. The OLED UID milestone is pending.

The first milestone reads the supplied card with the PN532 and shows its complete UID on the ESP32-C3 board's 0.42-inch OLED. Audio playback is outside this milestone.

| Interface | Firmware contract |
| --- | --- |
| OLED I²C | Initialize SDA on GPIO5 and SCL on GPIO6 at 100 kHz. Report whether the OLED acknowledges 7-bit address `0x3C`. |
| Reader transport | Use PN532 HSU at 115200 baud, 8N1, with switches set to 0/0. ESP32 GPIO21 (TX) goes to PN532 RXD, and ESP32 GPIO20 (RX) goes to PN532 TXD. The devices share ground. |
| Reader health | Query the PN532 firmware version at startup and every ten seconds during bring-up. Report the result on native USB serial and distinguish a missing or invalid command ACK from a missing or invalid version frame. |
| Tag presentation | Show all returned UID bytes in read order, preserving leading zeros. After removal and re-presentation, acquire and display the UID again without rebooting. |

Before powered UART testing, verify harness continuity, PN532 supply suitability, common ground and ESP32-compatible UART levels. The [Electro device README](../../../VectorMind/electro-context/projects/nfc-reader/README.md#bench-checks) documents the earlier I²C wiring. Verify the OLED image and the PN532 version response on the rewired hardware.

## Cucumber v1.1 HSU bench diagnostic

**Delivery state** Retired from the active build.

The `cucumber_s2_hsu` target uses the ESP32-S2-WROVER with only the PN532 reader. It logs through DEBUG on hardware UART0 at 115200 baud, 8N1, with no flow control. The startup banner identifies the target and the reader's UART settings. Connect the reader on UART1 with GPIO17 TX to PN532 RXD and GPIO16 RX to PN532 TXD, at 115200 baud, 8N1, without flow control. Both PN532 mode switches are OFF. The [Electro bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#esp32-s2-cucumber-v11-serial-bench-test) defines the wiring, power checks and DEBUG connection.

The diagnostic queries the reader's firmware version at startup and retries after two seconds on failure. It reports command ACK failures separately from version response failures and prints the IC code and firmware version on success. After configuring normal mode and finite activation attempts, it polls ISO/IEC 14443A and prints every UID byte in order as two uppercase hex digits. Two consecutive successful empty polls mark a tag removed and allow the same UID to be logged again. While polling is active, the console reports tag presence every five seconds.

## Cucumber v1.1 I²C bench diagnostic

**Delivery state** Retired from the active build.

The `cucumber_s2_i2c` target uses GPIO16 for SDA and GPIO17 for SCL at 100 kHz. The PN532 responds at 7-bit address `0x24` with switch 1 ON and switch 2 OFF after a reader power cycle. The four-wire harness uses ready-status polling. Verify the reader supply and 3.3 V-compatible pull-ups on the Cucumber side before joining the bus. See the [Electro I²C bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#i²c-comparison-on-the-cucumber).

The DEBUG UART0 console uses 115200 baud, 8N1 and no flow control. Startup reports the bus settings, address probe, command ACK and firmware response separately. Failed startup or runtime exchanges return to the address probe after a two-second delay. A successful version query enables the same ISO/IEC 14443A UID and removal reporting as the HSU diagnostic.
