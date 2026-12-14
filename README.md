# nfc-reader

Build the `esp32c3` firmware with `pio run -e esp32c3`. The reader uses native USB at 115200 baud. The PN532 uses GPIO0 SDA and GPIO1 SCL at 100 kHz and address `0x24`. The OLED uses GPIO5 SDA and GPIO6 SCL.

For the battery-powered ESP32-C3 SuperMini, build `pio run -e esp32c3_supermini`. Wire PN532 SDA to GPIO4 and SCL to GPIO3. The profile uses BLE and the same native USB service console, with no OLED. A fresh SuperMini starts in Type A mode for NTAG215 stickers and restores a valid saved mode on later boots.

Send one command per line in the serial terminal.

- `mode typea` scans Type A tags, including NTAG215. This is the initial mode on all profiles.
- `mode jewel` scans Jewel/Topaz tags for the existing Android workflow.
- `mode mixed` checks Type A first, then Jewel if the Type A scan finds no tag.
- `mode` or `status` shows the current mode, debug setting and reader state.
- `debug` or `diagnose` enables diagnostics. `debug off` turns them off.

The scan mode survives a power cycle. Diagnostics start off at every boot. Open the USB port before tapping a tag to receive live `TAG` and `REMOVED` frames. See the [reader specification](specification/reader.md).
