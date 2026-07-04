# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

PlatformIO firmware for two ESP32 + LoRa nodes (TTGO LoRa32 T3) that bridge a dry-contact "call for heat" signal wirelessly between a Honeywell R9H911RF3000 thermostat relay box and a BAXI System 35/80 IE boiler's external-control input, when the two are too far apart to wire directly. Full design rationale, hardware wiring (including the mains-voltage boiler interface), and the verification/bring-up plan live in [PLAN.md](PLAN.md) — read it before making protocol, pin, or safety-timeout changes; it documents *why* values were chosen, not just what they are.

## Commands

`pio` is PlatformIO Core, installed by the VSCode extension under `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`. If `pio` isn't on PATH in the current shell, call it via that full path or open a new terminal after it's been added to PATH.

```sh
pio run                       # build both environments (tx_honeywell, rx_boiler)
pio run -e tx_honeywell       # build just the TX (Honeywell-side) firmware
pio run -e rx_boiler          # build just the RX (boiler-side) firmware
pio run -e tx_honeywell -t upload   # flash to a connected board
pio device monitor -b 115200  # serial monitor (both nodes log over Serial)
pio run -t clean              # clean build artifacts
```

There are no automated tests — this is embedded firmware with no host-side test harness. Verification is hardware bring-up, per the step-by-step procedure in PLAN.md's "Verification Plan" section (bench test → range test → fail-safe timeout test → manual boiler-relay test → full end-to-end test).

## Architecture

Single PlatformIO project, two firmware images sharing common code, selected via `build_src_filter` in [platformio.ini](platformio.ini):

- `env:tx_honeywell` builds only [src/tx_main.cpp](src/tx_main.cpp) — runs on the node next to the Honeywell relay box.
- `env:rx_boiler` builds only [src/rx_main.cpp](src/rx_main.cpp) — runs on the node next to the boiler.
- Both link against [include/protocol.h](include/protocol.h) (shared pin map, LoRa radio params, timing constants, and the `HeatCallPacket` wire struct) and the local [lib/LoRaLink](lib/LoRaLink/LoRaLink.h) library, a wrapper around RadioLib's SX1276 driver that also owns packet authentication (see below) — callers only ever see the plain `HeatCallMessage` (state/uptime/counter), never the raw wire bytes.

**Data flow:** TX debounces a dry-contact GPIO input (`APP_PIN_CONTACT_INPUT`) and sends a `HeatCallMessage` over LoRa immediately on any state change, plus a heartbeat every `HEARTBEAT_INTERVAL_MS`. RX applies the received `state` to a relay output GPIO (`APP_PIN_RELAY_OUTPUT`) on every valid packet, and tracks `lastSeenAt`. RX's watchdog forces the relay OFF if `WATCHDOG_TIMEOUT_MS` elapses without a valid packet — this is the core fail-safe: heating must never be left on if the wireless link drops. Both nodes render live status (LoRa init state, contact/relay state, link health, RSSI/SNR, packet counters) to the onboard SSD1306 OLED via U8g2, for field diagnostics without a laptop.

**Packet authentication:** every `HeatCallPacket` carries a truncated HMAC-SHA256 (keyed by `LORA_PSK` in the gitignored `include/secrets.h`) plus a per-boot random session id and a monotonic counter, so `LoRaLink::poll()` silently drops forged or replayed packets — see PLAN.md "Security design" for the full rationale. `include/secrets.h` must never be committed; `include/secrets.example.h` is the checked-in template. If that key ever leaks (e.g. gets committed), it must be rotated (`openssl rand -hex 16`) and reflashed to both nodes.

**Changing protocol/timing constants:** all of them live in `protocol.h` and are shared by both environments — there's no per-node config. `WATCHDOG_TIMEOUT_MS` must stay meaningfully larger than `HEARTBEAT_INTERVAL_MS` (currently ~3.6x) or the RX node will false-trigger the fail-safe on normal heartbeat jitter.

**Board pin map caveat:** the LoRa/OLED pin constants in `protocol.h` are for the `ttgo-lora32-v21` board revision (LilyGo/TTGO LoRa32 T3 v1.6.1, confirmed hardware). TTGO LoRa32 T3 has multiple hardware revisions (v1.6, v1.6.1, v2.0, v2.1.6) with different pin assignments, notably the LoRa `RST` pin — confirm against the actual board silkscreen before trusting these on new hardware, per the note in PLAN.md.

**Safety note:** the RX node's relay output ultimately switches mains voltage at the boiler (BAXI manual Section 8.8 — terminal 1/2 carries 230V, not a low-voltage signal). Firmware changes to the RX relay logic are safety-relevant, not just functional — see PLAN.md's hardware design and safety-check sections before altering `rx_main.cpp`'s relay or watchdog behavior.
