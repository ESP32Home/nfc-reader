# Cucumber v1.1 results for Electro

## Empty-field single-read experiment

The [implementation record](implementation.md#empty-field-single-read-experiment) describes the one-shot firmware. Leave tags out of range. After boot, the test waits 15 seconds before touching I²C, then reports the result and waits for reset. A PASS includes `D5 4B 00` and a valid checksum.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e cucumber_s2_i2c_empty_poll -t upload --upload-port COM8
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor -e cucumber_s2_i2c_empty_poll -p COM8 -b 115200
```

## I²C comparison

The `cucumber_s2_i2c` target uses GPIO16 SDA and GPIO17 SCL at 100 kHz. The [firmware specification](../../../../../specification/reader.md#cucumber-v11-i²c-bench-diagnostic) defines the diagnostic, and the [implementation record](implementation.md#esp32-s2-cucumber-v11-i²c-diagnostic) records validation. The owner reported the PN532 switches set for I²C. Reader power cycling, VCC suitability, pull-ups and SDA/SCL idle voltages remain unverified. Follow the [Electro I²C bench procedure](../../../../../../../VectorMind/electro-context/projects/nfc-reader/README.md#i²c-comparison-on-the-cucumber).

Windows listed the FTDI DEBUG bridge on `COM8`. Run from the firmware repository when authorized to flash. Close the monitor before uploading.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e cucumber_s2_i2c -t upload --upload-port COM8
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor -e cucumber_s2_i2c -p COM8 -b 115200
```

Capture the address ACK, command ACK and firmware version. Present the S50, remove it until the console reports removal, then present it again without rebooting. Capture both full UIDs or the first failed stage and measured SDA/SCL idle voltages.

## HSU diagnostic

**Target** [Electro NFC reader project](../../../../../../../VectorMind/electro-context/projects/nfc-reader/README.md#esp32-s2-cucumber-v11-serial-bench-test).

The firmware workspace added the `cucumber_s2_hsu` target in response to the [Cucumber handoff](handoff-cucumber-hsu.md). The [firmware specification](../../../../../specification/reader.md#cucumber-v11-hsu-bench-diagnostic) defines the serial output and tag behavior. The [implementation record](implementation.md#esp32-s2-cucumber-v11-hsu-diagnostic) records build versions and results.

Both the S2 diagnostic and the C3 target built successfully. The S2 image is `.pio/build/cucumber_s2_hsu/firmware.bin`.

Windows listed the FTDI DEBUG bridge as `COM8` (`0403:6015`). Before attaching the reader's UART leads, verify continuity, common ground, supply suitability and 3.3 V-compatible signal levels using the Electro bench procedure. With power removed, set both PN532 switches OFF, then power-cycle. Use the Cucumber DEBUG port and leave OTG unplugged.

Run these commands from the firmware repository when ready to flash. Close the monitor before uploading.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e cucumber_s2_hsu -t upload --upload-port COM8
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor -e cucumber_s2_hsu -p COM8 -b 115200
```

**Bench evidence** Port enumeration completed. Upload and new-firmware serial capture are pending. Capture the startup banner and two successful firmware-version responses, using a reset if needed. Present the S50, remove it until the console reports `ISO14443A tag removed`, then re-present it without resetting. Record both full UID lines or the stage-specific error from a failed exchange.
