#pragma once
#include <U8g2lib.h>

#include "weather.h"

// Weather icons drawn with primitives. All fit in a ~40x44 box around (cx, cy).

namespace icons {

inline void sun(U8G2& g, int cx, int cy, int r) {
  g.drawDisc(cx, cy, r);
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4;
    g.drawLine(cx + cosf(a) * (r + 3), cy + sinf(a) * (r + 3),
               cx + cosf(a) * (r + 7), cy + sinf(a) * (r + 7));
  }
}

inline void moon(U8G2& g, int cx, int cy, int r) {
  g.drawDisc(cx, cy, r);
  g.setDrawColor(0);
  g.drawDisc(cx + r / 2 + 2, cy - r / 3, r);
  g.setDrawColor(1);
}

inline void cloudShape(U8G2& g, int cx, int cy, int grow) {
  g.drawDisc(cx - 9, cy + 2, 6 + grow);
  g.drawDisc(cx + 1, cy - 3, 9 + grow);
  g.drawDisc(cx + 10, cy + 2, 6 + grow);
  g.drawBox(cx - 9, cy + 2, 20, 7 + grow);
}

// Cloud with a black outline so it stands out over whatever is behind it.
inline void cloud(U8G2& g, int cx, int cy) {
  g.setDrawColor(0);
  cloudShape(g, cx, cy, 2);
  g.setDrawColor(1);
  cloudShape(g, cx, cy, 0);
}

inline void flake(U8G2& g, int x, int y) {
  g.drawLine(x - 2, y, x + 2, y);
  g.drawLine(x, y - 2, x, y + 2);
  g.drawLine(x - 1, y - 1, x + 1, y + 1);
  g.drawLine(x - 1, y + 1, x + 1, y - 1);
}

inline void draw(U8G2& g, Sky sky, bool isDay, int cx, int cy) {
  switch (sky) {
    case Sky::Clear:
      if (isDay) {
        sun(g, cx, cy, 9);
      } else {
        moon(g, cx, cy, 12);
        g.drawPixel(cx + 12, cy - 12);
        g.drawPixel(cx + 15, cy + 4);
        g.drawPixel(cx - 14, cy - 14);
      }
      break;
    case Sky::PartlyCloudy:
      if (isDay) sun(g, cx - 6, cy - 8, 6);
      else moon(g, cx - 6, cy - 9, 8);
      cloud(g, cx + 3, cy + 5);
      break;
    case Sky::Cloudy:
      cloud(g, cx + 5, cy - 6);
      cloud(g, cx - 3, cy + 5);
      break;
    case Sky::Fog:
      for (int i = 0; i < 5; i++) {
        int x0 = cx - 16 + (i % 2) * 4;
        g.drawHLine(x0, cy - 10 + i * 5, 28);
        g.drawHLine(x0, cy - 9 + i * 5, 28);
      }
      break;
    case Sky::Drizzle:
      cloud(g, cx, cy - 6);
      for (int i = 0; i < 4; i++) {
        g.drawBox(cx - 10 + i * 7, cy + 6 + (i % 2) * 3, 2, 2);
        g.drawBox(cx - 7 + i * 7, cy + 12 - (i % 2) * 3, 2, 2);
      }
      break;
    case Sky::Rain:
      cloud(g, cx, cy - 6);
      for (int i = 0; i < 4; i++) {
        int x = cx - 9 + i * 7;
        g.drawLine(x, cy + 6, x - 3, cy + 13);
        g.drawLine(x + 1, cy + 6, x - 2, cy + 13);
      }
      break;
    case Sky::Snow:
      cloud(g, cx, cy - 6);
      flake(g, cx - 10, cy + 8);
      flake(g, cx, cy + 12);
      flake(g, cx + 10, cy + 8);
      flake(g, cx - 5, cy + 16);
      flake(g, cx + 6, cy + 17);
      break;
    case Sky::Thunder:
      cloud(g, cx, cy - 8);
      g.drawTriangle(cx + 3, cy + 1, cx - 5, cy + 11, cx + 1, cy + 11);
      g.drawTriangle(cx - 1, cy + 9, cx + 5, cy + 9, cx - 4, cy + 20);
      break;
  }
}

}  // namespace icons
