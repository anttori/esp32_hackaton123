#pragma once
// Copy this file to secrets.h (same folder) and fill in your networks.
// secrets.h is git-ignored. ESP32 supports 2.4 GHz WPA2-Personal only (no eduroam).
// The strongest known network in range is used; add as many as you like.

#define WIFI_NETWORKS \
  { {"MyPhoneHotspot", "hotspot-password"}, {"Hackathon-WiFi", "wifi-password"} }
