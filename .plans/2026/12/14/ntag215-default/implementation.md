# NTAG215 default implementation — done

Progress: [####################] 100%

Validation passed for compilation of `esp32c3_supermini`, `esp32c3`, and `esp32c3_ble` with `pio run -e esp32c3_supermini -e esp32c3 -e esp32c3_ble`. Flashing and hardware checks are pending. On a SuperMini with no saved scan mode, check that `status` reports `mode=typea` and that an NTAG215 sticker produces a tag event with a 14-digit UID.

The SuperMini now uses the shared Type A default described in the [reader specification](../../../../../specification/reader.md). A valid saved mode still takes precedence, and `mode jewel` selects Topaz scanning.

The build used `esp32-c3-devkitm-1`, `espressif32@6.12.0`, Arduino ESP32 2.0.17, and PN532-Arduino 1.1.0. The OLED environments also used U8g2 2.36.15.
