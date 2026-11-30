// ESP32 Weather Station
// Shows current weather + an icon for a list of cities on a 128x64 SSD1306 OLED.
// Starts with Haifa; each button press moves to the next city.
// Hold the button while powering on for an offline icon demo (no WiFi needed).

#include <Arduino.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <Wire.h>
#include <time.h>

#include "config.h"
#include "icons.h"
#include "weather.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy secrets.example.h to secrets.h and put your WiFi name/password in it."
#endif

// 0.96" I2C OLED. If the image is shifted/garbled, it may be an SH1106:
// use U8G2_SH1106_128X64_NONAME_F_HW_I2C instead.
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
WiFiMulti wifiMulti;

struct Network {
  const char* ssid;
  const char* pass;
};
const Network NETWORKS[] = WIFI_NETWORKS;

Weather cache[CITY_COUNT];
String lastError[CITY_COUNT];
size_t cityIdx = 0;

bool demoMode = false;
size_t demoIdx = 0;
const int DEMO_CODES[] = {0, 0, 2, 2, 3, 45, 53, 63, 73, 95};
const bool DEMO_DAY[] = {true, false, true, false, true, true, true, true, true, true};
constexpr size_t DEMO_COUNT = sizeof(DEMO_CODES) / sizeof(DEMO_CODES[0]);

// ---------- helpers ----------

void beep(uint16_t ms) {
  if (!BEEP_ON_PRESS) return;
  digitalWrite(PIN_BUZZER, HIGH);
  delay(ms);
  digitalWrite(PIN_BUZZER, LOW);
}

bool buttonPressed() {
  static bool stable = HIGH, lastRead = HIGH;
  static uint32_t changedAt = 0;
  bool r = digitalRead(PIN_BUTTON);
  if (r != lastRead) {
    lastRead = r;
    changedAt = millis();
  }
  if (millis() - changedAt > DEBOUNCE_MS && r != stable) {
    stable = r;
    return stable == LOW;
  }
  return false;
}

// Local "HH:MM" for a city: NTP time + city UTC offset, else the API measurement time.
void localClock(const Weather& w, char* buf, size_t n) {
  time_t now = time(nullptr);
  if (now > 1700000000) {
    time_t local = now + w.utcOffset;
    struct tm t;
    gmtime_r(&local, &t);
    snprintf(buf, n, "%02d:%02d", t.tm_hour, t.tm_min);
  } else {
    snprintf(buf, n, "%s", w.apiTime);
  }
}

// ---------- screens ----------

void drawHeader(const char* title, const char* right) {
  u8g2.setFont(u8g2_font_7x14B_tr);
  u8g2.drawStr(0, 11, title);
  if (right && *right) {
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(128 - u8g2.getStrWidth(right), 10, right);
  }
  u8g2.drawHLine(0, 14, 128);
}

void drawMessage(const char* title, const char* line1, const char* line2 = "") {
  u8g2.clearBuffer();
  drawHeader(title, "");
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(0, 32, line1);
  u8g2.drawStr(0, 46, line2);
  u8g2.sendBuffer();
}

void drawWeather(const char* name, const Weather& w, size_t idx, size_t count) {
  char clock[6];
  localClock(w, clock, sizeof(clock));

  u8g2.clearBuffer();
  drawHeader(name, clock);

  icons::draw(u8g2, skyFromCode(w.code), w.isDay, 22, 40);

  char buf[24];
  snprintf(buf, sizeof(buf), "%ld", lroundf(w.tempC));
  u8g2.setFont(u8g2_font_logisoso22_tn);
  int tw = u8g2.drawStr(48, 40, buf);
  u8g2.drawCircle(48 + tw + 4, 21, 2);
  u8g2.setFont(u8g2_font_7x14B_tr);
  u8g2.drawStr(48 + tw + 8, 31, "C");

  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(48, 52, describe(w.code));

  u8g2.setFont(u8g2_font_5x7_tr);
  snprintf(buf, sizeof(buf), "%d%% %ldkm/h", w.humidity, lroundf(w.windKmh));
  u8g2.drawStr(48, 63, buf);
  snprintf(buf, sizeof(buf), "%u/%u", (unsigned)(idx + 1), (unsigned)count);
  u8g2.drawStr(128 - u8g2.getStrWidth(buf), 63, buf);

  u8g2.sendBuffer();
}

