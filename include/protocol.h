#pragma once

#include <stdint.h>

// ---- LoRa radio (SX1276) pin mapping --------------------------------------
// Defaults below match the "TTGO LoRa32 V1 / OLED" board revision
// (PlatformIO board id: ttgo-lora32-v1). CONFIRM against the actual board
// silkscreen/seller listing before relying on this - the V2 / V2.1.6
// revisions use different pins. See PLAN.md.
#define LORA_PIN_SCK 5
#define LORA_PIN_MISO 19
#define LORA_PIN_MOSI 27
#define LORA_PIN_CS 18
#define LORA_PIN_RST 14
#define LORA_PIN_DIO0 26

// ---- Onboard OLED (SSD1306 128x64 over I2C) -------------------------------
#define OLED_PIN_SDA 4
#define OLED_PIN_SCL 15
#define OLED_PIN_RST 16

// ---- Application-specific GPIOs -------------------------------------------
// TX node (Honeywell side): isolated dry-contact input mirroring the
// Honeywell relay box's switch state via a galvanically isolated
// mains-sense relay module (see PLAN.md). Contact closed -> GPIO LOW.
#define APP_PIN_CONTACT_INPUT 13

// RX node (Boiler side): drives the mains-rated relay module wired across
// boiler terminals 1 & 2 (replacing the factory link, see PLAN.md / BAXI
// manual Section 8.8). HIGH = relay energized = call for heat.
#define APP_PIN_RELAY_OUTPUT 25

// ---- LoRa radio parameters -------------------------------------------------
#define LORA_FREQUENCY_MHZ 433.0f
#define LORA_BANDWIDTH_KHZ 125.0f
#define LORA_SPREADING_FACTOR 9
#define LORA_CODING_RATE 7
// Arbitrary private network sync word, must not be 0x34 (reserved for LoRaWAN).
#define LORA_SYNC_WORD 0xA5
#define LORA_TX_POWER_DBM 17

// ---- Protocol timing --------------------------------------------------------
#define HEARTBEAT_INTERVAL_MS 5000UL
#define WATCHDOG_TIMEOUT_MS 18000UL // ~3.6x heartbeat interval
#define CONTACT_DEBOUNCE_MS 75UL

// ---- Wire packet format ------------------------------------------------------
#define PACKET_MAGIC 0x5A

#pragma pack(push, 1)
struct HeatCallPacket {
  uint8_t magic;    // PACKET_MAGIC - reject foreign LoRa traffic on the band
  uint8_t seq;      // incrementing counter, wraps - informational only
  uint8_t state;    // 0 = no call for heat, 1 = call for heat
  uint32_t uptimeMs; // TX node's millis() at send time - informational only
};
#pragma pack(pop)
