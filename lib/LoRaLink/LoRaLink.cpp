#include "LoRaLink.h"
#include <Arduino.h>
#include <esp_system.h>
#include <mbedtls/md.h>
#include <stddef.h>
#include <string.h>

#include "secrets.h"

namespace {
// Single shared ISR flag - fine because each firmware image instantiates
// exactly one LoRaLink (TX node sends only, RX node listens only).
volatile bool packetReceivedFlag = false;

IRAM_ATTR void onPacketReceived() {
  packetReceivedFlag = true;
}

// HMAC-SHA256 over every field of `packet` except the trailing mac[]
// itself, truncated to PACKET_MAC_LEN bytes. Relies on HeatCallPacket
// being #pragma pack(1) with mac as its last member.
void computeMac(const HeatCallPacket& packet, uint8_t mac[PACKET_MAC_LEN]) {
  static const uint8_t key[] = LORA_PSK;
  uint8_t fullMac[32]; // SHA-256 output size

  const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_hmac(mdInfo, key, sizeof(key), reinterpret_cast<const uint8_t*>(&packet),
                   offsetof(HeatCallPacket, mac), fullMac);
  memcpy(mac, fullMac, PACKET_MAC_LEN);
}

bool constantTimeEqual(const uint8_t* a, const uint8_t* b, size_t len) {
  uint8_t diff = 0;
  for (size_t i = 0; i < len; i++) {
    diff |= a[i] ^ b[i];
  }
  return diff == 0;
}
} // namespace

LoRaLink::LoRaLink()
    : mod(LORA_PIN_CS, LORA_PIN_DIO0, LORA_PIN_RST, RADIOLIB_NC),
      radio(&mod) {}

bool LoRaLink::begin() {
  txSessionId = esp_random();

  int state = radio.begin(LORA_FREQUENCY_MHZ, LORA_BANDWIDTH_KHZ, LORA_SPREADING_FACTOR,
                           LORA_CODING_RATE, LORA_SYNC_WORD, LORA_TX_POWER_DBM);
  return state == RADIOLIB_ERR_NONE;
}

bool LoRaLink::send(uint8_t state, uint32_t uptimeMs) {
  HeatCallPacket packet;
  packet.magic = PACKET_MAGIC;
  packet.sessionId = txSessionId;
  packet.counter = txCounter++;
  packet.state = state;
  packet.uptimeMs = uptimeMs;
  computeMac(packet, packet.mac);

  int radioState = radio.transmit(reinterpret_cast<uint8_t*>(&packet), sizeof(packet));
  return radioState == RADIOLIB_ERR_NONE;
}

void LoRaLink::startListening() {
  radio.setPacketReceivedAction(onPacketReceived);
  radio.startReceive();
}

bool LoRaLink::poll(HeatCallMessage& msg, float& rssi, float& snr) {
  if (!packetReceivedFlag) {
    return false;
  }
  packetReceivedFlag = false;

  uint8_t buffer[sizeof(HeatCallPacket)];
  int state = radio.readData(buffer, sizeof(buffer));
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }

  HeatCallPacket packet;
  memcpy(&packet, buffer, sizeof(packet));
  if (packet.magic != PACKET_MAGIC) {
    return false;
  }

  uint8_t expectedMac[PACKET_MAC_LEN];
  computeMac(packet, expectedMac);
  if (!constantTimeEqual(expectedMac, packet.mac, PACKET_MAC_LEN)) {
    return false; // forged or corrupted - drop silently
  }

  if (rxSessionKnown && packet.sessionId == rxSessionId && packet.counter <= rxCounter) {
    return false; // replay of an already-seen packet
  }
  rxSessionKnown = true;
  rxSessionId = packet.sessionId;
  rxCounter = packet.counter;

  msg.state = packet.state;
  msg.uptimeMs = packet.uptimeMs;
  msg.counter = packet.counter;

  rssi = radio.getRSSI();
  snr = radio.getSNR();
  return true;
}
