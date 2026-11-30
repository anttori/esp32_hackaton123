// Wiring diagnostic: I2C scan on SDA=33/SCL=32, OLED test text, reports input pin changes,
// and beeps a pin on serial command "b<pin>\n".
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, 32, 33);
const uint8_t PINS[] = {2, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27};
bool last[sizeof(PINS)];

void setup() {
  Serial.begin(115200);
  delay(300);
  Wire.begin(33, 32);
  Serial.println("\n=== PIN DIAG ===");
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) Serial.printf("I2C device at 0x%02X\n", a);
  }
  u8g2.begin();
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x14B_tr);
  u8g2.drawStr(0, 14, "PIN DIAG");
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(0, 32, "Press the button");
  u8g2.drawFrame(0, 40, 128, 24);
  u8g2.sendBuffer();
  for (size_t i = 0; i < sizeof(PINS); i++) {
    pinMode(PINS[i], INPUT_PULLUP);
    delay(2);
    last[i] = digitalRead(PINS[i]);
  }
  for (size_t i = 0; i < sizeof(PINS); i++) Serial.printf("G%d=%d ", PINS[i], last[i]);
  Serial.println();
}

void loop() {
  for (size_t i = 0; i < sizeof(PINS); i++) {
    bool v = digitalRead(PINS[i]);
    if (v != last[i]) {
      last[i] = v;
      Serial.printf("[%lu] G%d -> %s\n", millis(), PINS[i], v ? "HIGH" : "LOW");
    }
  }
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.startsWith("b")) {
      int p = cmd.substring(1).toInt();
      Serial.printf("beep G%d\n", p);
      pinMode(p, OUTPUT);
      digitalWrite(p, HIGH);
      delay(400);
      digitalWrite(p, LOW);
      pinMode(p, INPUT_PULLUP);
    }
  }
  delay(5);
}
