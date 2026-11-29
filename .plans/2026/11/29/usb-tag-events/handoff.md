# C3 USB tag events and idle display

**From** VectorMind/electro-context. **To** ESP32Home/nfc-reader. **Consumer** ESP32Home/nfc-reader-android. The phone app needs live Jewel arrivals over native USB. The owner also asked for a friendlier idle display. Start the local SDD plan from this handoff. [Current reader spec](../../../../../specification/reader.md) · [Integration plan and parser rules](../../../../../../../VectorMind/electro-context/plans/2026-11/29/nfc-reader-usb-audio/plan.md#proposed-serial-contract)

## USB output

Start at the changed-UID branch in `src/main.cpp`. It currently prints the UID as diagnostic text in several writes. Add a phone profile derived from the existing C3 PlatformIO environment (suggested name `esp32c3_phone`). Use its Jewel-only scanning, native CDC at 115200, display and dependency pins. Retain the C3 and Cucumber diagnostic targets for bench work.

For bytes `00 12 AB CD`, emit exactly `@MANTA/1 TAG 0012ABCD\n` where the terminator is one byte `0A`. Use ASCII, single spaces, eight uppercase hex digits in read order, and one complete buffered frame per arrival. Reserve the prefix for these frames. Silence application startup, removal and recovery logs on the phone port. Platform boot text may be filtered by the consumer. Scanning and OLED updates must work with the phone port closed.

Reuse the existing presence transition. First valid Jewel A emits A once. Holding A emits nothing further. A direct swap to B emits B immediately. Confirmed removal rearms B after the existing 250 ms debounce. An I²C failure clears pending removal and cannot by itself produce another arrival. Removal produces no protocol frame. Only a fresh arrival triggers a frame after the port opens. There is no replay handshake.

## Proposed idle display

For the C3 phone profile, try a small smiling manta outline in the upper half of the 72 × 40 monochrome panel and a centered **TAP TAG** below. Draw a static screen at startup and on confirmed removal, reusing the existing display transitions in `src/uid_display.h` and `src/main.cpp`. Draw the UID immediately on detection using the existing two rows of four digits. Keep polling free of animation delays and repeated idle redraws. The artwork is a proposal. If detail disappears at actual size, try centered **TAP** / **TAG** in the existing large type. Choose the idle face after viewing the physical panel.

## Checks and return

1. Build the phone environment and both existing diagnostic environments. Record exact commands and versions. Check an exact-byte fixture with a leading zero independently of which physical tags are available.
2. Capture cold boot, A held, a brief empty interval under 250 ms, A → B, debounced removal and B re-tap. The full sequence should yield exactly three arrival frames (A, B, B). Exercise transport-error recovery separately and check for false rearming or framed diagnostics.
3. On the C3, check idle → UID → idle at actual size, including text clipping and agreement between OLED digits and serial bytes. Exercise a scan with the serial port closed. A desktop USB capture can verify framing before Android integration.
4. Record implementation and bench results separately. Return the firmware profile, revision, sample bytes, OLED photo or observation and pending checks in `handoff-back.md`. Update the durable firmware spec with the delivered profile and chosen display behavior. Keep the earlier bring-up checks tracked in their existing packet.
