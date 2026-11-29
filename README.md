# nfc-reader

PN532 firmware for Jewel/Topaz tags. Use `esp32c3_phone` for the Android USB integration or `esp32c3` for the C3 bench console.

| Target | SDA | SCL | Console at 115200 baud |
| --- | --- | --- | --- |
| `esp32c3_phone` | GPIO0 | GPIO1 | Native USB, MANTA/1 arrival and removal frames |
| `esp32c3` | GPIO0 | GPIO1 | Native USB, diagnostics |
| `cucumber_s2_i2c` | GPIO16 | GPIO17 | DEBUG UART0 |

All targets use 100 kHz and PN532 address `0x24`. The C3 OLED uses GPIO5 for SDA and GPIO6 for SCL. Build all profiles with `pio run -e esp32c3_phone -e esp32c3 -e cucumber_s2_i2c`.

Open the USB port before tapping a tag to receive live `TAG` and `REMOVED` frames. See the [phone serial contract](specification/reader.md#c3-phone-usb-profile) and the [bench handoff](.plans/2026/11/22/reader-bringup/handoff-back.md).
