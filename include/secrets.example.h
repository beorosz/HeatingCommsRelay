#pragma once

// Template for include/secrets.h, which is gitignored and must not be
// committed. Copy this file to include/secrets.h and replace the key
// below with a freshly generated one:
//
//   openssl rand -hex 16
//
// Paste the 16 byte pairs it prints into the array below (same key on
// both the tx_honeywell and rx_boiler environments - it's a shared
// secret, not a per-node identity). See PLAN.md "Security design" for
// how this key is used (HMAC-SHA256 packet authentication).
#define LORA_PSK { \
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }

// WiFi credentials for the RX (boiler-side) node only - used solely to
// reach the internet for Pushover link-status notifications
// (lib/PushoverNotifier). Not needed on the TX node.
#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// Pushover app/user tokens (from https://pushover.net/apps/build and your
// pushover.net dashboard) for the RX node's LoRa link established/lost
// notifications.
#define PUSHOVER_APP_TOKEN "your-pushover-app-token"
#define PUSHOVER_USER_KEY "your-pushover-user-key"
