#include "PushoverNotifier.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "protocol.h"
#include "secrets.h"
#include "pushover_root_ca.h"

namespace {

String urlEncode(const char* input) {
  String encoded;
  char buf[4];
  for (const char* p = input; *p; ++p) {
    char c = *p;
    if (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == '~') {
      encoded += c;
    } else if (c == ' ') {
      encoded += '+';
    } else {
      snprintf(buf, sizeof(buf), "%%%02X", static_cast<unsigned char>(c));
      encoded += buf;
    }
  }
  return encoded;
}

} // namespace

void PushoverNotifier::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastConnectAttemptAt = millis();
}

void PushoverNotifier::poll() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      Serial.printf("[Pushover] WiFi connected, IP=%s RSSI=%ld\n",
                     WiFi.localIP().toString().c_str(), static_cast<long>(WiFi.RSSI()));
    }
    return;
  }
  wifiWasConnected = false;
  unsigned long now = millis();
  if (now - lastConnectAttemptAt < WIFI_RETRY_INTERVAL_MS) {
    return;
  }
  lastConnectAttemptAt = now;
  Serial.printf("[Pushover] WiFi not connected (status=%d), retrying...\n", WiFi.status());
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void PushoverNotifier::notify(const char* title, const char* message) {
  Serial.printf("[Pushover] notify() called: \"%s\" - \"%s\" (WiFi status=%d)\n", title, message,
                WiFi.status());

  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("[Pushover] skipped (WiFi down): %s - %s\n", title, message);
    return;
  }

  WiFiClientSecure client;
  client.setCACert(PUSHOVER_ROOT_CA_PEM); // see pushover_root_ca.h
  client.setTimeout(PUSHOVER_HTTP_TIMEOUT_MS);

  HTTPClient http;
  http.setTimeout(PUSHOVER_HTTP_TIMEOUT_MS);
  if (!http.begin(client, PUSHOVER_API_URL)) {
    Serial.println("[Pushover] http.begin() failed");
    return;
  }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String body = "token=" + urlEncode(PUSHOVER_APP_TOKEN) +
                "&user=" + urlEncode(PUSHOVER_USER_KEY) +
                "&title=" + urlEncode(title) +
                "&message=" + urlEncode(message) +
                "&priority=0"; // normal priority - pops up as a heads-up notification on Android

  Serial.printf("[Pushover] POST %s (body length=%u)\n", PUSHOVER_API_URL, body.length());
  unsigned long sendStartedAt = millis();
  int status = http.POST(body);
  unsigned long elapsedMs = millis() - sendStartedAt;

  if (status > 0) {
    Serial.printf("[Pushover] response HTTP %d in %lums", status, elapsedMs);
    if (status != 200) {
      Serial.printf(": %s\n", http.getString().c_str());
    } else {
      Serial.println(" - sent OK");
    }
  } else {
    // Negative values are HTTPClient/connection-level errors (TLS handshake,
    // DNS, timeout, connection refused), not HTTP status codes - getString()
    // is not meaningful here, use errorToString() instead.
    Serial.printf("[Pushover] send failed after %lums: %s (%d)\n", elapsedMs,
                  HTTPClient::errorToString(status).c_str(), status);
  }
  http.end();
}
