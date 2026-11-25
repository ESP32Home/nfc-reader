# Reader bring-up plan

## Problem and intended result

The owner moved the PN532 to HSU after intermittent communication on the shared I²C bus. Verify that the OLED alternates between `OK` and the NFC health result every five seconds and the reader answers the version command consistently. The later card milestone requires a complete visible UID. Follow the [firmware contract](../../../../../specification/reader.md) and the hardware references in [WORKFLOW.md](../../../../../WORKFLOW.md).

## Design decisions

| Choice | Proposal and rationale | Confidence | Status |
| --- | --- | --- | --- |
| Build baseline | Adopt the nfc_audio PlatformIO baseline: environment esp32c3, platform espressif32, board esp32-c3-devkitm-1, Arduino framework, serial monitor 115200. Confirm the build and board behavior separately. | High | closed |
| Bus and wiring | Keep the OLED on GPIO5/GPIO6 I²C and use the owner's crossed GPIO21/GPIO20 HSU wiring for the PN532. Keep the USB monitor on the native USB interface. | High | closed |
| PN532 diagnostic driver | Use Seeed Studio PN532-Arduino v1.1.0 with the hardware HSU transport. Report command ACK failures and firmware-version response failures separately. | High | closed |

## Open points

| Choice | Proposal and verification | Confidence | Status |
| --- | --- | --- | --- |
| OLED geometry | Confirm that the alternating `OK` and NFC status frames render correctly on the actual panel. For the later card milestone, check that a complete UID fits, wrapping if needed. | Medium | open |

## Implementation and acceptance sequence

1. When implementation is requested, inspect the prototype configuration and pin definitions. Configure the C3 target, select the drivers, build, and record the exact environment and versions.
2. Before powered tests, verify continuity, PN532 VCC suitability, common ground and ESP32-compatible UART levels.
3. Check for OLED acknowledgement at `0x3C` and visually confirm both five-second phases. Capture multiple PN532 firmware-version reports over the native USB console to verify that HSU responds consistently.
4. Present the supplied card, record its full UID and check the OLED against the returned bytes. Remove and present it again. Capture a fresh read and confirm the same UID appears without reset.
5. Return the build result, serial evidence, display observation and outstanding checks to the Electro packet. Mark each unrun check pending.

## Cucumber v1.1 HSU diagnostic

The [Cucumber handoff](handoff-cucumber-hsu.md) requests an alternate-controller test after the C3 repeatedly timed out waiting for the command ACK. Add a separate ESP32-S2 Arduino target and preserve the C3 OLED diagnostic. The [reader specification](../../../../../specification/reader.md) defines both targets.

| Decision | Proposal and rationale | Confidence | Status |
| --- | --- | --- | --- |
| S2 build | Use the ESP32-S2-Saola-1 definition for its ESP32-S2 and 4 MB flash settings. Use explicit UART0 console pins and internal RAM for the diagnostic. | High | closed |
| HSU commands | Share the firmware-version check across targets. On S2, configure normal mode and finite passive activation retries through the HSU transport, then distinguish a valid empty poll from a failed exchange. | High | closed |
| Card presentation | Log a changed UID immediately and rearm the same UID after two consecutive valid empty polls. Quiet empty polls and print a periodic heartbeat. | High | closed |
| Bench verification | Confirm the UART wiring and electrical prerequisites, then capture the startup banner, two version successes and two presentations of the S50 card on the DEBUG port. | Medium | open |

## Cucumber v1.1 I²C comparison

The [I²C handoff](handoff-cucumber-i2c.md) reports that a valid outgoing HSU command produced no visible full-swing ACK. Add an I²C comparison target with the existing Cucumber harness and DEBUG console. See the [firmware contract](../../../../../specification/reader.md#cucumber-v11-i²c-bench-diagnostic).

| Decision | Proposal and rationale | Confidence | Status |
| --- | --- | --- | --- |
| Test target | Add `cucumber_s2_i2c` with GPIO16 SDA, GPIO17 SCL, 100 kHz and address `0x24`. Keep HSU available on both existing targets. | High | closed |
| Transport | Keep the pinned PN532 command definitions. Use a local Wire transport to bound waits and handle the write status, ready status, short reads and response validation explicitly. Share Cucumber UID polling across builds. | High | closed |
| Bench verification | Verify the electrical prerequisites and record the address, command ACK, version response and two reads of the same card on DEBUG. Capture the first failed stage and measured idle levels if the exchange fails. | Medium | open |

### Empty-field single-read experiment

The owner captured a valid ready response prefix with length three after the tag-poll ACK. The full response was absent from the decoded trace after the resend request. Build a separate diagnostic with one empty-field tag poll. The owner confirmed that reset keeps the DEBUG connection open, so the test starts at boot. Keep the existing bus and response timings. Read the expected 11 bytes in one transaction and validate the zero-target frame. Leave the standard diagnostics available for comparison.

### Shared I²C firmware

The owner requested two targets running the current one-shot test. Keep `esp32c3` for GPIO5/GPIO6 and native USB, and `cucumber_s2_i2c` for GPIO16/GPIO17 and DEBUG UART0. Both targets use one sketch and the existing PN532 transport. Retire HSU, OLED diagnostics and the separate Cucumber experiment target. Build both targets and record the first on-board comparison separately.

### Card-present single-read experiment

The ready frame for the detected card advertises length `0x0C`. Read the 20-byte I²C frame in one transaction, validate the checksum and print the four-byte UID. Build both targets, flash the connected Cucumber, and capture the UID on DEBUG across resets.

### Continuous UID polling

Poll both boards from the shared I²C sketch. Validate a full tag response, emit each new UID once, and rearm after two confirmed empty polls. Keep transient I²C errors separate from field-empty results. Verify a held card, removal and re-presentation without rebooting. Report periodic status independently of the poll interval.

### Jewel tag polling

The owner identified a WhizTags Topaz 512 with NXP TagInfo. Keep Type A as the first scan in each cycle. Run the separate PN532 Jewel scan after a valid empty Type A reply and keep presence state per technology. Aim for a 500 ms Type A start-to-start cycle when both exchanges fit. Check Type A and Jewel presentation, holding, removal and re-presentation separately on the bench.

### Topaz-only bench build

Put the scan mode and interval in one set of built-in defaults for both boards. Select Jewel only at 500 ms for the first Topaz 512 test. The owner will flash and monitor at 115200 baud. Confirm the startup mode, one UID event while the tag is held, one removal event and a fresh UID event when the tag is presented again. The built-in values will become the fallback for future persistent settings. Wi-Fi and Bluetooth LE are deferred.

### Back-to-back Topaz polling

Use the working Topaz-only mode and remove the scheduled wait between scans. Report arrival on the first valid UID and debounce removal for 250 ms starting with the first valid empty scan. Check quick taps, duplicate suppression during brief gaps, and a fresh UID event after confirmed removal. Measure the actual scan timing on the bench.

### C3 UID display

Use the onboard OLED on GPIO5/GPIO6 for the most recently scanned UID. Compare its two rows against the serial UID in read order and confirm that presenting a different tag replaces all eight digits. The parked S2 target shares the reader sketch and builds without the display library.
