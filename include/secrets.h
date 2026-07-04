#pragma once

// Pre-shared AES-128 key for the TX<->RX LoRa link (PLAN.md "Security
// design"). Gitignored - never commit this file. Generated locally with
// `openssl rand -hex 16`. Flash the SAME key to both the tx_honeywell and
// rx_boiler environments; regenerate and reflash both if it ever leaks.
#define LORA_PSK_AES128 { \
  0xfc, 0x43, 0x0b, 0x09, 0x91, 0xa8, 0xe0, 0x30, \
  0xd7, 0x85, 0xee, 0xcb, 0x4c, 0x9f, 0x98, 0xba }
