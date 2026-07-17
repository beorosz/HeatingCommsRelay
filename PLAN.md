# Wireless Relay Bridge: Honeywell R9H911RF3000 → BAXI System 35/80 IE

## Context

The Honeywell R9H911RF3000 is a wireless relay box: it receives RF signals from a wireless room thermostat and closes a volt-free relay contact to signal "call for heat." Normally that contact wires directly into the boiler's room-thermostat input terminals (a simple dry-contact loop — closed = heat allowed, open = no heat).

In this installation, the Honeywell relay box and the BAXI System 35/80 IE boiler are not close enough (or not easily cable-routable) to connect that contact directly. The goal is to bridge the dry-contact signal wirelessly using two ESP32 + LoRa nodes:

- **TX node** ("Honeywell side"): reads the Honeywell relay's contact state and transmits it over LoRa.
- **RX node** ("Boiler side"): receives that state and drives its own relay, wired in place of the boiler's room-thermostat link, to replicate the contact state at the boiler.

This is a comfort/control bridge, not a gas-safety device — the boiler retains its own internal safety interlocks (flame supervision, overheat cutout, lockout) regardless of what this system does. The worst-case failure mode this design must guard against is the RX relay getting stuck closed (heating runs unattended indefinitely) if the wireless link is lost — confirmed with the user that on link loss the RX node must time out and force the relay **open (heat off)**.

Confirmed parameters:
- Hardware: **TTGO LoRa32 T3** boards for both nodes (integrated ESP32 + SX127x LoRa + OLED).
- Band: **433 MHz** ISM — requires the 433 MHz SKU/antenna variant of the T3 board on both ends.
- Fail-safe: turn heating **OFF** after a missed-heartbeat timeout.
- Power: mains/USB available at both install locations — no battery/deep-sleep design needed; both nodes run continuously.

**Confirmed from the BAXI 35/80 IE installation manual (Section 8.8, p.21):** the boiler's external-control input is **mains voltage, not a low-voltage dry contact**. Terminal 1 on the boiler's terminal strip carries 230V live (sourced from the boiler's own selector switch when it's in the CH/DHW position); the external control's switched contact must return that live to terminal 2 to call for heat, and removing the factory link between 1 & 2 is what enables external control. The manual is explicit: *"The external control MUST be suitable for 230V switching and fused 3A maximum."* This is the same architecture used for a wired room thermostat or zone valve switch in the manual's wiring Schemes 1–4 (Section 8.9) — the "thermostat" is just a switch contact, but it's carrying the boiler's own mains live through it, not a separate low-voltage signal. This means **both ends of this bridge are mains-voltage interfaces**, and the relay hardware/wiring must be treated as mains electrical work, not low-voltage hobbyist wiring.

## Hardware Design

**TX node (Honeywell side):**
- TTGO LoRa32 T3, powered via USB/5V adapter near the Honeywell R9H911RF3000.
- The Honeywell relay box's output is a switch contact (likely itself mains-powered, with its relay contact normally wired in series with the boiler's switched-live loop). To sense it without putting mains anywhere near the ESP32's logic pins, feed a **local 230V supply** (independent of the boiler's wiring — just the mains supply already available at the Honeywell box's location) through the Honeywell relay's NO contact into the coil of a small **mains-rated relay module** (or an isolated AC-sense module). That relay's own low-voltage dry contact (its NO/COM on the control side) is then wired to a free GPIO (e.g. `GPIO13`, `INPUT_PULLUP`, contact to GND) — giving full galvanic isolation between the sensed 230V loop and the ESP32.
- Software debounce (~50–100 ms) on this GPIO to avoid relay chatter generating excessive LoRa traffic.

**RX node (Boiler side):**
- TTGO LoRa32 T3, powered via USB/5V adapter near the boiler.
- Drives a **mains-rated relay module** (NO contact, rated comfortably above 3A/250V — common 10A/250V relay boards are fine) via a free GPIO (e.g. `GPIO25`). The relay's coil/logic side is driven by the ESP32 at 3.3V/5V through the module's onboard opto-isolation (standard on these boards); the relay's switched NO/COM contacts are wired directly across boiler terminals 1 & 2, in place of the factory link, exactly as Section 8.8 describes for any external control.
- Use a relay module/enclosure that keeps the mains-side screw terminals physically separated from the ESP32 and its wiring — this is mains wiring inside the boiler's control box area, not a low-voltage signal tap.

