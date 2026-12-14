# SuperMini V2 firmware implementation — done

Progress: [####################] 100%

Validation: passed for compilation of `esp32c3_supermini`, `esp32c3`, and `esp32c3_ble` in the firmware workspace. The SuperMini build used 38,924 bytes of RAM and 988,466 bytes of the application partition. The first staged build hit a toolchain include-path error across all profiles, which cleared when built in the owning workspace. Hardware validation is pending.

PlatformIO environment `esp32c3_supermini` uses the pinned `espressif32@6.12.0` platform, Arduino framework, generic `esp32-c3-devkitm-1` 4 MB definition with DIO flash, and PN532 `v1.1.0`. It builds without U8g2. The two OLED environments still use U8g2 `2.36.15`. Build with `pio run -e esp32c3_supermini -e esp32c3 -e esp32c3_ble`.

The SuperMini uses GPIO4 SDA and GPIO3 SCL with the existing hardware I²C and recovery path. It starts in Jewel/Topaz mode on fresh NVS and accepts the existing scan mode commands. The BLE and USB protocols are shared with the existing reader. No hardware was flashed.
