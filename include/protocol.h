#pragma once

#include <stdint.h>

// ---- LoRa radio (SX1276) pin mapping --------------------------------------
// Confirmed hardware: LilyGo/TTGO LoRa32 T3 v1.6.1, which matches
// PlatformIO's "ttgo-lora32-v21" board (variant ttgo-lora32-v21new,
// "TTGO LoRa32-OLED v2.1.6"). Its LORA_RST differs from the older V1
// revision (GPIO23 here vs GPIO14 on V1) - see PLAN.md.
#define LORA_PIN_SCK 5
#define LORA_PIN_MISO 19
#define LORA_PIN_MOSI 27
#define LORA_PIN_CS 18
#define LORA_PIN_RST 23
#define LORA_PIN_DIO0 26

// ---- Onboard OLED (SSD1306 128x64 over I2C) -------------------------------
#define OLED_PIN_SDA 21
#define OLED_PIN_SCL 22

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

// ---- RX node: WiFi/Pushover link-status notifications ----------------------
// Best-effort diagnostics only, see PushoverNotifier.h - must never gate the
// relay watchdog's fail-safe behavior. WIFI_SSID/PASSWORD and the Pushover
// app/user tokens are secrets, see include/secrets.h.
#define WIFI_RETRY_INTERVAL_MS 30000UL
#define PUSHOVER_HTTP_TIMEOUT_MS 5000UL
#define PUSHOVER_API_URL "https://api.pushover.net/1/messages.json"

// ---- Wire packet format ------------------------------------------------------
// See PLAN.md "Security design": every packet is authenticated (not
// encrypted - the payload isn't sensitive) with a truncated HMAC-SHA256
// keyed by the pre-shared LORA_PSK (include/secrets.h), so a third party
// on the same 433MHz band can't forge a call-for-heat packet without the
// key. sessionId (random per TX boot) + counter (monotonic within that
// session) reject replays of a captured packet.
#define PACKET_MAGIC 0x5A
#define PACKET_MAC_LEN 8 // truncated HMAC-SHA256 tag; 64 bits is already >> forgeable

#pragma pack(push, 1)
struct HeatCallPacket {
  uint8_t magic;      // PACKET_MAGIC - cheap first filter for foreign LoRa traffic
  uint32_t sessionId; // random, chosen once per TX boot - see PLAN.md
  uint32_t counter;   // monotonic within a session - anti-replay + informational
  uint8_t state;      // 0 = no call for heat, 1 = call for heat
  uint32_t uptimeMs;  // TX node's millis() at send time - informational only
  uint8_t mac[PACKET_MAC_LEN]; // HMAC-SHA256(LORA_PSK, everything above), truncated
};
#pragma pack(pop)
