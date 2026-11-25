# NFC reader firmware specification

**Delivery state** The HSU communications diagnostic is implemented. Bench verification and the card UID milestone are pending.

The first milestone reads the supplied card with the PN532 and shows its complete UID on the ESP32-C3 board's 0.42-inch OLED. Audio playback is outside this milestone.

| Interface | Firmware contract |
| --- | --- |
| OLED I²C | Initialize SDA on GPIO5 and SCL on GPIO6 at 100 kHz. Report whether the OLED acknowledges 7-bit address `0x3C`. |
| Reader transport | Use PN532 HSU at 115200 baud, 8N1, with switches set to 0/0. ESP32 GPIO21 (TX) goes to PN532 RXD, and ESP32 GPIO20 (RX) goes to PN532 TXD. The devices share ground. |
| Reader health | Query the PN532 firmware version at startup and every ten seconds during bring-up. Report the result on native USB serial and distinguish a missing or invalid command ACK from a missing or invalid version frame. |
| Tag presentation | Show all returned UID bytes in read order, preserving leading zeros. After removal and re-presentation, acquire and display the UID again without rebooting. |

Before powered UART testing, verify harness continuity, PN532 supply suitability, common ground and ESP32-compatible UART levels. The [Electro device README](../../../VectorMind/electro-context/projects/nfc-reader/README.md#bench-checks) documents the earlier I²C wiring. Verify the OLED image and the PN532 version response on the rewired hardware.

## Cucumber v1.1 HSU bench diagnostic

**Delivery state** Implemented. Hardware validation is pending.

The `cucumber_s2_hsu` target uses the ESP32-S2-WROVER with only the PN532 reader. It logs through DEBUG on hardware UART0 at 115200 baud, 8N1, with no flow control. The startup banner identifies the target and the reader's UART settings. Connect the reader on UART1 with GPIO17 TX to PN532 RXD and GPIO16 RX to PN532 TXD, at 115200 baud, 8N1, without flow control. Both PN532 mode switches are OFF. The [Electro bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#esp32-s2-cucumber-v11-serial-bench-test) defines the wiring, power checks and DEBUG connection.

The diagnostic queries the reader's firmware version at startup and retries after two seconds on failure. It reports command ACK failures separately from version response failures and prints the IC code and firmware version on success. After configuring normal mode and finite activation attempts, it polls ISO/IEC 14443A and prints every UID byte in order as two uppercase hex digits. Two consecutive successful empty polls mark a tag removed and allow the same UID to be logged again. While polling is active, the console reports tag presence every five seconds.

## Cucumber v1.1 I²C bench diagnostic

**Delivery state** Implemented. Hardware validation is pending.

The `cucumber_s2_i2c` target uses GPIO16 for SDA and GPIO17 for SCL at 100 kHz. The PN532 responds at 7-bit address `0x24` with switch 1 ON and switch 2 OFF after a reader power cycle. The four-wire harness uses ready-status polling. Verify the reader supply and 3.3 V-compatible pull-ups on the Cucumber side before joining the bus. See the [Electro I²C bench procedure](../../../VectorMind/electro-context/projects/nfc-reader/README.md#i²c-comparison-on-the-cucumber).

The DEBUG UART0 console uses 115200 baud, 8N1 and no flow control. Startup reports the bus settings, address probe, command ACK and firmware response separately. Failed startup or runtime exchanges return to the address probe after a two-second delay. A successful version query enables the same ISO/IEC 14443A UID and removal reporting as the HSU diagnostic.
