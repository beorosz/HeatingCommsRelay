// RX node firmware - "Boiler side".
//
// Listens for HeatCallPacket updates from the TX node and drives the
// mains-rated relay module wired across boiler terminals 1 & 2 (replacing
// the factory link, per BAXI manual Section 8.8 / PLAN.md). If no valid
// packet has been seen recently the watchdog forces the relay open
// (heat OFF) - the link dropping must never leave the boiler calling for
// heat unattended.
#include <Arduino.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <Wire.h>

#include "LoRaLink.h"
#include "protocol.h"
#include "PushoverNotifier.h"

namespace {

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, OLED_PIN_SCL, OLED_PIN_SDA);
LoRaLink loraLink;
PushoverNotifier pushover;

bool radioOk = false;
bool relayEnergized = false;
unsigned long lastSeenAt = 0; // 0 = never seen a valid packet -> boots in fault state
uint32_t receivedCount = 0;
float lastRssi = 0;
float lastSnr = 0;
unsigned long lastDisplayUpdateAt = 0;
// Matches the initial (lastSeenAt == 0) linkOk value, so booting up never
// itself fires a spurious "link lost" notification - see loop().
bool lastLinkOk = false;

void setRelay(bool energize) {
  if (energize == relayEnergized) {
    return;
  }
  relayEnergized = energize;
  digitalWrite(APP_PIN_RELAY_OUTPUT, energize ? HIGH : LOW);
  Serial.printf("[RX] relay -> %s\n", energize ? "ON (call for heat)" : "OFF");
}

void drawStatus(bool linkOk) {
  display.clearBuffer();
  display.setFont(u8g2_font_5x8_tf);
  display.drawStr(0, 10, "RX - Boiler side");
  display.drawStr(0, 24, radioOk ? "LoRa: OK" : "LoRa: INIT FAILED");
  display.drawStr(0, 38, relayEnergized ? "Relay: ON (heat call)" : "Relay: OFF");

  char linkLine[32];
  snprintf(linkLine, sizeof(linkLine), "Link:%s WiFi:%s", linkOk ? "OK" : "FAULT",
           WiFi.status() == WL_CONNECTED ? "OK" : "--");
  display.drawStr(0, 52, linkLine);

  char line[32];
  snprintf(line, sizeof(line), "RSSI:%.0f SNR:%.0f n:%lu", lastRssi, lastSnr,
            static_cast<unsigned long>(receivedCount));
  display.drawStr(0, 64, line);
  display.sendBuffer();
}

} // namespace

void setup() {
  Serial.begin(115200);

  pinMode(APP_PIN_RELAY_OUTPUT, OUTPUT);
  digitalWrite(APP_PIN_RELAY_OUTPUT, LOW); // fail-safe default: no heat call until a valid packet arrives

  display.begin();

  pushover.begin();

  radioOk = loraLink.begin();
  if (!radioOk) {
    Serial.println("[RX] LoRa radio init FAILED - check wiring/board revision in protocol.h");
  } else {
    loraLink.startListening();
  }

  drawStatus(false);
}

void loop() {
  pushover.poll();

  HeatCallMessage msg;
  float rssi = 0;
  float snr = 0;

  if (loraLink.poll(msg, rssi, snr)) {
    lastSeenAt = millis();
    lastRssi = rssi;
    lastSnr = snr;
    receivedCount++;
    setRelay(msg.state != 0);
    Serial.printf("[RX] state=%d counter=%lu rssi=%.1f snr=%.1f\n", msg.state,
                  static_cast<unsigned long>(msg.counter), rssi, snr);
  }

  bool linkOk = lastSeenAt != 0 && (millis() - lastSeenAt < WATCHDOG_TIMEOUT_MS);
  if (!linkOk) {
    setRelay(false);
  }

  // Notify after the safety-relevant relay decision above - notify() can
  // block for a few seconds on a slow/absent network and must never delay
  // that decision.
  if (linkOk != lastLinkOk) {
    lastLinkOk = linkOk;
    if (linkOk) {
      pushover.notify("Heating relay", "LoRa link established");
    } else {
      pushover.notify("Heating relay", "LoRa link LOST - heat call forced OFF");
    }
  }

  unsigned long now = millis();
  if (now - lastDisplayUpdateAt >= 500) {
    lastDisplayUpdateAt = now;
    drawStatus(linkOk);
  }
}
