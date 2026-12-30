# NFC reader firmware

Start with [WORKFLOW.md](WORKFLOW.md), the [reader specification](specification/reader.md) and the [bring-up plan](.plans/2026/11/22/reader-bringup/plan.md). This checkout owns ESP32-C3 firmware. The Electro device project owns the harness, electrical limits and bench evidence.

The current request covers planning only. Begin PlatformIO configuration and source generation when implementation is requested. Flashing and publication require an explicit request.

## Knowledge stays in the repository

Merge what an agent learns into this repository's own documentation and knowledge, in the same change. Do not keep it in separate memory files of an agent. They are hard to maintain, and other computers and agents do not see them.
