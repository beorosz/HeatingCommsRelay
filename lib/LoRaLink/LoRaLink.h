#pragma once

#include <RadioLib.h>
#include "protocol.h"

// Thin wrapper around RadioLib's SX1276 driver for exchanging
// HeatCallPacket structs point-to-point (no LoRaWAN infrastructure).
class LoRaLink {
public:
  LoRaLink();

  // Initializes the SX1276 radio. Returns true on success.
  bool begin();

  // Blocking transmit of a single packet. Returns true on success.
  bool send(HeatCallPacket packet);

  // Starts continuous interrupt-driven receive. Call once after begin(),
  // only needed on the RX (boiler-side) node.
  void startListening();

  // Non-blocking poll: returns true if a new valid packet was received,
  // populating `packet`, `rssi` (dBm) and `snr` (dB). Packets that fail
  // the magic-byte check or a radio-level CRC error are silently dropped.
  bool poll(HeatCallPacket& packet, float& rssi, float& snr);

private:
  Module mod;
  SX1276 radio;
};
