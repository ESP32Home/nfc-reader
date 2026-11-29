# NFC reader firmware specification

## C3 phone USB profile

**Delivery state** Implemented in `esp32c3_phone`. Physical USB capture of `REMOVED` and Android integration are pending.

The profile uses the C3 native USB CDC port at 115200 baud and the shared 100 kHz PN532 bus on GPIO0 SDA and GPIO1 SCL. It scans Jewel/Topaz back-to-back with a 250 ms removal debounce.

Each event uses one ASCII frame with single spaces and one trailing LF byte (`0A`). The UID is eight uppercase hexadecimal digits encoding all four bytes in read order, including leading zeros.

| Event | Example for UID bytes `00 12 AB CD` | Bytes including LF |
| --- | --- | --- |
| Arrival | `@MANTA/1 TAG 0012ABCD\n` | 22 |
| Confirmed removal | `@MANTA/1 REMOVED 0012ABCD\n` | 26 |

In the examples, `\n` denotes a single LF byte. Reserve the prefix for these frames. Application startup and recovery are silent. The platform can emit boot text.

The first valid UID emits `TAG` and holding it suppresses repeats. A direct swap emits only `TAG` for the new UID. A valid empty scan starts the removal debounce. A later valid empty scan at or after 250 ms emits `REMOVED` once for the last UID and rearms that UID. A valid tag read or transport failure clears pending removal. Both events are sent only at their transition, when CDC reports ready and can accept the full frame. Polling and OLED updates continue with the port closed. There is no application backlog, replay or handshake.

`REMOVED` extends MANTA/1 without changing `TAG`. A consumer can clear its displayed tag when the removed UID matches. This also handles a removal received after opening the port while a tag was already present.

The 72 × 40 OLED draws a static smiling manta across the idle screen at startup and after confirmed removal. The idle screen contains no text. A detected UID appears immediately as two centered rows of four uppercase hex digits.

## Shared I²C bench diagnostic

The ESP32-C3 uses the OLED’s native 72×40 layout. At startup it shows two large centered rows, `SCAN` above `TAG`. Each new four-byte UID appears as two centered rows of four uppercase hex digits, preserving byte order and leading zeros. All digits must fit within the visible panel. Longer Type A UIDs use a smaller font. After confirmed removal of the last tag, the prompt returns. The OLED uses software I²C on GPIO5 SDA and GPIO6 SCL. The ESP32-S2 uses the serial event output alone.

The active firmware polls the PN532 continuously from the same sketch on both boards. Both targets use address `0x24` at 100 kHz. For the separate-reader bench wiring, `esp32c3` uses GPIO0 SDA and GPIO1 SCL with native USB serial. The onboard OLED is wired to GPIO5 and GPIO6. The PN532 lines require their own 3.3 V pull-ups. `cucumber_s2_i2c` uses GPIO16 SDA and GPIO17 SCL with DEBUG UART0. Both consoles use 115200 baud.

Startup checks the address, firmware version and normal-mode configuration, then logs the active scan mode, interval and removal debounce. Both targets use `kDefaultScanConfig` in `src/main.cpp`. The current bench defaults are Jewel/Topaz only, back-to-back scans and a 250 ms removal debounce. A zero interval starts the next scan as soon as the current cycle finishes. A positive interval sets the minimum time between cycle starts. An I²C error can extend the cycle while the reader recovers.

Type A only runs one ISO/IEC 14443A scan per cycle. Jewel only runs one Jewel scan per cycle. Mixed mode scans Type A first and scans Jewel in the same cycle after a valid empty Type A reply.

The built-in settings will serve as fallback defaults when persistent configuration is introduced. Serial is used for traces. Wi-Fi on both targets and Bluetooth LE on the ESP32-C3 are deferred.

The sketch validates each frame and checksum and prints a newly detected UID on the first successful read. Type A tags expose 4-, 7- or 10-byte UIDs. Jewel returns a four-byte ID through its separate poll mode. The console prints `Tag UID:` for Type A and `Jewel tag UID:` for Jewel. For a reported tag, the first valid empty scan starts the removal debounce. The first valid empty scan at or after the debounce expires marks removal and rearms the UID report. A valid tag read of the corresponding technology or a transport failure clears the pending removal. After startup, serial output is limited to tag events. Verify the reader supply and 3.3 V-compatible SDA/SCL pull-ups per the [Electro bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#i²c-comparison-on-the-cucumber).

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

**Delivery state** The shared one-shot diagnostic above supersedes this earlier continuous-poll implementation.

The `cucumber_s2_i2c` target uses GPIO16 for SDA and GPIO17 for SCL at 100 kHz. The PN532 responds at 7-bit address `0x24` with switch 1 ON and switch 2 OFF after a reader power cycle. The four-wire harness uses ready-status polling. Verify the reader supply and 3.3 V-compatible pull-ups on the Cucumber side before joining the bus. See the [Electro I²C bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#i²c-comparison-on-the-cucumber).

The DEBUG UART0 console uses 115200 baud, 8N1 and no flow control. Startup reports the bus settings, address probe, command ACK and firmware response separately. Failed startup or runtime exchanges return to the address probe after a two-second delay. A successful version query enables the same ISO/IEC 14443A UID and removal reporting as the HSU diagnostic.
