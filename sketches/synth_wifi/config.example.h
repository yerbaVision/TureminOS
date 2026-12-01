// Board's own WiFi access point. Copy this file to config.h and set a password.
// config.h is git-ignored. WPA2 needs at least 8 characters.
#pragma once

#define AP_SSID "Turemin"
#define AP_PASSWORD "change-me-please"
// Password for firmware updates over WiFi (ArduinoOTA)
#define OTA_PASSWORD "change-me-too"
#define HOSTNAME "turemin"  // -> http://turemin.local
