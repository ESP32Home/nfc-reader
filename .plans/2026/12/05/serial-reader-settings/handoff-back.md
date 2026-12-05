# Serial reader settings return handoff

ESP32Home/nfc-reader → VectorMind/electro-context

Build `esp32c3` for the C3 reader. The [firmware specification](../../../../../specification/reader.md) defines commands on native USB at 115200 baud. Select `mode typea` for NTAG215 or `mode jewel` for the existing Android workflow. Mode selection persists in NVS and diagnostics start off on every boot.

The [implementation record](implementation.md) lists the build and host checks. Physical USB, sticker and Jewel polling, and retention across a power cycle are pending. The Android consumer currently accepts eight-digit UIDs, which accommodates Jewel. Seven-byte NTAG215 UIDs appear in the terminal and on the OLED.
