# C3 USB tag events plan

## Problem summary

The Android prototype needs machine-readable Jewel arrivals and confirmed removals so it can show whether a tag is present. The C3 bench console uses human-readable diagnostics. The phone profile also needs its own idle screen. See the [incoming handoff](handoff.md) and the [reader specification](../../../../../specification/reader.md).

## Resolution summary

Add `esp32c3_phone` as an opt-in C3 build with native USB at 115200 and the existing Jewel polling and OLED wiring. Emit versioned ASCII frames when the UID changes and when removal is confirmed. Polling and display transitions run independently of USB. Build all three targets and verify both frames against exact bytes.

## Design decisions

| Decision | Proposal | Rationale / impact | Confidence | Status |
| --- | --- | --- | --- | --- |
| Build profile | Extend `esp32c3` and reuse its flags and dependency pins. | The two bench targets retain their diagnostic consoles. | High | closed |
| Event and removal | Keep `TAG` and add `REMOVED` with the departing UID to MANTA/1. Emit it once at the existing 250 ms removal transition. | A direct swap emits only the new `TAG`. A brief gap or transport failure produces no removal. Existing exact-match `TAG` parsers ignore the new frame. | High | closed |
| USB output | Write one buffered LF-terminated frame when native CDC reports ready and has space for the frame. Drop unavailable writes at the event transition. | The application keeps no replay queue and does not wait for a host to open the port. | High | closed |
| Idle display | Render a larger, text-free smiling manta on startup and confirmed removal, as requested after the first implementation. Keep the current UID layout. | The manta uses the space previously occupied by the prompt. | High | closed |

## Open points

| Open point | Functional impact | Proposal | Confidence | Status |
| --- | --- | --- | --- | --- |
| Physical OLED verification | Confirms how the artwork and UID look on the panel. | Inspect idle, UID and idle again on the 72 × 40 panel. Check clipping and compare digits with the capture. | Medium | open |
| Host port readiness | The C3 hardware CDC driver reports USB readiness, while host-side port closure can depend on driver buffering. | Capture a tap with the port closed and check for stale bytes on reopen on the desktop and target Android host. | Medium | open |

## Exit checks

1. Build `esp32c3_phone`, `esp32c3` and `cucumber_s2_i2c`. Record the commands, versions and results.
2. Check the exact `TAG` and `REMOVED` frames for `00 12 AB CD`, including a single trailing `0A` on each.
3. Capture cold boot, A held, a sub-250 ms gap followed by A, a direct swap to B, confirmed removal and B re-tap. Expect `TAG A`, `TAG B`, `REMOVED B`, `TAG B`. Introduce an I²C failure during pending removal and verify that recovery with the same UID stays quiet.
4. Observe idle → UID → idle on the physical panel and verify that polling and OLED updates continue with the serial port closed. Keep the first firmware USB capture and the on-phone checks with the bench evidence.
