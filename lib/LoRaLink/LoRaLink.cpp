#include "LoRaLink.h"
#include <Arduino.h>
#include <string.h>

namespace {
// Single shared ISR flag - fine because each firmware image instantiates
// exactly one LoRaLink (TX node sends only, RX node listens only).
volatile bool packetReceivedFlag = false;

IRAM_ATTR void onPacketReceived() {
  packetReceivedFlag = true;
}
} // namespace

LoRaLink::LoRaLink()
    : mod(LORA_PIN_CS, LORA_PIN_DIO0, LORA_PIN_RST, RADIOLIB_NC),
      radio(&mod) {}

bool LoRaLink::begin() {
  int state = radio.begin(LORA_FREQUENCY_MHZ, LORA_BANDWIDTH_KHZ, LORA_SPREADING_FACTOR,
                           LORA_CODING_RATE, LORA_SYNC_WORD, LORA_TX_POWER_DBM);
  return state == RADIOLIB_ERR_NONE;
}

bool LoRaLink::send(HeatCallPacket packet) {
  int state = radio.transmit(reinterpret_cast<uint8_t*>(&packet), sizeof(packet));
  return state == RADIOLIB_ERR_NONE;
}

void LoRaLink::startListening() {
  radio.setPacketReceivedAction(onPacketReceived);
  radio.startReceive();
}

bool LoRaLink::poll(HeatCallPacket& packet, float& rssi, float& snr) {
  if (!packetReceivedFlag) {
    return false;
  }
  packetReceivedFlag = false;

  uint8_t buffer[sizeof(HeatCallPacket)];
  int state = radio.readData(buffer, sizeof(buffer));
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }

  memcpy(&packet, buffer, sizeof(packet));
  if (packet.magic != PACKET_MAGIC) {
    return false;
  }

  rssi = radio.getRSSI();
  snr = radio.getSNR();
  return true;
}
