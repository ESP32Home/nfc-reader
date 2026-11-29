# C3 USB tag events return handoff

**From** ESP32Home/nfc-reader. **To** VectorMind/electro-context. **Consumer** ESP32Home/nfc-reader-android.

Use `esp32c3_phone` for native USB at 115200. All three PlatformIO environments built successfully. The local phone image is `.pio/build/esp32c3_phone/firmware.bin` and was built from the working tree based on `082dee1a0ed01b39af34b12a35bfa640cc5cca24`. Its SHA-256 is `6921fc4aca7f0145cd367c25199b9dc0688609a20ea1ee8d9cfd3ba819039695`. The image awaits flashing.

The simulated UID `00 12 AB CD` produced `@MANTA/1 TAG 0012ABCD` on arrival and `@MANTA/1 REMOVED 0012ABCD` on confirmed removal, each as one write ending in `0A`. The hold, short gap, direct swap, removal and re-tap simulation produced `TAG A`, `TAG B`, `REMOVED B`, `TAG B`. The Android consumer can clear the displayed UID when it matches the UID in a `REMOVED` frame. The existing exact-match arrival parser can continue accepting `TAG`. See the [serial contract](../../../../../specification/reader.md#c3-phone-usb-profile) and the [implementation record](implementation.md#local-verification).

The compiled phone idle screen uses a larger smiling manta and no text. Physical OLED verification, UID agreement, and a photo or panel observation remain pending. Check the desktop USB sequence and recovery first. On the desktop and Android, tap with the port closed, confirm the OLED responds, then reopen while holding the tag and check the capture for stale bytes. The C3 hardware CDC API exposes transport readiness, and host-side buffering still needs validation.

Record the desktop and phone captures with the [Electro integration packet](../../../../../../../VectorMind/electro-context/plans/2026-11/29/nfc-reader-usb-audio/plan.md). The earlier diagnostic observations remain in the [bring-up handoff](../../22/reader-bringup/handoff-back.md).