**Safety checks before wiring into the boiler (must do, not optional):**
1. Isolate the boiler's electrical supply (fused double-pole isolator, per Section 7.7) before opening the case or working at the terminal strip.
2. With the boiler selector switch in the CH/DHW position and supply restored, verify with a multimeter that terminal 1 is live (230V) and terminal 2 is dead until the link/control closes — confirming the wiring matches Section 8.8 before connecting the relay.
3. Given this is mains-voltage work on a gas boiler's control circuit (not a SELV smart-thermostat tap), it's worth having a qualified heating engineer/electrician check or carry out the boiler-side relay wiring, consistent with the manual's repeated requirement that this work be done by "a Competent Person" (Section 7.1/1.2) and the ETCI/I.S. 813 electrical references throughout.

**Note on board pin maps:** confirmed hardware is LilyGo/TTGO LoRa32 T3 **v1.6.1**, which corresponds to PlatformIO board id `ttgo-lora32-v21` ("TTGO LoRa32-OLED v2.1.6" — LilyGo's silkscreen/marketplace revision numbers and PlatformIO's board ids don't line up 1:1, but the v21 variant's pin map is the match). Notably its LoRa `RST` line is GPIO23, not GPIO14 as on the older TTGO LoRa32 V1 board — mixing that up leaves the SX1276 unreset at boot and `radio.begin()` failing, which surfaces as the RX node stuck in "Link: FAULT". If a different physical board shows up in this project, recheck against `%USERPROFILE%\.platformio\packages\framework-arduinoespressif32\variants\*\pins_arduino.h` rather than trusting silkscreen labels alone.

## Software Design (PlatformIO)

Single PlatformIO project, two firmware environments sharing common protocol code:

```
HeatingCommsRelay/
  platformio.ini          # env:tx_honeywell, env:rx_boiler
  include/
    protocol.h             # shared packet struct + pin/timing constants
  lib/
    LoRaLink/              # thin wrapper around RadioLib send/receive
    PushoverNotifier/      # RX-only: WiFi + Pushover link-status notifications
  src/
    tx_main.cpp             # TX node firmware
    rx_main.cpp             # RX node firmware
```

