#pragma once

#include <RadioLib.h>
#include "protocol.h"

// A received (or about-to-be-sent) heat-call update. This is the logical
// payload the application cares about; HeatCallPacket (protocol.h) is the
// on-air wire format with the authentication fields, which LoRaLink keeps
// internal.
struct HeatCallMessage {
  uint8_t state;     // 0 = no call for heat, 1 = call for heat
  uint32_t uptimeMs; // TX node's millis() at send time - informational only
  uint32_t counter;  // wire packet's session counter - informational only
};

// Thin wrapper around RadioLib's SX1276 driver for exchanging HeatCallPacket
// structs point-to-point (no LoRaWAN infrastructure). Also owns the
// HMAC-SHA256 packet authentication and session/counter replay protection
// described in PLAN.md "Security design" - callers only ever see plain
// HeatCallMessage values; forged or replayed packets are dropped inside
// poll() and never surfaced.
class LoRaLink {
public:
  LoRaLink();

  // Initializes the SX1276 radio and picks this node's random TX session
  // id. Returns true on success.
  bool begin();

  // Blocking transmit of a single authenticated packet. Returns true on
  // success.
  bool send(uint8_t state, uint32_t uptimeMs);

  // Starts continuous interrupt-driven receive. Call once after begin(),
  // only needed on the RX (boiler-side) node.
  void startListening();

  // Non-blocking poll: returns true if a new, authentic, non-replayed
  // packet was received, populating `msg`, `rssi` (dBm) and `snr` (dB).
  // Packets that fail the magic-byte check, a radio-level CRC error, MAC
  // verification, or the replay check are silently dropped.
  bool poll(HeatCallMessage& msg, float& rssi, float& snr);

private:
  Module mod;
  SX1276 radio;

  uint32_t txSessionId = 0;
  uint32_t txCounter = 0;

  bool rxSessionKnown = false;
  uint32_t rxSessionId = 0;
  uint32_t rxCounter = 0;
};
