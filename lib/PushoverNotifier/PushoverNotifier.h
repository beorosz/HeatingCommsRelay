#pragma once

// Best-effort Pushover push notifier for the RX (boiler-side) node's LoRa
// link status. Owns the WiFi station connection.
//
// This is diagnostics, not safety: the relay watchdog in rx_main.cpp must
// force the relay OFF on link loss regardless of whether WiFi is up or a
// notification actually sends. Callers must apply the safety-relevant
// relay change *before* calling notify() - notify()/poll() may block for
// up to PUSHOVER_HTTP_TIMEOUT_MS (protocol.h) on a slow/absent network,
// and must never gate that decision.
//
// TLS note: verifies the server against a pinned root CA
// (pushover_root_ca.h) rather than WiFiClientSecure::setInsecure() -
// the request body carries PUSHOVER_APP_TOKEN/PUSHOVER_USER_KEY
// (secrets.h), and setInsecure() would encrypt the link without ever
// checking it's actually talking to Pushover, letting a MITM read them.
class PushoverNotifier {
public:
  // Starts an async WiFi station connection. Non-blocking.
  void begin();

  // Call once per loop() iteration to (re)attempt WiFi connection as
  // needed. Non-blocking (WiFi.begin() itself is async on ESP32).
  void poll();

  // Sends a Pushover message if WiFi is currently connected; otherwise
  // logs and silently drops it. No queueing/retry - a dropped
  // link-status notification is superseded by the next transition
  // anyway. May block briefly (bounded by PUSHOVER_HTTP_TIMEOUT_MS).
  void notify(const char* title, const char* message);

private:
  unsigned long lastConnectAttemptAt = 0;
  bool wifiWasConnected = false;
};
