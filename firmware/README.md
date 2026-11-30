# ESP32 Weather Station

Shows the current weather for a city on the 0.96" OLED: city name, local time, temperature,
description, humidity, wind, and a small drawn icon (sun / moon / clouds / fog / drizzle /
rain / snow / thunder). Boots on **Haifa**; every button press goes to the next city:
Haifa → Tel Aviv → Jerusalem → Buenos Aires → New York → London → Tokyo → Reykjavik → …

Data comes from [Open-Meteo](https://open-meteo.com/) (free, no API key). Each city is
cached for 10 minutes, so cycling back to a city is instant.

```
┌────────────────────────────┐
│Haifa                  09:15│
│────────────────────────────│
│   \ | /     18 °C          │
│  -  ●  -                   │
│   / | \     Clear sky      │
│             71% 16km/h  1/8│
└────────────────────────────┘
```

## Wiring (same pins as the original Flappy firmware)

| Part | ESP32 pin |
|---|---|
| OLED VCC / GND | 3V3 / GND |
| OLED SDA / SCL | G21 / G22 |
| Push button | G4 ↔ GND (internal pull-up, no resistor) |
| Buzzer + (optional, short click on press) | G23, other leg → GND |

## Setup

1. Copy `weather_station/secrets.example.h` to `weather_station/secrets.h` and put in your
   WiFi name/password. ESP32 only does **2.4 GHz WPA2-Personal**. eduroam won't work, so a
   phone hotspot is the easiest (iPhone: turn on *Maximize Compatibility*).
   `secrets.h` is git-ignored.
2. Change the cities in `weather_station/config.h` if you like (name, latitude, longitude).

## Build / flash

PlatformIO (from this `firmware` folder):

```powershell
pio run                              # compile only
pio run -t upload --upload-port COM3 # flash
pio device monitor -p COM3           # serial log (115200)
```

Arduino IDE: install the *esp32* board package and the libraries **U8g2** and **ArduinoJson**
(v7), open `weather_station/weather_station.ino`, board *ESP32 Dev Module*, port COM3, Upload.

## Demo mode

Hold the button while powering on / pressing RST: cycles through all icons with fake data,
no WiFi needed. Good for checking the OLED and button wiring.

## Troubleshooting

- Image shifted or garbled: the display may be an SH1106. Change the `U8G2_SSD1306_...`
  constructor in `weather_station.ino` to `U8G2_SH1106_128X64_NONAME_F_HW_I2C`.
- "No data: No WiFi": check `secrets.h` and that the network is 2.4 GHz.
- Upload fails with "Failed to connect": hold **BOOT** while the upload starts.

## Restore the original firmware

The original Flappy firmware was backed up to `../dump/flash.bin`:

```powershell
python -m esptool --port COM3 write-flash 0 ..\dump\flash.bin
```
