// TX node firmware - "Honeywell side".
//
// Reads the isolated dry-contact input that mirrors the Honeywell relay
// box's switching state (closed = call for heat) and transmits it over
// LoRa: once on every state change, and otherwise as a periodic heartbeat
// so the RX node's fail-safe watchdog has something to track. See
// PLAN.md for the full design and the mains-isolation circuit this input
// is wired through.
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "LoRaLink.h"
#include "protocol.h"

namespace {

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, OLED_PIN_RST);
LoRaLink loraLink;

bool radioOk = false;
uint8_t seqCounter = 0;
uint32_t sentCount = 0;
bool lastSentState = false;
unsigned long lastSendAt = 0;

bool readDebouncedContact() {
  static bool lastRaw = false;
  static bool stable = false;
  static unsigned long lastChangeAt = 0;

  // Contact wired to GND with INPUT_PULLUP: closed contact reads LOW,
  // which means the Honeywell relay box is calling for heat.
  bool raw = digitalRead(APP_PIN_CONTACT_INPUT) == LOW;

  if (raw != lastRaw) {
    lastRaw = raw;
    lastChangeAt = millis();
  }
  if (millis() - lastChangeAt >= CONTACT_DEBOUNCE_MS) {
    stable = lastRaw;
  }
  return stable;
}

void drawStatus(bool callForHeat) {
  display.clearBuffer();
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(0, 10, "TX - Honeywell side");
  display.drawStr(0, 24, radioOk ? "LoRa: OK" : "LoRa: INIT FAILED");
  display.drawStr(0, 38, callForHeat ? "Contact: CALL FOR HEAT" : "Contact: idle");

  char line[32];
  snprintf(line, sizeof(line), "Sent: %lu  seq:%u", static_cast<unsigned long>(sentCount), seqCounter);
  display.drawStr(0, 52, line);
  display.sendBuffer();
}

} // namespace

void setup() {
  Serial.begin(115200);

  pinMode(APP_PIN_CONTACT_INPUT, INPUT_PULLUP);

  Wire.begin(OLED_PIN_SDA, OLED_PIN_SCL);
  display.begin();

  radioOk = loraLink.begin();
  if (!radioOk) {
    Serial.println("[TX] LoRa radio init FAILED - check wiring/board revision in protocol.h");
  }

  drawStatus(false);
}

void loop() {
  bool callForHeat = readDebouncedContact();

  unsigned long now = millis();
  bool stateChanged = (callForHeat != lastSentState);
  bool heartbeatDue = (now - lastSendAt >= HEARTBEAT_INTERVAL_MS);

  if (sentCount == 0 || stateChanged || heartbeatDue) {
    HeatCallPacket packet;
    packet.magic = PACKET_MAGIC;
    packet.seq = seqCounter++;
    packet.state = callForHeat ? 1 : 0;
    packet.uptimeMs = now;

    bool ok = loraLink.send(packet);
    Serial.printf("[TX] state=%d seq=%u sent=%s\n", packet.state, packet.seq, ok ? "ok" : "FAILED");

    lastSentState = callForHeat;
    lastSendAt = now;
    sentCount++;

    drawStatus(callForHeat);
  }
}
