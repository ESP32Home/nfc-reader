# SuperMini V2 firmware

## Problem summary

The battery-powered NFC reader uses an ESP32-C3 SuperMini with no OLED. It needs a dedicated build that boots on battery power and reports tag events over BLE. The service USB console is available while the enclosure is open.

## Resolution summary

Add a SuperMini PlatformIO environment using the existing firmware and [reader contract](../../../../../specification/reader.md). Compile the SuperMini and both existing OLED environments. Verify address and firmware-version detection, then present, hold, remove and re-present a Topaz tag on battery with the USB cable unplugged.

## Design decisions

| Decision | Rationale | Status |
| --- | --- | --- |
| GPIO4 SDA and GPIO3 SCL | Both can carry the hardware I²C bus through the C3 GPIO matrix. | closed |
| No display dependency in the SuperMini build | The board has no OLED. Keep USB diagnostics and BLE using the existing protocols. | closed |
| Jewel on fresh SuperMini NVS | The V2 bench reference is a Topaz 512. Honor a valid saved mode on any profile. | closed |
| Generic ESP32-C3 4 MB definition with DIO flash | The pinned PlatformIO platform has no dedicated SuperMini board definition. Verify the actual board on the bench. | closed |

## Open points

None.
