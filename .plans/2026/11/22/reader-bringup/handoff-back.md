# PN532 I²C bench results for Electro

## Shared I²C firmware

The [firmware specification](../../../../../specification/reader.md#shared-i²c-bench-diagnostic) describes the common polling firmware and both boards' pin assignments. See the [Electro bench procedure](../../../../../../../VectorMind/electro-context/projects/nfc-reader/README.md#i²c-comparison-on-the-cucumber) for the Cucumber harness and electrical checks.

The current image polls continuously and emits `Tag UID:` once on presentation. Remove the card until `Tag removed` appears, then present it again. The earlier one-shot image returned UID `0D 72 08 07` in four consecutive Cucumber resets. See the [implementation record](implementation.md#continuous-uid-polling).

Run the corresponding commands from the firmware repository when authorized to flash. Close the monitor before uploading. Windows last detected Cucumber DEBUG on `COM8`.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e cucumber_s2_i2c -t upload --upload-port COM8
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor -e cucumber_s2_i2c -p COM8 -b 115200
```

Use `pio device list` to identify the ESP32-C3 native USB port, then select that port for upload and monitoring with `-e esp32c3`.

## Empty-field single-read experiment

The earlier 11-byte test started at boot and waited for reset. A PASS indicated a valid zero-target reply with response bytes `D5 4B 00`.

The earlier Cucumber image returned a complete zero-target reply in 26 ms with an empty antenna and in 21 ms with the supplied card in place. A separate run stopped at the version-command ACK. Testing the consolidated images and detecting a known-good Type A card remain open. The [implementation record](implementation.md) holds these captures and the earlier I²C and HSU results.