void showDemo() {
  Weather w;
  w.valid = true;
  w.code = DEMO_CODES[demoIdx];
  w.isDay = DEMO_DAY[demoIdx];
  w.tempC = 22 - (int)demoIdx * 3;
  w.humidity = 40 + demoIdx * 5;
  w.windKmh = 5 + demoIdx * 2;
  strcpy(w.apiTime, w.isDay ? "12:00" : "23:00");
  drawWeather("Demo", w, demoIdx, DEMO_COUNT);
}

// ---------- logic ----------

bool connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  drawMessage("WiFi", "Connecting...", NETWORKS[0].ssid);
  uint32_t start = millis();
  while (millis() - start < WIFI_TIMEOUT_MS) {
    if (wifiMulti.run(5000) == WL_CONNECTED) {
      Serial.printf("WiFi connected: %s  IP %s\n", WiFi.SSID().c_str(),
                    WiFi.localIP().toString().c_str());
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      return true;
    }
  }
  Serial.println("WiFi connect failed");
  return false;
}

void refreshCity(size_t i, bool showLoading) {
  if (showLoading && !cache[i].valid) drawMessage(CITIES[i].name, "Loading weather...");
  if (WiFi.status() != WL_CONNECTED) connectWifi();
  String err;
  Weather w = cache[i];
  if (fetchWeather(CITIES[i].lat, CITIES[i].lon, w, err)) {
    lastError[i] = "";
    Serial.printf("%s: %.1fC code=%d %s\n", CITIES[i].name, w.tempC, w.code, describe(w.code));
  } else {
    lastError[i] = err;
    Serial.printf("%s: fetch failed: %s\n", CITIES[i].name, err.c_str());
  }
  cache[i] = w;  // keeps old data if the refresh failed, but updates fetchedAt
}

void render() {
  if (demoMode) {
    showDemo();
    return;
  }
  const Weather& w = cache[cityIdx];
  if (w.valid) {
    drawWeather(CITIES[cityIdx].name, w, cityIdx, CITY_COUNT);
  } else {
    drawMessage(CITIES[cityIdx].name, "No data:",
                lastError[cityIdx].length() ? lastError[cityIdx].c_str() : "...");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  if (BEEP_ON_PRESS) {
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);
  }

  Wire.begin(PIN_SDA, PIN_SCL);
  u8g2.begin();
  delay(50);

  demoMode = digitalRead(PIN_BUTTON) == LOW;
  if (demoMode) {
    Serial.println("Demo mode (button held at boot)");
    while (digitalRead(PIN_BUTTON) == LOW) delay(10);
    render();
    return;
  }

  WiFi.mode(WIFI_STA);
  for (const Network& n : NETWORKS) wifiMulti.addAP(n.ssid, n.pass);
  if (!connectWifi()) drawMessage("WiFi", "Connection failed", "Check secrets.h");

  refreshCity(cityIdx, true);
  render();
}

void loop() {
  static uint32_t lastDraw = 0;

  if (buttonPressed()) {
    beep(20);
    if (demoMode) {
      demoIdx = (demoIdx + 1) % DEMO_COUNT;
    } else {
      cityIdx = (cityIdx + 1) % CITY_COUNT;
      const Weather& w = cache[cityIdx];
      if (!w.valid || millis() - w.fetchedAt > REFRESH_MS) {
        if (w.valid) render();  // show stale data while refreshing; else "Loading..."
        refreshCity(cityIdx, true);
      }
    }
    render();
    lastDraw = millis();
  }

  if (!demoMode) {
    const Weather& w = cache[cityIdx];
    uint32_t age = millis() - w.fetchedAt;
    if ((w.valid && age > REFRESH_MS) || (!w.valid && age > RETRY_MS)) {
      refreshCity(cityIdx, false);
      render();
      lastDraw = millis();
    }
    if (millis() - lastDraw > 1000) {  // keep the clock ticking
      render();
      lastDraw = millis();
    }
  }
  delay(5);
}
