#pragma once
#include <Arduino.h>

// ---- Wiring: everything on the 3V3/GND header row of the board ----
constexpr uint8_t PIN_SDA = 33;     // OLED SDA  (Wire.begin(33, 32))
constexpr uint8_t PIN_SCL = 32;     // OLED SCL
constexpr uint8_t PIN_BUTTON = 25;  // push button between G25 and GND (internal pull-up)
constexpr uint8_t PIN_BUZZER = 26;  // optional TMB12A03 active buzzer (+, long leg), other leg to GND
// Off: in the current breadboard build the buzzer shares G25 with the button and G26 is tied
// to GND, so driving either HIGH could short the pin. Re-enable after moving the buzzer to G26.
constexpr bool BEEP_ON_PRESS = false;

// ---- Timing ----
constexpr uint32_t REFRESH_MS = 10UL * 60UL * 1000UL;  // re-fetch a city after 10 min
constexpr uint32_t RETRY_MS = 15UL * 1000UL;           // retry after a failed fetch
constexpr uint32_t WIFI_TIMEOUT_MS = 20UL * 1000UL;
constexpr uint32_t DEBOUNCE_MS = 40;

// ---- Cities (first one is shown on boot) ----
struct City {
  const char* name;
  float lat;
  float lon;
};

const City CITIES[] = {
    {"Haifa", 32.7940f, 34.9896f},
    {"Tel Aviv", 32.0853f, 34.7818f},
    {"Jerusalem", 31.7683f, 35.2137f},
    {"Buenos Aires", -34.6037f, -58.3816f},
    {"New York", 40.7128f, -74.0060f},
    {"London", 51.5074f, -0.1278f},
    {"Tokyo", 35.6762f, 139.6503f},
    {"Reykjavik", 64.1466f, -21.9426f},
};
constexpr size_t CITY_COUNT = sizeof(CITIES) / sizeof(CITIES[0]);
