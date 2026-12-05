# Serial reader settings implementation — done

Progress: [####################] 100%

**Validation** `partial`. The firmware build and host simulation passed. Physical USB, tag polling and flash retention checks are pending.

**Deployment** Built locally. The board awaits flashing.

The [reader specification](../../../../../specification/reader.md) defines the USB commands, NVS behavior and event format. The single C3 target keeps the manta idle display and emits full UIDs in tag events.

PlatformIO Core 6.2.0 ran `pio run -e esp32c3` successfully for `esp32-c3-devkitm-1` with Espressif32 6.12.0 and Arduino `3.20017.241212+sha.dcc1105b`. The build used PN532-Arduino `1.1.0+sha.e44820e`, U8g2 2.36.15 and the Arduino Preferences and Wire libraries, both 2.0.0. The output is `.pio/build/esp32c3/firmware.bin` (301,296 bytes).

A temporary MSVC fixture compiled the production reader loop with simulated USB, PN532, OLED and NVS. It checked the default Type A scan, split commands and CRLF, debug on and off, failed saves, repeat writes, saved mode loading, mixed poll ordering, mode changes during recovery, oversized commands, full 4-, 7- and 10-byte frames, and the 250 ms removal debounce.

Pending bench checks cover USB commands during normal polling and recovery, sticker and Jewel reads, OLED display, Android Jewel events and mode retention across a physical power cycle.
