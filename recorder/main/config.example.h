// Copy this file to config.h and fill it in. config.h holds passwords, so git ignores it.
#pragma once

#define WIFI_NAME     "your wifi"          // 2.4 GHz only: this chip can't join a 5 GHz network
#define WIFI_PASSWORD "your wifi password"

#define NOTES_URL "https://flare-log.YOUR-NAME.workers.dev/api/notes"
#define DEVICE    "Kitchen"                // must be listed in DEVICES in the app's wrangler.jsonc

// Sent with every note to prove who this is. For Cloudflare Access, these are the two halves of a service token.
#define KEY_HEADERS \
  { "CF-Access-Client-Id",     "xxxx.access" }, \
  { "CF-Access-Client-Secret", "xxxx" },

// The home time zone, clock changes included. UK shown. US Eastern is "EST5EDT,M3.2.0,M11.1.0".
#define TIME_ZONE "GMT0BST,M3.5.0/1,M10.5.0"

#define MIC_GAIN_DB   30   // raise it if notes are too quiet, lower it if they crackle
#define SCREEN_BRIGHT 60   // percent, while in use
#define SCREEN_DIM    3    // percent, after 15 seconds without a press; 0 is off
#define LIGHTS        12   // brightness of the ring, 0 to 255; low, because it's 3 am
