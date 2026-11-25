# nfc-reader

Shared PN532 I²C bench firmware for two PlatformIO targets.

| Target | SDA | SCL | Console at 115200 baud |
| --- | --- | --- | --- |
| `esp32c3` | GPIO5 | GPIO6 | Native USB |
| `cucumber_s2_i2c` | GPIO16 | GPIO17 | DEBUG UART0 |

Both targets use 100 kHz and address `0x24`. Build both with `pio run -e esp32c3 -e cucumber_s2_i2c`. Open the console and present a tag. The sketch prints its UID once, then reports removal and prints the UID again when the tag returns. See the [bench handoff](.plans/2026/11/22/reader-bringup/handoff-back.md).
