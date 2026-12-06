# Manta BLE transport implementation

**Status** Done  
**Implementation** 100%  
**Validation** Partial, both firmware environments built successfully. Physical reader verification is pending.  
**Deployment** Awaiting owner flash.

Run `pio run -e esp32c3 -e esp32c3_ble` from the firmware repo. Both use ESP32-C3-DevKitM-1, espressif32 6.12.0, Arduino-ESP32 2.0.17, PN532-Arduino 1.1.0 and U8g2 2.36.15. The BLE build uses 1,001,730 bytes of the standard 1,310,720-byte app slot.

The PN532 loop queues snapshots and the BLE task sends acknowledged indications separately. A stalled indication closes the link so a reconnect can read current presence.

Upload `esp32c3_ble` and check discovery, UID lengths, removal, and reconnection with the Android companion.
