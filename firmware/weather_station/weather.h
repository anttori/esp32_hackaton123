#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

enum class Sky : uint8_t { Clear, PartlyCloudy, Cloudy, Fog, Drizzle, Rain, Snow, Thunder };

struct Weather {
  bool valid = false;
  float tempC = 0;
  int humidity = 0;
  float windKmh = 0;
  int code = -1;  // WMO weather code
  bool isDay = true;
  long utcOffset = 0;      // seconds, used for the city's local clock
  char apiTime[6] = "";    // "HH:MM" of the measurement (fallback if NTP not synced)
  uint32_t fetchedAt = 0;  // millis() of last attempt
};

// WMO weather interpretation codes: https://open-meteo.com/en/docs
inline Sky skyFromCode(int c) {
  if (c <= 1) return Sky::Clear;
  if (c == 2) return Sky::PartlyCloudy;
  if (c == 3) return Sky::Cloudy;
  if (c == 45 || c == 48) return Sky::Fog;
  if (c >= 51 && c <= 57) return Sky::Drizzle;
  if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) return Sky::Rain;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return Sky::Snow;
  if (c >= 95) return Sky::Thunder;
  return Sky::Cloudy;
}

// Kept to <= 13 chars so it fits next to the icon.
inline const char* describe(int c) {
  switch (c) {
    case 0: return "Clear sky";
    case 1: return "Mainly clear";
    case 2: return "Partly cloudy";
    case 3: return "Overcast";
    case 45: case 48: return "Fog";
    case 51: case 53: case 55: return "Drizzle";
    case 56: case 57: return "Frz. drizzle";
    case 61: return "Light rain";
    case 63: return "Rain";
    case 65: return "Heavy rain";
    case 66: case 67: return "Freezing rain";
    case 71: return "Light snow";
    case 73: return "Snow";
    case 75: return "Heavy snow";
    case 77: return "Snow grains";
    case 80: case 81: return "Showers";
    case 82: return "Heavy showers";
    case 85: case 86: return "Snow showers";
    case 95: return "Thunderstorm";
    case 96: case 99: return "Storm + hail";
    default: return "Unknown";
  }
}

inline bool fetchWeather(float lat, float lon, Weather& out, String& err) {
  out.fetchedAt = millis();
  if (WiFi.status() != WL_CONNECTED) {
    err = "No WiFi";
    return false;
  }

  char url[256];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day"
           "&timezone=auto",
           lat, lon);

  WiFiClientSecure client;
  client.setInsecure();  // public, non-sensitive data; skips CA bundle management
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  if (!http.begin(client, url)) {
    err = "HTTP begin failed";
    return false;
  }
  int status = http.GET();
  if (status != HTTP_CODE_OK) {
    err = status < 0 ? HTTPClient::errorToString(status) : String("HTTP ") + status;
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();

  JsonDocument doc;
  DeserializationError jerr = deserializeJson(doc, body);
  if (jerr) {
    err = String("JSON: ") + jerr.c_str();
    return false;
  }
  JsonObject cur = doc["current"];
  if (cur.isNull()) {
    err = "No 'current' in reply";
    return false;
  }

  out.tempC = cur["temperature_2m"] | 0.0f;
  out.humidity = cur["relative_humidity_2m"] | 0;
  out.windKmh = cur["wind_speed_10m"] | 0.0f;
  out.code = cur["weather_code"] | -1;
  out.isDay = (cur["is_day"] | 1) == 1;
  out.utcOffset = doc["utc_offset_seconds"] | 0L;
  const char* t = cur["time"] | "";  // "2026-11-30T09:15"
  if (strlen(t) >= 16) {
    memcpy(out.apiTime, t + 11, 5);
    out.apiTime[5] = '\0';
  }
  out.valid = true;
  return true;
}