- **Library:** [RadioLib](https://github.com/jgromes/RadioLib) (`jgromes/RadioLib`) — actively maintained, supports the SX127x radio on the T3 boards, simple point-to-point packet API (no LoRaWAN infrastructure needed).
- **platformio.ini** sketch:
  ```ini
  [env:tx_honeywell]
  platform = espressif32
  board = ttgo-lora32-v21    ; LilyGo/TTGO LoRa32 T3 v1.6.1
  framework = arduino
  build_src_filter = +<tx_main.cpp>
  lib_deps = jgromes/RadioLib

  [env:rx_boiler]
  platform = espressif32
  board = ttgo-lora32-v21
  framework = arduino
  build_src_filter = +<rx_main.cpp>
  lib_deps = jgromes/RadioLib
  ```

**Protocol (kept deliberately simple — no ACK/retry handshake needed since both ends are mains-powered and can just heartbeat):**
- Packet: `{ uint8_t magic; uint32_t sessionId; uint32_t counter; uint8_t state; uint32_t uptimeMs; uint8_t mac[8]; }` — see "Security design" below for `sessionId`/`counter`/`mac`.
  - `magic` is a fixed network ID byte so the RX node cheaply ignores any stray/foreign LoRa traffic on the same band before bothering to check the MAC.
  - `state` = 0/1 for call-for-heat off/on.
- TX node sends this packet **every 5s as a heartbeat**, and **immediately on any state change** (in addition to the next scheduled heartbeat).
- RX node applies the relay state on **every valid packet received** (heartbeat or change) and records `lastSeen = millis()`. "Valid" now also means it passed authentication — see below.
- RX node watchdog: if `millis() - lastSeen > 15–20s` (≈3–4 missed heartbeats), force relay **OFF** and flag a fault state, regardless of last received state.

**Security design:** plain LoRa has no authentication — anyone within RF range with an SDR could forge a `state=1` packet (or replay a captured one) to switch the boiler on without going through the Honeywell thermostat at all. Since the payload itself isn't sensitive (a boolean plus an uptime counter), the goal here is *authenticity and freshness*, not confidentiality, so packets stay in the clear and get a MAC rather than full authenticated encryption:
- A 128-bit pre-shared key (`LORA_PSK`, in the gitignored `include/secrets.h`, generated with `openssl rand -hex 16` and flashed identically to both nodes — see `include/secrets.example.h` for the template) keys an HMAC-SHA256 computed over every field of the packet except the MAC itself, truncated to the first 8 bytes (64 bits — already far beyond what's forgeable off a captured packet or two). RX drops any packet whose MAC doesn't match, silently, the same way it already drops foreign-magic or CRC-failed packets.
- Replay protection: TX picks a random 32-bit `sessionId` once per boot and a `counter` that increments on every packet sent within that boot. RX remembers the last `(sessionId, counter)` it accepted; a new `sessionId` (i.e. the TX node rebooted) is always accepted, but within the same session `counter` must strictly increase, so replaying a captured packet is rejected. (This deliberately doesn't try to protect the very first packet of a brand-new RX boot against a session it's never seen — that's an inherent bootstrap gap in any nonce scheme without persisted state across power cycles, and isn't worth flash-wearing NVS writes on every heartbeat for a home heating link.)
- Key compromise/rotation: if `include/secrets.h` is ever committed or otherwise leaked, treat the key as burned — regenerate with `openssl rand -hex 16` and reflash **both** nodes with the new key (mismatched keys just look like a permanently forged/dropped link, not a crash).

**Status/diagnostics:** both T3 boards have an onboard OLED — use it to show current relay/contact state, last RX time, RSSI/SNR, and link-health (OK/FAULT). This gives a no-laptop way to verify the system is working once installed in the loft/airing cupboard, and is low effort since the display is already on the board.

**Remote notifications (RX node only):** the RX node also joins WiFi and sends a Pushover push notification whenever its LoRa link status (the same `linkOk`/watchdog check driving the OLED and relay fail-safe) transitions — "LoRa link established" or "LoRa link LOST - heat call forced OFF" — so a dropped link is visible without walking over to read the OLED. This is diagnostics only, layered on top of the existing fail-safe, not a replacement for it:
- The relay watchdog's OFF decision always runs and completes *before* a notification is attempted (`rx_main.cpp` `loop()`) — sending a push notification can block for a few seconds on a slow/absent network, and that must never delay the safety-relevant relay action.
- `PushoverNotifier` is best-effort: if WiFi isn't connected it just logs and skips (no queue/retry — a missed transition notification is superseded by the next one anyway), and it retries the WiFi connection periodically (`WIFI_RETRY_INTERVAL_MS`, `protocol.h`) without blocking the main loop.
- WiFi SSID/password and the Pushover app/user tokens are secrets, added alongside `LORA_PSK` in the gitignored `include/secrets.h` (template in `include/secrets.example.h`). TX doesn't need or use them.
- **TLS:** the POST body carries the Pushover tokens, so the connection must actually verify it's talking to Pushover, not just encrypt — `WiFiClientSecure::setInsecure()` would accept any server (e.g. a MITM on a rogue AP) and leak the tokens to it. `PushoverNotifier` instead pins `api.pushover.net`'s current root CA (`lib/PushoverNotifier/pushover_root_ca.h`, DigiCert Global Root CA, self-signed, valid to 2031-11-10) via `setCACert()`. A full auto-updating CA bundle (`WiFiClientSecure::setCACertBundle()`) was considered and rejected for now: arduino-esp32 doesn't ship a pre-built bundle under PlatformIO the way the Arduino IDE does, so using it would mean adding a new build-time dependency (fetching a root CA list, running ESP-IDF's `gen_crt_bundle.py`, embedding the result via `board_build.embed_files`) — more moving parts than this project's scope justifies. Trade-off: if Pushover ever switches CA provider, verification fails closed (notifications silently stop, logged over serial) until the pinned cert in `pushover_root_ca.h` is updated and the RX node is reflashed. This doesn't affect the relay fail-safe either way.

## Verification Plan

1. Flash both nodes, bench test side by side with serial monitor: jumper the TX GPIO to simulate the Honeywell contact closing/opening, confirm RX relay follows within ~1s and OLEDs show matching state.
2. Move the nodes apart to their real installation distance/walls, confirm link still working (check RSSI/SNR on OLED, not just "did it connect once").
3. Fail-safe test: power off the TX node (or block the RF path), confirm the RX relay drops to OFF and fault is shown within the configured timeout (~15–20s), and recovers automatically when TX comes back. Also confirm the RX OLED's `Link:`/`WiFi:` line and a Pushover push both report the link loss, and that a second push arrives ("LoRa link established") when TX comes back — and that the relay's OFF transition in step 3 isn't perceptibly delayed by the notification send.
4. Before connecting to the boiler: with supply isolated, remove the factory link between terminals 1 & 2 and wire in the RX relay module as described above. Restore supply, verify terminal 1 is live and terminal 2 is dead with the relay open, then manually energize the RX relay (e.g. force the GPIO high over serial) and confirm terminal 2 goes live and the boiler responds with a normal heat call — do this manual test before relying on the full wireless chain.
5. Final end-to-end test: trigger the Honeywell relay box via the actual wireless room thermostat, confirm the boiler fires up, and confirm it shuts off correctly when the thermostat satisfies.
