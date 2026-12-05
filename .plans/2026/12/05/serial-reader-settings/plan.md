# Serial reader settings

The two C3 images require reflashing to switch between the bench and Android workflows. The [reader specification](../../../../../specification/reader.md) defines scan behavior and USB events.

Use one `esp32c3` build. Send commands over native USB at 115200 baud. Apply mode changes between scan cycles and restore the saved mode after reset.

| Decision | Resolution | Status |
| --- | --- | --- |
| Defaults | Use Type A on fresh NVS and start every boot with diagnostics off. | closed |
| Persistence | Save the mode to ESP32 NVS before applying it. Report failure and retain the active mode if saving fails. | closed |
| USB compatibility | Preserve Jewel event bytes. Use the same event format with the full UID for Type A. The existing Android parser accepts eight-digit UIDs. | closed |
| Mode transition | Clear tracked presence and the OLED on a successful change. Emit removal events for cleared UIDs. | closed |

Build the single environment. Validate command handling, failed writes, reboot persistence, recovery, and USB frames. Bench checks cover Type A, Jewel and mixed polling, then a power cycle and Android Jewel events.
