# SuperMini V2 return to Electro

Use the `esp32c3_supermini` environment for the displayless V2 harness. Connect PN532 SDA to GPIO4 and SCL to GPIO3. The board uses the existing BLE service on battery and the native USB console for bench service. The new profile does not assign a battery ADC pin.

See the [firmware profile](../../../../../specification/reader.md#esp32-c3-supermini-v2-profile) and [implementation and build status](implementation.md). Bench validation needs a PN532 version response, a Topaz tap and removal over BLE, and a cold boot on battery with the USB cable unplugged.
