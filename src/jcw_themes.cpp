// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Production motorsport themes for MINI F56 JCW EntryNav2 (1280x480 RGBA8888, C++98, zero external libs):
//   Theme 1: BMW M4 GT4 (Bosch DDU — 4+4 vertical LED stacks, 14 top shift LEDs, 0px dark-slate cells, red alarm banner)
//   Theme 2: F1 PCU-8D  (McLaren Applied — 15 5-5-5 shift LEDs, 3+3 wing LEDs, 1px white shared grid, edge pedal pillars)
//   Theme 3: WRC Rally1 (STAGE MODE — 12 chunky shift blocks, 3px unbroken white grid, 184px green->red flip gear)
// All motorsport layouts strictly stay within MINI F56 verified safe viewport x=46..1234, y=4..476.
// Battery slot v[42] carries real EntryNav2 CDS sensors.battery SOC (0..100%).
#include "jcw_draw.hpp"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#ifndef GAUGE_PLUGIN_DIR
#ifdef GAUGE_ENTRYNAV2
#define GAUGE_PLUGIN_DIR "/opt/hmi/data/ro/Plugins/GaugeApp"
#else
#define GAUGE_PLUGIN_DIR "/opt/hmi/ID5/data/ro/Plugins/GaugeApp"
#endif
#endif

namespace jcw {
namespace {
typedef unsigned char Byte;
typedef unsigned Color;

const int W = 1280, H = 480;

double lo(double a, double b) { return a < b ? a : b; }
double hi(double a, double b) { return a > b ? a : b; }
double sat(double x) { return hi(0.0, lo(1.0, x)); }
bool valid(const View &v, int i) { return v.ok[i] && v.v[i] > -1e12 && v.v[i] < 1e12; }

Color mix(Color a, Color b, double f) {
  unsigned out = 0; f = sat(f);
  for (int n = 0; n <= 16; n += 8) {
    int x = (a >> n) & 255, y = (b >> n) & 255;
    out |= unsigned(x + (y - x) * f + 0.5) << n;
  }
  return out;
}

struct Glyph { unsigned code; int n, w, h, x, y, adv, start; };
const Glyph *findGlyph(unsigned code, int n);
int glyphMask(const Glyph &g, int x, int y);

unsigned decodeUtf8(const char *&p) {
  unsigned c = (Byte)*p++;
  if (c < 128) return c;
  int n = c >= 240 ? 3 : c >= 224 ? 2 : 1;
  c &= (1 << (6 - n)) - 1;
  while (n-- && (*p & 0xc0) == 0x80) c = (c << 6) | ((Byte)*p++ & 63);
  return c;
}

struct Canvas {
  Byte *rgb;
  explicit Canvas(Byte *buf) : rgb(buf) {}

  void pix(int x, int y, Color c, int a) {
    if (a <= 0 || x < 0 || x >= W || y < 0 || y >= H) return;
    if (a > 255) a = 255;
    Byte *p = rgb + 4 * (y * W + x);
    if (a >= 255 || p[3] == 0) {
      p[0] = (Byte)((c >> 16) & 255); p[1] = (Byte)((c >> 8) & 255); p[2] = (Byte)(c & 255); p[3] = (Byte)a;
      return;
    }
    int sa = a, da = p[3], inv = 255 - sa, outA = sa + (da * inv + 127) / 255;
    if (outA <= 0) return;
    for (int j = 0; j < 3; ++j) {
      int sc = (c >> (16 - 8 * j)) & 255;
      p[j] = (Byte)((sc * sa * 255 + p[j] * da * inv) / (outA * 255));
    }
    p[3] = (Byte)outA;
  }

  void fillRect(int x0, int y0, int w, int h, Color c, int a = 255) {
    int x1 = x0 + w, y1 = y0 + h;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > W) x1 = W; if (y1 > H) y1 = H;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) pix(x, y, c, a);
  }

  void rectOutline(int x, int y, int w, int h, Color c, int t = 1) {
    fillRect(x, y, w, t, c); fillRect(x, y + h - t, w, t, c);
    fillRect(x, y, t, h, c); fillRect(x + w - t, y, t, h, c);
  }

  void dot(double cx, double cy, double r, Color c, int a = 255) {
    for (int y = (int)hi(0, floor(cy - r - 1)); y <= (int)lo(H - 1, ceil(cy + r + 1)); ++y)
      for (int x = (int)hi(0, floor(cx - r - 1)); x <= (int)lo(W - 1, ceil(cx + r + 1)); ++x) {
        double dx = x + 0.5 - cx, dy = y + 0.5 - cy;
        double cov = sat(r + 0.5 - sqrt(dx * dx + dy * dy));
        if (cov > 0.0) pix(x, y, c, (int)(a * cov));
      }
  }

  void ledRound(double cx, double cy, double r, Color col, bool lit) {
    dot(cx, cy, r + 2.4, 0x2c3440, 235);
    dot(cx, cy, r + 1.1, 0x05070a, 255);
    if (lit) {
      const double gR = r + 5.8;
      for (int y = (int)hi(0, floor(cy - gR)); y <= (int)lo(H - 1, ceil(cy + gR)); ++y)
        for (int x = (int)hi(0, floor(cx - gR)); x <= (int)lo(W - 1, ceil(cx + gR)); ++x) {
          double dx = x + 0.5 - cx, dy = y + 0.5 - cy, d = sqrt(dx * dx + dy * dy);
          if (d <= r || d > gR) continue;
          double t = sat(1.0 - (d - r) / 5.8);
          pix(x, y, col, (int)(110.0 * t * t));
        }
      dot(cx, cy, r, col, 255);
      dot(cx - r * 0.2, cy - r * 0.2, r * 0.4, mix(col, 0xffffff, 0.72), 235);
    } else {
      dot(cx, cy, r, 0x181d25, 255);
      dot(cx - r * 0.22, cy - r * 0.22, r * 0.3, 0x28303b, 140);
    }
  }

  void ringArc(double cx, double cy, double r, double a0Deg, double a1Deg, Color c, double thick, int alpha = 255) {
    const double rad = 3.141592653589793 / 180.0;
    double step = 0.45 / hi(1.0, r / 80.0);
    if (a1Deg < a0Deg) { double t = a0Deg; a0Deg = a1Deg; a1Deg = t; }
    for (double a = a0Deg; a <= a1Deg; a += step)
      dot(cx + r * cos(a * rad), cy + r * sin(a * rad), thick * 0.5, c, alpha);
  }

  void thickLine(double x0, double y0, double x1, double y1, Color c, double w, int a = 255) {
    double dx = x1 - x0, dy = y1 - y0, len = sqrt(dx * dx + dy * dy);
    int steps = (int)hi(1.0, ceil(len * 1.5));
    for (int i = 0; i <= steps; ++i) {
      double t = i / (double)steps;
      dot(x0 + dx * t, y0 + dy * t, w * 0.5, c, a);
    }
  }

  int measureText(const char *s, int n) {
    int len = 0;
    for (const char *p = s; *p;) {
      const Glyph *g = findGlyph(decodeUtf8(p), n);
      if (g) len += g->adv;
    }
    return len;
  }

  void text(double x, double y, const char *s, int n, Color c = 0xffffff, int align = 0) {
    int len = measureText(s, n);
    int pen = align == 0 ? -len / 2 : (align > 0 ? -len : 0);
    while (*s) {
      const Glyph *g = findGlyph(decodeUtf8(s), n);
      if (!g) continue;
      int left = pen + g->x, topG = g->y;
      pen += g->adv;
      for (int j = 0; j < g->h; ++j)
        for (int i = 0; i < g->w; ++i) {
          int m = glyphMask(*g, i, j);
          if (m > 0) pix((int)(x + 0.5) + left + i, (int)(y + 0.5) + topG + j, c, m);
        }
    }
  }

  void dduCell(int x, int y, int w, int h, const char *enTitle, const char *cnUnit,
               Color bodyFill = 0x151920, Color headFill = 0x252c36, Color headTxt = 0xffffff) {
    fillRect(x, y, w, h, bodyFill, 255);
    fillRect(x, y, w, 24, headFill, 255);
    rectOutline(x, y, w, h, 0x2f3846, 1);
    if (enTitle && *enTitle) text(x + 8, y + 12, enTitle, 13, headTxt, -1);
    if (cnUnit && *cnUnit)   text(x + w - 8, y + 12, cnUnit, 15, headTxt == 0x000000 ? 0x000000 : 0xa5b1bf, 1);
  }
};

struct Num {
  char s[48];
  Num(const View &v, int i, int prec, const char *unit = "") {
    if (valid(v, i)) {
      double x = v.v[i];
      double eps = 0.5;
      for (int k = 0; k < prec; ++k) eps *= 0.1;
      if (x < 0.0 && -x < eps) x = 0.0;
      snprintf(s, sizeof s, "%.*f%s", prec, x, unit);
    } else strcpy(s, "—");
  }
};

struct EngineNum {
  char s[48];
  EngineNum(const View &v, EngineSignal signal, int prec, double multiplier = 1.0) {
    if (v.engineOk[signal]) snprintf(s, sizeof s, "%.*f", prec, v.engine[signal] * multiplier);
    else strcpy(s, "--");
  }
};

int engineCode(const View &v) {
  return (valid(v, 43) && v.v[43] >= 0.0 && v.v[43] <= 20.0) ? (int)(v.v[43] + 0.5) : -1;
}
double clampedSteer(const View &v) {
  return valid(v, 38) ? hi(-9999.0, lo(9999.0, v.v[38])) : 0.0;
}

void fmtDuration(const View &v, char *out, size_t n) {
  if (!valid(v, 27) || !(v.v[27] >= 0.0 && v.v[27] < 1e8)) { snprintf(out, n, "—"); return; }
  int mins = (int)(v.v[27] + 0.5);
  snprintf(out, n, "%d:%02d", mins / 60, mins % 60);
}



int screenToPage(int screen) {
  if (screen == 21 || screen == 5) return 4;
  if (screen == 15 || screen == 2) return 1;
  if (screen == 16 || screen == 3) return 2;
  if (screen == 17 || screen == 4) return 3;
  return 0;
}

// =====================================================================================================================
// THEME 1: BMW M4 GT4 (Bosch DDU) — 0px dark-slate cells, 4+4 vertical LEDs, 14 top shift LEDs, bottom red alarm banner
// =====================================================================================================================
namespace gt4 {
const Color cellBg    = 0x151920;
const Color hdrBg     = 0x252c36;
const Color white     = 0xffffff;
const Color dimLabel  = 0xa5b1bf;
const Color mutedText = 0x778494;
const Color green     = 0x18e060;
const Color neonYel   = 0xffe01a;
const Color amber     = 0xffa818;
const Color brightRed = 0xff2830;
const Color blue      = 0x1c96ff;
const Color cyan      = 0x28d6ff;
const Color mBlue     = 0x0066b1;
const Color mNavy     = 0x1c2b70;
const Color mRed      = 0xe2231a;

void drawBezel(Canvas &p, const View &v, bool showShiftLeds, const char *pageTag) {
  const int X0 = 46, Y0 = 4, W_ALL = 1188, H_ALL = 472;
  p.fillRect(X0, Y0, W_ALL, H_ALL, 0x000000, 255);
  p.rectOutline(X0, Y0, W_ALL, H_ALL, 0x2a313b, 1);
  p.rectOutline(100, 38, 1080, 432, 0x242c36, 1);

  p.fillRect(102, 14, 14, 14, mBlue);
  p.fillRect(118, 14, 14, 14, mNavy);
  p.fillRect(134, 14, 14, 14, mRed);
  p.text(156, 21, "M4 GT4", 13, dimLabel, -1);
  if (pageTag && *pageTag) p.text(1176, 21, pageTag, 13, dimLabel, 1);

  double rpm = valid(v, 46) ? v.v[46] : 0.0;
  double rpmFrac = sat(rpm / 7000.0);
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  bool shiftNow = (rpm >= 6200.0) || (hint == 1);

  if (showShiftLeds) {
    const int nTop = 14;
    for (int i = 0; i < nTop; ++i) {
      double lx = 250.0 + i * ((1030.0 - 250.0) / (nTop - 1));
      double thr = (4200.0 + (i / (double)(nTop - 1)) * 2250.0) / 7000.0;
      Color lc = i < 5 ? green : (i < 10 ? neonYel : brightRed);
      bool lit = shiftNow ? true : (rpmFrac >= thr);
      p.ledRound(lx, 21.0, 6.5, lc, lit);
    }
  }

  bool braking = valid(v, 3) && v.v[3] > 0.0;
  bool lowFuel = valid(v, 20) && v.v[20] < 8.0;
  bool hotEng  = (valid(v, 1) && v.v[1] >= 120.0) || (valid(v, 0) && v.v[0] >= 112.0);
  bool wotOn   = valid(v, 2) && v.v[2] >= 90.0;
  double gMag  = (valid(v, 8) && valid(v, 9)) ? sqrt(v.v[8] * v.v[8] + v.v[9] * v.v[9]) : 0.0;
  bool highG   = gMag >= 0.70;
  bool lowBatt = valid(v, 42) && v.v[42] < 40.0;
  bool engOff  = (engineCode(v) == 0);

  const int ys[4] = {104, 198, 292, 386};
  const char *lTags[4] = {"BRK", "FUEL", "SHFT", "ENG"};
  bool lLit[4]  = {braking, lowFuel, (hint == 1 || hint == 2 || shiftNow), engOff};
  Color lCol[4] = {brightRed, amber, (hint == 2 ? blue : neonYel), amber};
  for (int i = 0; i < 4; ++i) {
    p.ledRound(74.0, ys[i], 8.2, lCol[i], lLit[i]);
    p.text(74.0, ys[i] + 22, lTags[i], 11, 0x8a96a4, 0);
  }
  const char *rTags[4] = {"TEMP", "WOT", "G-HI", "BATT"};
  bool rLit[4]  = {hotEng, wotOn, highG, lowBatt};
  Color rCol[4] = {brightRed, green, amber, brightRed};
  for (int i = 0; i < 4; ++i) {
    p.ledRound(1206.0, ys[i], 8.2, rCol[i], rLit[i]);
    p.text(1206.0, ys[i] + 22, rTags[i], 11, 0x8a96a4, 0);
  }
}

void drawP0(Canvas &p, const View &v) {
  drawBezel(p, v, true, "RACE  P0");
  const int X = 106, Y = 44, Win = 1068, gap = 6;
  const int cw = 204, ch = 122, wMid = 228;
  const int xMid = X + 2 * cw + 2 * gap;
  const int xR1  = xMid + wMid + gap;
  const int xR2  = xR1 + cw + gap;

  double rpm = valid(v, 46) ? v.v[46] : 0.0;
  int gear = valid(v, 4) && v.v[4] >= 1 && v.v[4] <= 12 ? (int)v.v[4] : 0;
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  const char *gNames[] = {"—", "N", "R", "P", "D", "1", "2", "3", "4", "5", "6", "7", "8"};
  bool shiftNow = (rpm >= 6200.0) || (hint == 1);
  bool braking  = valid(v, 3) && v.v[3] > 0.0;
  bool hotOil   = valid(v, 1) && v.v[1] >= 120.0;
  bool hotWater = valid(v, 0) && v.v[0] >= 112.0;

  // Left Row 1: OIL TEMP | COOLANT
  {
    bool hasOil = valid(v, 1);
    double oil = hasOil ? v.v[1] : 0;
    p.dduCell(X, Y, cw, ch, "OIL TEMP", "Oil °C",
              hotOil ? brightRed : cellBg, hotOil ? 0x991016 : hdrBg, white);
    p.text(X + cw / 2, Y + 72, Num(v, 1, 0).s, 66,
           hotOil ? 0x000000 : (!hasOil ? mutedText : (oil < 65 ? cyan : white)), 0);
  }
  {
    int x2 = X + cw + gap;
    bool hasCool = valid(v, 0);
    double cool = hasCool ? v.v[0] : 0;
    p.dduCell(x2, Y, cw, ch, "COOLANT", "Coolant °C",
              hotWater ? brightRed : cellBg, hotWater ? 0x991016 : hdrBg, white);
    p.text(x2 + cw / 2, Y + 72, Num(v, 0, 0).s, 66,
           hotWater ? 0x000000 : (!hasCool ? mutedText : (cool < 65 ? cyan : white)), 0);
  }
  // Left Row 2: THROTTLE | BRAKE
  {
    int y2 = Y + ch + gap;
    double thr = valid(v, 2) ? v.v[2] : 0;
    p.dduCell(X, y2, cw, ch, "THROTTLE", "Throttle %");
    p.text(X + cw / 2, y2 + 68, Num(v, 2, 0).s, 66, white, 0);
    p.fillRect(X + 8, y2 + ch - 12, cw - 16, 6, 0x0b0f14);
    int tw = (int)((cw - 16) * sat(thr / 100.0));
    if (tw > 0) p.fillRect(X + 8, y2 + ch - 12, tw, 6, green);
  }
  {
    int x2 = X + cw + gap, y2 = Y + ch + gap;
    double brk = valid(v, 3) ? v.v[3] : 0;
    p.dduCell(x2, y2, cw, ch, "BRAKE", "Brake",
              braking ? brightRed : cellBg, braking ? 0x991016 : hdrBg, white);
    p.text(x2 + cw / 2, y2 + 68, valid(v, 3) ? (braking ? "ON" : "OFF") : "—", 44,
           braking ? 0x000000 : mutedText, 0);
    p.fillRect(x2 + 8, y2 + ch - 12, cw - 16, 6, braking ? 0x6b0b10 : 0x0b0f14);
    int bw = (int)((cw - 16) * sat(brk));
    if (bw > 0) p.fillRect(x2 + 8, y2 + ch - 12, bw, 6, braking ? white : brightRed);
  }
  // Center: GIANT GEAR
  {
    int hG = 2 * ch + gap;
    p.fillRect(xMid, Y, wMid, hG, 0x0c0f14);
    p.rectOutline(xMid, Y, wMid, hG, shiftNow ? neonYel : 0x455162, shiftNow ? 3 : 2);
    p.fillRect(xMid + 2, Y + 2, wMid - 4, 24, shiftNow ? neonYel : hdrBg);
    p.text(xMid + wMid / 2, Y + 14, shiftNow ? "SHIFT UP" : (hint == 2 ? "DOWNSHIFT" : "GEAR"),
           13, shiftNow ? 0x000000 : white, 0);
    if (gear >= 5) p.text(xMid + 22, Y + 54, "D", 24, dimLabel, 0);
    p.text(xMid + wMid / 2, Y + 136, gNames[gear], 152, shiftNow ? neonYel : (gear == 2 ? brightRed : white), 0);
  }
  // Right Row 1: TORQUE | POWER
  {
    p.dduCell(xR1, Y, cw, ch, "TORQUE", "Torque Nm");
    p.text(xR1 + cw / 2, Y + 72, Num(v, 6, 0).s, 66, white, 0);
    p.dduCell(xR2, Y, cw, ch, "POWER", "Power kW");
    p.text(xR2 + cw / 2, Y + 72, Num(v, 7, 0).s, 66, white, 0);
  }
  // Right Row 2: G-FORCE | FUEL
  {
    int y2 = Y + ch + gap;
    bool liveG = valid(v, 8) && valid(v, 9);
    double gMag = liveG ? sqrt(v.v[8] * v.v[8] + v.v[9] * v.v[9]) : 0.0;
    double gMax = 0; bool hasMax = false;
    for (int k = 10; k <= 13; ++k) if (valid(v, k)) { hasMax = true; if (v.v[k] > gMax) gMax = v.v[k]; }
    char gb[24], mb[32];
    if (liveG) snprintf(gb, sizeof gb, "%.2f", gMag); else strcpy(gb, "—");
    if (hasMax) snprintf(mb, sizeof mb, "MAX %.2fg", gMax); else strcpy(mb, "MAX —");
    p.dduCell(xR1, y2, cw, ch, "G-FORCE", "Accel g");
    p.text(xR1 + cw / 2, y2 + 64, gb, 52, gMag >= 0.7 ? amber : white, 0);
    p.text(xR1 + cw / 2, y2 + 104, mb, 15, amber, 0);

    bool lowF = valid(v, 20) && v.v[20] < 8.0;
    p.dduCell(xR2, y2, cw, ch, "FUEL", "Fuel L",
              lowF ? amber : cellBg, lowF ? 0x996000 : hdrBg, lowF ? 0x000000 : white);
    p.text(xR2 + cw / 2, y2 + 72, Num(v, 20, 1).s, 66, lowF ? 0x000000 : white, 0);
  }
  // Row 4: SPEED | ENGINE RPM | BATTERY (%)
  const int yR4 = Y + 250 + gap, hR4 = 98;
  const int wSpd = 352, wRpm = 352, wBat = Win - wSpd - wRpm - 2 * gap;
  {
    p.dduCell(X, yR4, wSpd, hR4, "SPEED", "Speed km/h");
    p.text(X + wSpd / 2, yR4 + 58, Num(v, 28, 0).s, 66, white, 0);
  }
  {
    int xRpm = X + wSpd + gap;
    bool redRpm = rpm >= 6200.0;
    p.dduCell(xRpm, yR4, wRpm, hR4, "ENGINE RPM", "Engine rpm",
              redRpm ? brightRed : cellBg, redRpm ? 0x991016 : hdrBg, white);
    p.text(xRpm + wRpm / 2, yR4 + 58, Num(v, 46, 0).s, 66, redRpm ? 0x000000 : white, 0);
  }
  {
    int xBat = X + wSpd + wRpm + 2 * gap;
    bool lowB = valid(v, 42) && v.v[42] < 40.0;
    p.dduCell(xBat, yR4, wBat, hR4, "BATTERY", "Charge %",
              lowB ? brightRed : cellBg, lowB ? 0x991016 : hdrBg, white);
    p.text(xBat + wBat / 2, yR4 + 58, Num(v, 42, 0).s, 66, lowB ? 0x000000 : white, 0);
  }
  // Row 5: Strictly aligned 3-column status OR full-width RED ALARM BANNER
  const int yR5 = yR4 + hR4 + gap, hR5 = (Y + 416) - yR5;
  if (hotOil || hotWater) {
    p.fillRect(X, yR5, Win, hR5, brightRed);
    p.rectOutline(X, yR5, Win, hR5, white, 2);
    char warn[96];
    if (hotOil) snprintf(warn, sizeof warn, "ALARM  //  HIGH OIL TEMP  %.0f°C  —  CHECK COOLING", v.v[1]);
    else        snprintf(warn, sizeof warn, "ALARM  //  HIGH COOLANT TEMP  %.0f°C  —  CHECK COOLING", v.v[0]);
    p.text(X + Win / 2, yR5 + hR5 / 2, warn, 24, white, 0);
  } else {
    char stBuf[32];
    if (valid(v, 38)) {
      int deg = (int)(fabs(clampedSteer(v)) + 0.5);
      if (deg < 2) strcpy(stBuf, "STEER  0°");
      else snprintf(stBuf, sizeof stBuf, "STEER  %c%d°", v.v[38] > 0 ? 'L' : 'R', deg);
    } else strcpy(stBuf, "STEER  —");
    p.fillRect(X, yR5, wSpd, hR5, 0x162230);
    p.fillRect(X, yR5, 6, hR5, mBlue);
    p.rectOutline(X, yR5, wSpd, hR5, 0x2f3c4c, 1);
    p.text(X + wSpd / 2, yR5 + hR5 / 2, stBuf, 24, white, 0);

    int xB2 = X + wSpd + gap;
    p.fillRect(xB2, yR5, wRpm, hR5, cellBg);
    p.rectOutline(xB2, yR5, wRpm, hR5, 0x2f3846, 1);
    char gpk[96];
    snprintf(gpk, sizeof gpk, "PEAK  B%s  A%s  L%s  R%s",
             Num(v, 10, 2).s, Num(v, 12, 2).s, Num(v, 11, 2).s, Num(v, 13, 2).s);
    p.text(xB2 + wRpm / 2, yR5 + hR5 / 2, gpk, 18, dimLabel, 0);

    int xB3 = xB2 + wRpm + gap;
    bool alert3 = (hint == 1 || hint == 2);
    Color c3 = hint == 1 ? neonYel : (hint == 2 ? mBlue : 0x13261b);
    Color t3 = hint == 1 ? 0x000000 : white;
    const char *s3 = hint == 1 ? "SHIFT  ↑ UP" : (hint == 2 ? "SHIFT  ↓ DOWN" : "SYSTEM  OK");
    p.fillRect(xB3, yR5, wBat, hR5, c3);
    if (!alert3) p.fillRect(xB3, yR5, 6, hR5, green);
    p.rectOutline(xB3, yR5, wBat, hR5, alert3 ? c3 : 0x2a4534, 1);
    p.text(xB3 + wBat / 2, yR5 + hR5 / 2, s3, 24, t3, 0);
  }
}

void drawP1(Canvas &p, const View &v) {
  drawBezel(p, v, false, "STINT  P1");
  const int X = 106, Y = 44, Win = 1068, gap = 6;
  bool idleFuel = !valid(v, 24) && valid(v, 25);
  const int wL = 338, hCell = 100;
  bool lowF = valid(v, 20) && v.v[20] < 7.0;
  p.dduCell(X, Y, wL, hCell, "FUEL ONBOARD", "Fuel L",
            lowF ? brightRed : cellBg, lowF ? 0x991016 : hdrBg, white);
  p.text(X + wL / 2, Y + 64, Num(v, 20, 1).s, 66, lowF ? 0x000000 : white, 0);

  p.dduCell(X, Y + hCell + gap, wL, hCell, "EST RANGE", "Range km");
  p.text(X + wL / 2, Y + hCell + gap + 64, Num(v, 21, 0).s, 66, white, 0);

  p.dduCell(X, Y + 2 * (hCell + gap), wL, hCell, "INSTANT RATE", idleFuel ? "L/h" : "L/100km");
  p.text(X + wL / 2, Y + 2 * (hCell + gap) + 64, idleFuel ? Num(v, 25, 1).s : Num(v, 24, 1).s, 66, neonYel, 0);

  const int xG = X + wL + gap, wG = Win - wL - gap, hG = 3 * hCell + 2 * gap;
  p.dduCell(xG, Y, wG, hG, "5-MIN CONSUMPTION LOG", "5-min trend (L/100km)");
  const int gx = xG + 46, gy = Y + 36, gw = wG - 64, gh = hG - 62;
  for (int k = 1; k <= 3; ++k) {
    int ly = gy + gh - (int)(gh * (k * 5.0 / 20.0));
    for (int xx = gx; xx < gx + gw; xx += 6) p.fillRect(xx, ly, 3, 1, 0x2c3440);
  }
  const int nB = 30; double bg = 4.0, bw = (gw - bg * (nB - 1)) / nB;
  for (int i = 0; i < nB; ++i) {
    int bx = (int)(gx + i * (bw + bg));
    if (!v.historyOk[i] || !(v.history[i] >= 0.0 && v.history[i] < 1e12)) { p.fillRect(bx, gy + gh - 3, (int)bw, 3, 0x242c36); continue; }
    double val = hi(0.0, lo(20.0, v.history[i]));
    int bh = (int)hi(4.0, (val / 20.0) * gh);
    Color c = val < 7.5 ? green : (val < 12.0 ? neonYel : brightRed);
    p.fillRect(bx, gy + gh - bh, (int)bw, bh, c);
  }
  if (valid(v, 22) && v.v[22] > 0) p.fillRect(gx, gy + gh - (int)(sat(v.v[22] / 20.0) * gh), gw, 2, amber);
  p.text(gx - 8, gy + 6, "20", 11, dimLabel, 1);
  p.text(gx - 8, gy + gh / 2, "10", 11, dimLabel, 1);
  p.text(gx - 8, gy + gh - 2, "0", 11, dimLabel, 1);
  p.text(gx, gy + gh + 13, "-5m", 11, mutedText, -1);
  p.text(gx + gw, gy + gh + 13, "NOW", 11, dimLabel, 1);

  const int yB = Y + hG + gap, hB = 96;
  const int bw4 = (Win - 3 * gap) / 4;
  char dur[24]; fmtDuration(v, dur, sizeof dur);
  p.dduCell(X, yB, bw4, hB, "TRIP DIST", "Distance km");
  p.text(X + bw4 / 2, yB + 60, Num(v, 26, 1).s, 52, white, 0);
  p.dduCell(X + bw4 + gap, yB, bw4, hB, "STINT TIME", "h:mm");
  p.text(X + bw4 + gap + bw4 / 2, yB + 60, dur, 52, white, 0);
  p.dduCell(X + 2 * (bw4 + gap), yB, bw4, hB, "TRIP AVG", "L/100km");
  p.text(X + 2 * (bw4 + gap) + bw4 / 2, yB + 60, Num(v, 22, 1).s, 52, amber, 0);
  int x4 = X + 3 * (bw4 + gap), w4 = Win - 3 * (bw4 + gap);
  p.dduCell(x4, yB, w4, hB, "FUEL USED", "Used L");
  p.text(x4 + w4 / 2, yB + 60, Num(v, 23, 2).s, 52, white, 0);
}

void drawP2(Canvas &p, const View &v) {
  bool running = valid(v, 29);
  drawBezel(p, v, false, running ? "TIMING  RUN" : "PERF  P2");
  const int X = 106, Y = 44, H_IN = 412, gap = 6;
  const int wL = 470;
  p.dduCell(X, Y, wL, H_IN, running ? "0-100 RUNNING" : "0-100 km/h ACCEL", "Reference 6.1s",
            cellBg, running ? green : hdrBg, running ? 0x000000 : white);
  char mainT[32];
  if (running) snprintf(mainT, sizeof mainT, "%.2fs", v.v[29]);
  else if (valid(v, 31)) snprintf(mainT, sizeof mainT, "%.2fs", v.v[31]);
  else if (valid(v, 30)) snprintf(mainT, sizeof mainT, "%.2fs", v.v[30]);
  else strcpy(mainT, "—");
  p.text(X + wL / 2, Y + 144, mainT, 104, running ? green : neonYel, 0);

  double spd = valid(v, 28) ? v.v[28] : 0;
  p.fillRect(X + 18, Y + 230, wL - 36, 26, 0x0b0f14);
  p.rectOutline(X + 18, Y + 230, wL - 36, 26, 0x3b4654, 1);
  int fw = (int)((wL - 40) * sat(spd / 100.0));
  if (fw > 0) p.fillRect(X + 20, Y + 232, fw, 22, running ? green : mBlue);
  char sbuf[32]; snprintf(sbuf, sizeof sbuf, "%s km/h", Num(v, 28, 0).s);
  p.text(X + wL / 2, Y + 243, sbuf, 18, white, 0);

  int subW = (wL - 36 - gap) / 2;
  p.dduCell(X + 18, Y + 282, subW, 114, "BEST", "Best");
  p.text(X + 18 + subW / 2, Y + 348, Num(v, 31, 2, "s").s, 52, green, 0);
  p.dduCell(X + 18 + subW + gap, Y + 282, subW, 114, "LAST", "Last");
  p.text(X + 18 + subW + gap + subW / 2, Y + 348, Num(v, 30, 2, "s").s, 52, white, 0);

  const int xR = X + wL + gap, wR = 1068 - wL - gap, rh = (H_IN - 3 * gap) / 4;
  struct Split { const char *en; const char *cn; int id; int prec; const char *u; Color accent; };
  Split sp[4] = {
    {"60–100 km/h", "Acceleration",     32, 2, "s", cyan},
    {"80–120 km/h", "Overtaking",     33, 2, "s", green},
    {"100–0 BRAKE", "Braking distance",   34, 1, "m", brightRed},
    {"1/4 MILE",    "Quarter mile", 35, 2, "s", amber},
  };
  for (int i = 0; i < 4; ++i) {
    int ry = Y + i * (rh + gap);
    p.fillRect(xR, ry, wR, rh, cellBg);
    p.fillRect(xR, ry, 8, rh, sp[i].accent);
    p.rectOutline(xR, ry, wR, rh, 0x2f3846, 1);
    p.text(xR + 22, ry + 34, sp[i].en, 24, white, -1);
    p.text(xR + 22, ry + 66, sp[i].cn, 15, dimLabel, -1);
    bool has = valid(v, sp[i].id);
    p.text(xR + wR - 18, ry + rh / 2 + 2, has ? Num(v, sp[i].id, sp[i].prec, sp[i].u).s : "—",
           66, has ? white : mutedText, 1);
  }
}

void drawP3(Canvas &p, const View &v) {
  drawBezel(p, v, false, "SYSTEM  P3");
  const int X = 106, Y = 44, Win = 1068, H_IN = 412, gap = 6;
  const int wL = 336, wM = 368, wR = Win - wL - wM - 2 * gap;
  const int xM = X + wL + gap, xR = xM + wM + gap;

  p.dduCell(X, Y, wL, H_IN, "STEERING ANGLE", "Steering angle");
  double deg = clampedSteer(v);
  double cx = X + wL / 2.0, cy = Y + 178.0, r = 106.0;
  p.ringArc(cx, cy, r, 0, 359, 0x2e3744, 4.0, 235);
  p.fillRect((int)cx - 2, (int)(cy - r - 8), 4, 14, neonYel);
  if (valid(v, 38) && fabs(deg) >= 2.0) {
    double sw = lo(175.0, fabs(deg));
    p.ringArc(cx, cy, r, -90.0, deg > 0 ? -90.0 - sw : -90.0 + sw, blue, 6.5, 255);
  }
  const double rad = 3.141592653589793 / 180.0;
  double rot = -deg * rad, wr = r * 0.64;
  p.ringArc(cx, cy, wr, 0, 359, 0x7b8898, 7.0, 240);
  p.ringArc(cx, cy, wr, -90.0 - deg - 7.0, -90.0 - deg + 7.0, brightRed, 9.0, 255);
  double spk[3] = {170.0, 10.0, 90.0};
  for (int i = 0; i < 3; ++i) {
    double a = spk[i] * rad + rot;
    p.thickLine(cx + 18 * cos(a), cy + 18 * sin(a), cx + (wr - 4) * cos(a), cy + (wr - 4) * sin(a), 0x566270, 6.0);
  }
  p.dot(cx, cy, 19.0, 0x10141a);
  p.ringArc(cx, cy, 19.0, 0, 359, 0x5c6876, 1.5);
  double clampedDeg = hi(-175.0, lo(175.0, deg));
  double topA = (-90.0 - clampedDeg) * rad;
  p.dot(cx + r * cos(topA), cy + r * sin(topA), 6.0, brightRed);
  p.dot(cx + r * cos(topA), cy + r * sin(topA), 3.0, white);

  char stTxt[32];
  if (valid(v, 38)) {
    int d = (int)(fabs(deg) + 0.5);
    if (d < 2) strcpy(stTxt, "0° CENTER");
    else snprintf(stTxt, sizeof stTxt, "%s %d°", deg > 0 ? "L" : "R", d);
  } else strcpy(stTxt, "—");
  p.text(X + wL / 2, Y + 356, stTxt, 52, white, 0);

  const int ch = (H_IN - 3 * gap) / 4;
  p.dduCell(xM, Y, wM, ch, "AMBIENT TEMP", "Outside °C");
  p.text(xM + wM - 16, Y + 60, Num(v, 39, 1, "°").s, 52, white, 1);

  p.dduCell(xM, Y + ch + gap, wM, ch, "CABIN TEMP", "Cabin °C");
  p.text(xM + wM - 16, Y + ch + gap + 60, Num(v, 40, 1, "°").s, 52, white, 1);

  p.dduCell(xM, Y + 2 * (ch + gap), wM, ch, "A/C EVAP", "Evaporator °C");
  p.text(xM + wM - 16, Y + 2 * (ch + gap) + 60, Num(v, 41, 1, "°").s, 52, cyan, 1);

  bool lowB = valid(v, 42) && v.v[42] < 40.0;
  p.dduCell(xM, Y + 3 * (ch + gap), wM, H_IN - 3 * (ch + gap), "12V BATTERY", "Charge %",
            lowB ? brightRed : cellBg, lowB ? 0x991016 : hdrBg, white);
  p.text(xM + wM - 16, Y + 3 * (ch + gap) + 60, Num(v, 42, 0, "%").s, 52, lowB ? 0x000000 : green, 1);

  int eng = engineCode(v);
  bool engOn = (eng == 2);
  p.dduCell(xR, Y, wR, 146, "ENGINE STATE", "Engine state",
            engOn ? green : cellBg, engOn ? 0x0e8c3a : hdrBg, engOn ? 0x000000 : white);
  const char *engStr = eng == 2 ? "RUNNING" : (eng == 1 ? "STARTING" : (eng == 0 ? "OFF" : "—"));
  p.text(xR + wR / 2, Y + 88, engStr, 32, engOn ? 0x000000 : (eng < 0 ? mutedText : amber), 0);

  p.dduCell(xR, Y + 146 + gap, wR, 126, "BC AVG FUEL", "Average L/100km");
  p.text(xR + wR / 2, Y + 146 + gap + 76, Num(v, 44, 1).s, 66, amber, 0);

  int y3 = Y + 272 + 2 * gap;
  p.dduCell(xR, y3, wR, H_IN - (y3 - Y), "BC AVG SPEED", "Average km/h");
  p.text(xR + wR / 2, y3 + 76, Num(v, 45, 1).s, 66, white, 0);
}
} // namespace gt4

// =====================================================================================================================
// THEME 2: F1 PCU-8D (McLaren Applied) — 15 5-5-5 LEDs, 3+3 wing LEDs, 1px white shared grid, left/right pedal pillars
// =====================================================================================================================
namespace f1 {
const Color white     = 0xffffff;
const Color gridLine  = 0x768290;
const Color majorLine = 0xc8d2dc;
const Color labelCol  = 0x9aa6b4;
const Color mutedText = 0x6b7785;
const Color green     = 0x1ee860;
const Color neonYel   = 0xfff028;
const Color orange    = 0xff8018;
const Color red       = 0xff2228;
const Color cyan      = 0x20d8ff;
const Color blue      = 0x2a68ff;
const Color purple    = 0x7058ff;
const Color magenta   = 0xe848ff;

void drawShell(Canvas &p, const View &v, const char *pageRightTag) {
  const int X0 = 46, Y0 = 4, W_ALL = 1188, H_ALL = 472;
  p.fillRect(X0, Y0, W_ALL, H_ALL, 0x000000, 255);
  p.rectOutline(X0, Y0, W_ALL, H_ALL, 0x2a313b, 1);

  double rpm = valid(v, 46) ? v.v[46] : 0.0;
  double rpmFrac = sat(rpm / 7000.0);
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  bool shiftNow = (rpm >= 6200.0) || (hint == 1);

  const int nLed = 15;
  for (int i = 0; i < nLed; ++i) {
    double lx = 250.0 + i * ((1030.0 - 250.0) / (nLed - 1));
    double thr = (4000.0 + (i / (double)(nLed - 1)) * 2450.0) / 7000.0;
    Color lc = i < 5 ? green : (i < 10 ? red : blue);
    bool lit = shiftNow ? true : (rpmFrac >= thr);
    p.ledRound(lx, 20.0, 6.2, lc, lit);
  }
  if (pageRightTag && *pageRightTag) p.text(1216, 20, pageRightTag, 13, labelCol, 1);
  p.text(64, 20, "PCU-8D", 11, mutedText, -1);

  bool braking = valid(v, 3) && v.v[3] > 0.0;
  bool lowFuel = valid(v, 20) && v.v[20] < 8.0;
  bool hotEng  = (valid(v, 1) && v.v[1] >= 120.0) || (valid(v, 0) && v.v[0] >= 112.0);
  bool wotOn   = valid(v, 2) && v.v[2] >= 90.0;
  bool lowBatt = valid(v, 42) && v.v[42] < 40.0;
  const int wy[3] = {66, 98, 130};
  bool wl[3] = {braking, lowFuel, (hint == 1 || shiftNow)};
  Color wlc[3] = {red, neonYel, neonYel};
  bool wr[3] = {hotEng, (!hotEng && wotOn), lowBatt};
  Color wrc[3] = {red, green, red};
  for (int i = 0; i < 3; ++i) {
    p.ledRound(64.0, wy[i], 5.2, wlc[i], wl[i]);
    p.ledRound(1216.0, wy[i], 5.2, wrc[i], wr[i]);
  }
}

void drawEdgePillars(Canvas &p, const View &v, int yTop, int h) {
  double thr = valid(v, 2) ? sat(v.v[2] / 100.0) : 0.0;
  double brk = valid(v, 3) ? sat(v.v[3]) : 0.0;
  const int xL = 82, xR = 1174, pw = 24;
  p.rectOutline(xL, yTop, pw, h, gridLine, 1);
  p.rectOutline(xR, yTop, pw, h, gridLine, 1);
  const int segs = 16, gap = 2;
  double sh = (h - 4 - gap * (segs - 1)) / (double)segs;
  for (int i = 0; i < segs; ++i) {
    int sy = (int)(yTop + h - 2 - (i + 1) * sh - i * gap);
    int ish = (int)hi(2.0, sh);
    bool litL = thr > 0.005 && (thr * segs > i + 0.15);
    bool litR = brk > 0.005 && (brk * segs > i + 0.15);
    p.fillRect(xL + 2, sy, pw - 4, ish, litL ? green : 0x101814);
    p.fillRect(xR + 2, sy, pw - 4, ish, litR ? red   : 0x1a1012);
  }
  p.text(xL + pw / 2, yTop + h + 11, "THR", 11, green, 0);
  p.text(xR + pw / 2, yTop + h + 11, "BRK", 11, red, 0);
}

void drawP0(Canvas &p, const View &v) {
  drawShell(p, v, "RACE  P0");
  const int X = 112, Y = 40, Win = 1056, H_IN = 412;
  drawEdgePillars(p, v, Y, H_IN);

  double rpm = valid(v, 46) ? v.v[46] : 0.0;
  int gear = valid(v, 4) && v.v[4] >= 1 && v.v[4] <= 12 ? (int)v.v[4] : 0;
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  const char *gNames[] = {"—", "N", "R", "P", "D", "1", "2", "3", "4", "5", "6", "7", "8"};
  bool shiftNow = (rpm >= 6200.0) || (hint == 1);
  bool braking  = valid(v, 3) && v.v[3] > 0.0;
  bool hotOil   = valid(v, 1) && v.v[1] >= 120.0;
  bool hotWater = valid(v, 0) && v.v[0] >= 112.0;

  p.rectOutline(X, Y, Win, H_IN, majorLine, 1);
  const int wL = 362, wM = 332, wR = 362;
  const int xM = X + wL, xR = xM + wM;
  p.fillRect(xM, Y, 1, H_IN, majorLine);
  p.fillRect(xR, Y, 1, H_IN, majorLine);

  {
    const int rh = 96;
    if (hotOil) p.fillRect(X + 1, Y + 1, wL - 1, rh - 1, red);
    p.text(X + 12, Y + 22, "TOIL", 15, hotOil ? 0x000000 : labelCol, -1);
    p.text(X + 12, Y + 48, "Oil °C", 15, hotOil ? 0x000000 : mutedText, -1);
    bool hasOil = valid(v, 1);
    double oil = hasOil ? v.v[1] : 0;
    p.text(X + wL - 14, Y + 50, Num(v, 1, 0, "°").s, 66, hotOil ? 0x000000 : (!hasOil ? mutedText : (oil < 65 ? cyan : white)), 1);
    p.fillRect(X, Y + rh, wL, 1, gridLine);
  }
  {
    const int y2 = Y + 96, rh = 96;
    if (hotWater) p.fillRect(X + 1, y2 + 1, wL - 1, rh - 1, red);
    p.text(X + 12, y2 + 22, "TWATER", 15, hotWater ? 0x000000 : labelCol, -1);
    p.text(X + 12, y2 + 48, "Coolant °C", 15, hotWater ? 0x000000 : mutedText, -1);
    bool hasCool = valid(v, 0);
    double cool = hasCool ? v.v[0] : 0;
    p.text(X + wL - 14, y2 + 50, Num(v, 0, 0, "°").s, 66, hotWater ? 0x000000 : (!hasCool ? mutedText : (cool < 65 ? cyan : white)), 1);
    p.fillRect(X, y2 + rh, wL, 1, gridLine);
  }
  {
    const int y3 = Y + 192, rh = 130;
    p.text(X + 12, y3 + 18, "G-FORCE", 13, labelCol, -1);
    const double rcx = X + 82.0, rcy = y3 + 74.0, rr = 46.0;
    for (int a = 0; a < 360; a += 6) {
      double ra = a * 0.0174532925;
      p.dot(rcx + rr * cos(ra), rcy + rr * sin(ra), 0.9, 0x586472, 220);
      if (a % 12 == 0) p.dot(rcx + rr * 0.5 * cos(ra), rcy + rr * 0.5 * sin(ra), 0.8, 0x3b4450, 200);
    }
    p.fillRect((int)(rcx - rr), (int)rcy, (int)(rr * 2), 1, 0x485260);
    p.fillRect((int)rcx, (int)(rcy - rr), 1, (int)(rr * 2), 0x485260);
    bool liveG = valid(v, 8) && valid(v, 9);
    double gx = liveG ? v.v[8] : 0, gyv = liveG ? v.v[9] : 0, gMag = sqrt(gx * gx + gyv * gyv);
    if (liveG) {
      double sc = rr / hi(1.5, gMag);
      double px = rcx - gx * sc, py = rcy + gyv * sc;
      p.dot(px, py, 8.0, red, gMag > 0.35 ? 140 : 45);
      p.dot(px, py, 4.5, white, 255);
    }
    char gBuf[24];
    if (liveG) snprintf(gBuf, sizeof gBuf, "%.2fg", gMag); else strcpy(gBuf, "—");
    p.text(X + wL - 20, y3 + 52, gBuf, 52, gMag >= 0.7 ? neonYel : green, 1);
    double gMax = 0; bool hasMax = false;
    for (int k = 10; k <= 13; ++k) if (valid(v, k)) { hasMax = true; if (v.v[k] > gMax) gMax = v.v[k]; }
    char gmBuf[32];
    if (hasMax) snprintf(gmBuf, sizeof gmBuf, "MAX %.2fg", gMax); else strcpy(gmBuf, "MAX —");
    p.text(X + wL - 20, y3 + 100, gmBuf, 18, orange, 1);
    p.fillRect(X, y3 + rh, wL, 1, gridLine);
  }
  {
    const int y4 = Y + 322, rh = H_IN - 322, hw = wL / 2;
    p.fillRect(X + hw, y4, 1, rh, gridLine);
    if (braking) {
      p.fillRect(X + 1, y4 + 1, hw - 1, rh - 2, red);
      p.text(X + 10, y4 + 16, "BRAKE", 13, 0x000000, -1);
      p.text(X + hw / 2, y4 + 54, "ON", 44, 0x000000, 0);
    } else {
      p.text(X + 10, y4 + 16, "BRAKE", 13, labelCol, -1);
      p.text(X + hw / 2, y4 + 54, valid(v, 3) ? "OFF" : "—", 38, mutedText, 0);
    }
    p.text(X + hw + 10, y4 + 16, "STEER", 13, labelCol, -1);
    char stBuf[24];
    if (valid(v, 38)) {
      int deg = (int)(fabs(clampedSteer(v)) + 0.5);
      if (deg < 2) strcpy(stBuf, "0°");
      else snprintf(stBuf, sizeof stBuf, "%c%d°", v.v[38] > 0 ? 'L' : 'R', deg);
    } else strcpy(stBuf, "—");
    p.text(X + hw + hw / 2, y4 + 54, stBuf, 38, cyan, 0);
  }

  // Center Tower
  {
    const int h1 = 78;
    bool redRpm = rpm >= 6200.0;
    if (redRpm) p.fillRect(xM + 1, Y + 1, wM - 1, h1 - 1, red);
    p.text(xM + 10, Y + 16, "RPM", 13, redRpm ? 0x000000 : labelCol, -1);
    p.text(xM + wM / 2, Y + 42, Num(v, 46, 0).s, 66, redRpm ? 0x000000 : orange, 0);
    p.fillRect(xM, Y + h1, wM, 1, majorLine);
  }
  {
    const int yG = Y + 78, hG = 200;
    if (gear >= 5) p.text(xM + 20, yG + 28, "D", 24, labelCol, -1);
    p.text(xM + wM / 2, yG + 104, gNames[gear], 152, shiftNow ? neonYel : (gear == 2 ? red : white), 0);
    p.fillRect(xM, yG + hG, wM, 1, majorLine);
  }
  {
    const int yB = Y + 278, hB = 44;
    Color bg = hint == 1 ? neonYel : (hint == 2 ? cyan : purple);
    Color fg = (hint == 1 || hint == 2) ? 0x000000 : white;
    const char *txt = hint == 1 ? "SHIFT UP" : (hint == 2 ? "SHIFT DOWN" : "SPORT  //  JCW");
    p.fillRect(xM + 1, yB + 1, wM - 1, hB - 1, bg);
    p.text(xM + wM / 2, yB + hB / 2, txt, 24, fg, 0);
    p.fillRect(xM, yB + hB, wM, 1, majorLine);
  }
  {
    const int yS = Y + 322, hS = H_IN - 322;
    p.text(xM + 10, yS + 16, "SPEED", 13, labelCol, -1);
    p.text(xM + wM - 10, yS + 16, "km/h", 13, mutedText, 1);
    p.text(xM + wM / 2, yS + hS / 2 + 8, Num(v, 28, 0).s, 66, white, 0);
  }

  // Right 6-row PCU-8D stack (real CDS: v[24]=instant L/100 or v[25]=idle L/h; v[22]=trip avg; v[42]=battery %)
  bool idleFuel = !valid(v, 24) && valid(v, 25);
  struct KVRow { const char *tag; const char *cn; const char *unit; char val[32]; Color vCol; };
  KVRow rows[6];
  rows[0].tag = "TRQ";  rows[0].cn = "Torque"; rows[0].unit = "Nm";    snprintf(rows[0].val, 32, "%s", Num(v, 6, 0).s);  rows[0].vCol = neonYel;
  rows[1].tag = "PWR";  rows[1].cn = "Power"; rows[1].unit = "kW";    snprintf(rows[1].val, 32, "%s", Num(v, 7, 0).s);  rows[1].vCol = white;
  rows[2].tag = "FUEL"; rows[2].cn = "Fuel"; rows[2].unit = "L";     snprintf(rows[2].val, 32, "%s", Num(v, 20, 1).s); rows[2].vCol = white;
  rows[3].tag = "INST"; rows[3].cn = "Instant"; rows[3].unit = idleFuel ? "L/h" : "L/100";
  snprintf(rows[3].val, 32, "%s", idleFuel ? Num(v, 25, 1).s : Num(v, 24, 1).s); rows[3].vCol = orange;
  rows[4].tag = "AVG";  rows[4].cn = "Avg fuel"; rows[4].unit = "L/100"; snprintf(rows[4].val, 32, "%s", Num(v, 22, 1).s); rows[4].vCol = cyan;
  rows[5].tag = "BATT"; rows[5].cn = "Battery"; rows[5].unit = "%";     snprintf(rows[5].val, 32, "%s", Num(v, 42, 0).s); rows[5].vCol = (valid(v,42) && v.v[42] < 40.0) ? red : green;

  for (int i = 0; i < 6; ++i) {
    int ry0 = Y + (i * H_IN) / 6;
    int ry1 = Y + ((i + 1) * H_IN) / 6;
    int rh = ry1 - ry0;
    if (i > 0) p.fillRect(xR, ry0, wR, 1, gridLine);
    p.fillRect(xR + 108, ry0, 1, rh, gridLine);
    p.text(xR + 10, ry0 + 22, rows[i].tag, 18, labelCol, -1);
    p.text(xR + 10, ry0 + 48, rows[i].cn, 15, mutedText, -1);
    p.text(xR + wR - 64, ry0 + rh / 2 + 2, rows[i].val, 52, rows[i].vCol, 1);
    p.text(xR + wR - 56, ry0 + rh / 2 + 12, rows[i].unit, 13, mutedText, -1);
  }
}

void drawP1(Canvas &p, const View &v) {
  drawShell(p, v, "FUEL  P1");
  const int X = 82, Y = 40, Win = 1116, H_IN = 414;
  p.rectOutline(X, Y, Win, H_IN, majorLine, 1);
  bool idleFuel = !valid(v, 24) && valid(v, 25);
  const int wL = 370, hTop = 316, xR = X + wL, wR = Win - wL;
  p.fillRect(xR, Y, 1, hTop, majorLine);
  p.fillRect(X, Y + hTop, Win, 1, majorLine);

  for (int i = 0; i < 3; ++i) {
    int ry = Y + (i * hTop) / 3, rh = ((i + 1) * hTop) / 3 - (i * hTop) / 3;
    if (i > 0) p.fillRect(X, ry, wL, 1, gridLine);
    if (i == 0) {
      bool lowF = valid(v, 20) && v.v[20] < 7.0;
      if (lowF) p.fillRect(X + 1, ry + 1, wL - 1, rh - 1, red);
      p.text(X + 12, ry + 26, "ONBOARD", 18, lowF ? 0x000000 : labelCol, -1);
      p.text(X + 12, ry + 56, "Fuel L", 15, lowF ? 0x000000 : mutedText, -1);
      p.text(X + wL - 16, ry + rh / 2 + 4, Num(v, 20, 1).s, 66, lowF ? 0x000000 : white, 1);
    } else if (i == 1) {
      p.text(X + 12, ry + 26, "RANGE", 18, labelCol, -1);
      p.text(X + 12, ry + 56, "Range km", 15, mutedText, -1);
      p.text(X + wL - 16, ry + rh / 2 + 4, Num(v, 21, 0).s, 66, cyan, 1);
    } else {
      p.text(X + 12, ry + 26, "INST", 18, labelCol, -1);
      p.text(X + 12, ry + 56, idleFuel ? "L/h" : "L/100km", 15, mutedText, -1);
      p.text(X + wL - 16, ry + rh / 2 + 4, idleFuel ? Num(v, 25, 1).s : Num(v, 24, 1).s, 66, neonYel, 1);
    }
  }

  p.text(xR + 14, Y + 20, "5-MIN CONSUMPTION TRACE (L/100)", 13, labelCol, -1);
  p.text(X + Win - 14, Y + 20, "5-min trend", 15, mutedText, 1);
  const int gx = xR + 48, gy = Y + 42, gw = wR - 66, gh = hTop - 72;
  for (int k = 1; k <= 3; ++k) {
    int ly = gy + gh - (int)(gh * (k * 5.0 / 20.0));
    for (int xx = gx; xx < gx + gw; xx += 6) p.fillRect(xx, ly, 3, 1, 0x2c3440);
  }
  const int nB = 30; double bg = 4.0, bw = (gw - bg * (nB - 1)) / nB;
  for (int i = 0; i < nB; ++i) {
    int bx = (int)(gx + i * (bw + bg));
    if (!v.historyOk[i] || !(v.history[i] >= 0.0 && v.history[i] < 1e12)) { p.fillRect(bx, gy + gh - 3, (int)bw, 3, 0x202630); continue; }
    double val = hi(0.0, lo(20.0, v.history[i]));
    int bh = (int)hi(4.0, (val / 20.0) * gh);
    Color c = val < 7.5 ? green : (val < 12.0 ? neonYel : red);
    p.fillRect(bx, gy + gh - bh, (int)bw, bh, c);
  }
  if (valid(v, 22) && v.v[22] > 0) p.fillRect(gx, gy + gh - (int)(sat(v.v[22] / 20.0) * gh), gw, 2, magenta);
  p.text(gx - 8, gy + 6, "20", 11, labelCol, 1);
  p.text(gx - 8, gy + gh / 2, "10", 11, labelCol, 1);
  p.text(gx - 8, gy + gh - 2, "0", 11, labelCol, 1);
  p.text(gx, Y + hTop - 12, "-5m", 11, mutedText, -1);
  p.text(gx + gw, Y + hTop - 12, "NOW", 11, labelCol, 1);

  const int yB = Y + hTop, hB = H_IN - hTop, bw4 = Win / 4;
  char dur[24]; fmtDuration(v, dur, sizeof dur);
  Num n0(v, 26, 1), n2(v, 22, 1), n3(v, 23, 2);
  const char *tags[4] = {"TRIP DIST (km)", "DURATION (h:m)", "TRIP AVG (L/100)", "FUEL USED (L)"};
  const char *vals[4] = {n0.s, dur, n2.s, n3.s};
  Color cols[4] = {white, white, magenta, orange};
  for (int i = 0; i < 4; ++i) {
    int bx = X + i * bw4;
    if (i > 0) p.fillRect(bx, yB, 1, hB, gridLine);
    p.text(bx + 12, yB + 18, tags[i], 13, labelCol, -1);
    p.text(bx + bw4 / 2, yB + 60, vals[i], 52, cols[i], 0);
  }
}

void drawP2(Canvas &p, const View &v) {
  bool running = valid(v, 29);
  drawShell(p, v, running ? "RUN  P2" : "TIMING  P2");
  const int X = 82, Y = 40, Win = 1116, H_IN = 414;
  p.rectOutline(X, Y, Win, H_IN, majorLine, 1);
  const int wL = 496, xR = X + wL, wR = Win - wL;
  p.fillRect(xR, Y, 1, H_IN, majorLine);

  if (running) {
    p.fillRect(X + 1, Y + 1, wL - 1, 38, green);
    p.text(X + wL / 2, Y + 20, "RUNNING  //  0–100 km/h", 18, 0x000000, 0);
  } else {
    p.text(X + 14, Y + 20, "0–100 km/h ACCEL", 15, labelCol, -1);
    p.text(X + wL - 14, Y + 20, "REF 6.1s", 13, mutedText, 1);
  }
  char mainT[32];
  if (running) snprintf(mainT, sizeof mainT, "%.2fs", v.v[29]);
  else if (valid(v, 31)) snprintf(mainT, sizeof mainT, "%.2fs", v.v[31]);
  else if (valid(v, 30)) snprintf(mainT, sizeof mainT, "%.2fs", v.v[30]);
  else strcpy(mainT, "—");
  p.text(X + wL / 2, Y + 142, mainT, 104, running ? green : neonYel, 0);

  double spd = valid(v, 28) ? v.v[28] : 0;
  p.rectOutline(X + 18, Y + 224, wL - 36, 28, gridLine, 1);
  int fw = (int)((wL - 40) * sat(spd / 100.0));
  if (fw > 0) p.fillRect(X + 20, Y + 226, fw, 24, running ? green : blue);
  char sbuf[32]; snprintf(sbuf, sizeof sbuf, "%s km/h", Num(v, 28, 0).s);
  p.text(X + wL / 2, Y + 238, sbuf, 18, white, 0);

  p.fillRect(X, Y + 282, wL, 1, gridLine);
  p.fillRect(X + wL / 2, Y + 282, 1, H_IN - 282, gridLine);
  p.text(X + 14, Y + 302, "BEST", 15, magenta, -1);
  p.text(X + wL / 4, Y + 358, Num(v, 31, 2, "s").s, 52, magenta, 0);
  p.text(X + wL / 2 + 14, Y + 302, "LAST", 15, cyan, -1);
  p.text(X + (wL * 3) / 4, Y + 358, Num(v, 30, 2, "s").s, 52, cyan, 0);

  struct Split { const char *en; const char *cn; int id; int prec; const char *u; Color col; };
  Split sp[4] = {
    {"60–100 km/h", "Acceleration",     32, 2, "s", cyan},
    {"80–120 km/h", "Overtaking",     33, 2, "s", green},
    {"100–0 BRAKE", "Braking distance",   34, 1, "m", red},
    {"1/4 MILE",    "Quarter mile", 35, 2, "s", magenta},
  };
  for (int i = 0; i < 4; ++i) {
    int ry0 = Y + (i * H_IN) / 4, rh = ((i + 1) * H_IN) / 4 - (i * H_IN) / 4;
    if (i > 0) p.fillRect(xR, ry0, wR, 1, gridLine);
    p.text(xR + 18, ry0 + 34, sp[i].en, 24, labelCol, -1);
    p.text(xR + 18, ry0 + 68, sp[i].cn, 15, mutedText, -1);
    bool has = valid(v, sp[i].id);
    p.text(xR + wR - 20, ry0 + rh / 2 + 2, has ? Num(v, sp[i].id, sp[i].prec, sp[i].u).s : "—",
           66, has ? sp[i].col : mutedText, 1);
  }
}

void drawP3(Canvas &p, const View &v) {
  drawShell(p, v, "SYS  P3");
  const int X = 82, Y = 40, Win = 1116, H_IN = 414;
  p.rectOutline(X, Y, Win, H_IN, majorLine, 1);
  const int wL = 376, wM = 384, wR = Win - wL - wM;
  const int xM = X + wL, xR = xM + wM;
  p.fillRect(xM, Y, 1, H_IN, majorLine);
  p.fillRect(xR, Y, 1, H_IN, majorLine);

  p.text(X + 14, Y + 20, "STEERING", 15, labelCol, -1);
  p.text(X + wL - 14, Y + 20, "Steering angle", 15, mutedText, 1);
  double deg = clampedSteer(v);
  double cx = X + wL / 2.0, cy = Y + 166.0, r = 106.0;
  p.ringArc(cx, cy, r, 0, 359, 0x3b4654, 3.5, 235);
  p.fillRect((int)cx - 2, (int)(cy - r - 8), 4, 14, neonYel);
  if (valid(v, 38) && fabs(deg) >= 2.0) {
    double sw = lo(175.0, fabs(deg));
    p.ringArc(cx, cy, r, -90.0, deg > 0 ? -90.0 - sw : -90.0 + sw, cyan, 6.0, 255);
  }
  const double rad = 3.141592653589793 / 180.0;
  double rot = -deg * rad, wr = r * 0.64;
  p.ringArc(cx, cy, wr, 0, 359, 0x7b8898, 6.5, 240);
  p.ringArc(cx, cy, wr, -90.0 - deg - 7.0, -90.0 - deg + 7.0, red, 8.5, 255);
  double spk[3] = {170.0, 10.0, 90.0};
  for (int i = 0; i < 3; ++i) {
    double a = spk[i] * rad + rot;
    p.thickLine(cx + 18 * cos(a), cy + 18 * sin(a), cx + (wr - 4) * cos(a), cy + (wr - 4) * sin(a), 0x566270, 5.5);
  }
  p.dot(cx, cy, 19.0, 0x10141a);
  p.ringArc(cx, cy, 19.0, 0, 359, 0x5c6876, 1.5);
  double clampedDeg = hi(-175.0, lo(175.0, deg));
  double topA = (-90.0 - clampedDeg) * rad;
  p.dot(cx + r * cos(topA), cy + r * sin(topA), 6.0, red);
  p.dot(cx + r * cos(topA), cy + r * sin(topA), 3.0, white);
  p.fillRect(X, Y + 306, wL, 1, gridLine);
  char stTxt[32];
  if (valid(v, 38)) {
    int d = (int)(fabs(deg) + 0.5);
    if (d < 2) strcpy(stTxt, "0° CENTER");
    else snprintf(stTxt, sizeof stTxt, "%s %d°", deg > 0 ? "L" : "R", d);
  } else strcpy(stTxt, "—");
  p.text(X + wL / 2, Y + 362, stTxt, 52, cyan, 0);

  struct TSpec { const char *en; const char *cn; int id; Color col; };
  TSpec ts[3] = {
    {"EXTERNAL", "Outside",   39, cyan},
    {"INTERIOR", "Cabin",   40, neonYel},
    {"A/C EVAP", "Evaporator", 41, white},
  };
  for (int i = 0; i < 3; ++i) {
    int ty = Y + (i * H_IN) / 3, th = ((i + 1) * H_IN) / 3 - (i * H_IN) / 3;
    if (i > 0) p.fillRect(xM, ty, wM, 1, gridLine);
    p.text(xM + 16, ty + 42, ts[i].en, 24, labelCol, -1);
    p.text(xM + 16, ty + 78, ts[i].cn, 15, mutedText, -1);
    p.text(xM + wM - 16, ty + th / 2 + 4, Num(v, ts[i].id, 1, "°").s, 66, ts[i].col, 1);
  }

  int eng = engineCode(v);
  bool engOn = (eng == 2);
  const int hE = 126, hB = 140;
  if (engOn) p.fillRect(xR + 1, Y + 1, wR - 2, hE - 1, green);
  p.text(xR + 14, Y + 20, "ENGINE", 13, engOn ? 0x000000 : labelCol, -1);
  const char *engStr = eng == 2 ? "RUNNING" : (eng == 1 ? "STARTING" : (eng == 0 ? "OFF" : "—"));
  p.text(xR + wR / 2, Y + 72, engStr, 32, engOn ? 0x000000 : (eng < 0 ? mutedText : orange), 0);
  p.fillRect(xR, Y + hE, wR, 1, majorLine);

  bool lowB = valid(v, 42) && v.v[42] < 40.0;
  if (lowB) p.fillRect(xR + 1, Y + hE + 1, wR - 2, hB - 1, red);
  p.text(xR + 14, Y + hE + 20, "12V BATT", 13, lowB ? 0x000000 : labelCol, -1);
  p.text(xR + wR / 2, Y + hE + 80, Num(v, 42, 0, "%").s, 66, lowB ? 0x000000 : green, 0);
  p.fillRect(xR, Y + hE + hB, wR, 1, majorLine);

  const int yBC = Y + hE + hB, hBC = H_IN - hE - hB;
  p.fillRect(xR + wR / 2, yBC, 1, hBC, gridLine);
  p.text(xR + wR / 4, yBC + 26, "BC AVG", 13, labelCol, 0);
  p.text(xR + wR / 4, yBC + 84, Num(v, 44, 1).s, 52, magenta, 0);
  p.text(xR + (wR * 3) / 4, yBC + 26, "BC SPD", 13, labelCol, 0);
  p.text(xR + (wR * 3) / 4, yBC + 84, Num(v, 45, 1).s, 52, cyan, 0);
}
} // namespace f1

// =====================================================================================================================
// THEME 3: WRC RALLY1 (STAGE MODE) — 12 chunky shift blocks, 3px unbroken white grid, 184px green->red flip gear
// =====================================================================================================================
namespace wrc {
const Color white     = 0xffffff;
const Color heavyLine = 0xd4dce4;
const Color subLine   = 0x45505e;
const Color labelCol  = 0xa4b0be;
const Color mutedText = 0x6c7886;
const Color rallyGrn  = 0x18f060;
const Color rallyYel  = 0xffdc14;
const Color rallyRed  = 0xff2226;
const Color rallyBlu  = 0x1ea8ff;
const Color rallyOrg  = 0xff7c18;
const Color magenta   = 0xe44aff;

void drawShell(Canvas &p, const View &v, bool showShiftBlocks, const char *rightTag) {
  const int X0 = 46, Y0 = 4, W_ALL = 1188, H_ALL = 472;
  p.fillRect(X0, Y0, W_ALL, H_ALL, 0x000000, 255);
  p.rectOutline(X0, Y0, W_ALL, H_ALL, 0x303844, 1);

  int gear = valid(v, 4) && v.v[4] >= 1 && v.v[4] <= 12 ? (int)v.v[4] : 0;
  bool stageMode = (gear >= 4) || (valid(v, 28) && v.v[28] >= 5.0);
  double rpm = valid(v, 46) ? v.v[46] : 0.0;
  double rpmFrac = sat(rpm / 7000.0);
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  bool shiftNow = (rpm >= 6200.0) || (hint == 1);

  p.fillRect(X0 + 14, Y0 + 8, 128, 30, stageMode ? rallyGrn : rallyYel);
  p.text(X0 + 78, Y0 + 23, stageMode ? "STAGE" : "ROAD", 24, 0x000000, 0);

  if (showShiftBlocks) {
    const int nBlk = 12, gap = 8, xStart = 204, span = 872;
    const int bw = (span - gap * (nBlk - 1)) / nBlk;
    for (int i = 0; i < nBlk; ++i) {
      int bx = xStart + i * (bw + gap);
      double thr = (3800.0 + (i / (double)(nBlk - 1)) * 2650.0) / 7000.0;
      Color bc = i < 4 ? rallyGrn : (i < 8 ? rallyYel : rallyRed);
      bool lit = shiftNow ? true : (rpmFrac >= thr);
      if (shiftNow) bc = rallyRed;
      p.fillRect(bx, Y0 + 9, bw, 28, lit ? bc : 0x181d24);
      p.rectOutline(bx, Y0 + 9, bw, 28, lit ? white : 0x323b48, 1);
    }
  } else {
    p.text(X0 + W_ALL / 2, Y0 + 23, "WRC  RALLY  TELEMETRY", 18, white, 0);
  }

  if (rightTag && *rightTag) {
    p.fillRect(X0 + W_ALL - 142, Y0 + 8, 128, 30, 0x1c222a);
    p.rectOutline(X0 + W_ALL - 142, Y0 + 8, 128, 30, 0x525e6e, 1);
    p.text(X0 + W_ALL - 78, Y0 + 23, rightTag, 18, white, 0);
  }
}

void drawP0(Canvas &p, const View &v) {
  drawShell(p, v, true, "WRC P0");
  const int X = 60, Y = 48, Win = 1160, H_IN = 418;
  double rpm = valid(v, 46) ? v.v[46] : 0.0;
  int gear = valid(v, 4) && v.v[4] >= 1 && v.v[4] <= 12 ? (int)v.v[4] : 0;
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  const char *gNames[] = {"—", "N", "R", "P", "D", "1", "2", "3", "4", "5", "6", "7", "8"};
  bool stageMode = (gear >= 4) || (valid(v, 28) && v.v[28] >= 5.0);
  bool shiftNow  = (rpm >= 6200.0) || (hint == 1);
  bool braking   = valid(v, 3) && v.v[3] > 0.0;
  bool hotOil    = valid(v, 1) && v.v[1] >= 120.0;
  bool hotWater  = valid(v, 0) && v.v[0] >= 112.0;

  p.rectOutline(X, Y, Win, H_IN, heavyLine, 3);
  const int wL = 376, wM = 408, wR = Win - wL - wM;
  const int xM = X + wL, xR = xM + wM;
  p.fillRect(xM, Y, 3, H_IN, heavyLine);
  p.fillRect(xR, Y, 3, H_IN, heavyLine);

  {
    const int h1 = 154;
    p.text(X + 16, Y + 22, "SPEED", 18, rallyYel, -1);
    p.text(X + wL - 14, Y + 22, "Speed km/h", 15, labelCol, 1);
    p.text(X + wL / 2, Y + 94, Num(v, 28, 0).s, 96, white, 0);
    p.fillRect(X, Y + h1, wL, 3, heavyLine);
  }
  {
    const int y2 = Y + 154, h2 = 138, hw = wL / 2;
    p.fillRect(X + hw, y2, 2, h2, subLine);
    if (hotOil) p.fillRect(X + 3, y2 + 3, hw - 3, h2 - 3, rallyRed);
    p.text(X + 14, y2 + 22, "OIL", 18, hotOil ? 0x000000 : rallyYel, -1);
    p.text(X + hw - 10, y2 + 22, "Oil", 15, hotOil ? 0x000000 : labelCol, 1);
    p.text(X + hw / 2, y2 + 86, Num(v, 1, 0, "°").s, 66, hotOil ? 0x000000 : white, 0);

    if (hotWater) p.fillRect(X + hw + 2, y2 + 3, hw - 5, h2 - 3, rallyRed);
    p.text(X + hw + 14, y2 + 22, "WTR", 18, hotWater ? 0x000000 : rallyBlu, -1);
    p.text(X + wL - 12, y2 + 22, "Coolant", 15, hotWater ? 0x000000 : labelCol, 1);
    p.text(X + hw + hw / 2, y2 + 86, Num(v, 0, 0, "°").s, 66, hotWater ? 0x000000 : white, 0);
    p.fillRect(X, y2 + h2, wL, 3, heavyLine);
  }
  {
    const int y3 = Y + 292, h3 = H_IN - 292;
    double thr = valid(v, 2) ? sat(v.v[2] / 100.0) : 0.0;
    double brk = valid(v, 3) ? sat(v.v[3]) : 0.0;
    p.text(X + 14, y3 + 28, "THR", 18, rallyGrn, -1);
    p.fillRect(X + 74, y3 + 14, 214, 28, 0x121c16);
    p.rectOutline(X + 74, y3 + 14, 214, 28, 0x354a3e, 1);
    int tw = (int)(210 * thr);
    if (tw > 0) p.fillRect(X + 76, y3 + 16, tw, 24, rallyGrn);
    p.text(X + wL - 14, y3 + 28, Num(v, 2, 0, "%").s, 24, white, 1);

    int yb = y3 + h3 / 2;
    p.fillRect(X + 3, yb, wL - 3, 1, subLine);
    if (braking) p.fillRect(X + 3, yb + 1, wL - 3, h3 - h3 / 2 - 4, rallyRed);
    p.text(X + 14, yb + 30, "BRK", 18, braking ? 0x000000 : rallyRed, -1);
    p.fillRect(X + 74, yb + 16, 214, 28, braking ? 0x700c10 : 0x1c1214);
    int bw = (int)(210 * brk);
    if (bw > 0) p.fillRect(X + 76, yb + 18, bw, 24, braking ? white : rallyRed);
    p.text(X + wL - 14, yb + 30, valid(v, 3) ? (braking ? "ON" : "OFF") : "—", 24, braking ? 0x000000 : mutedText, 1);
  }
  {
    const int hGear = 292, yRpm = Y + hGear, hRpm = H_IN - hGear;
    Color gearCol = shiftNow ? rallyRed : (hint == 2 ? rallyBlu : (stageMode ? rallyGrn : white));
    if (shiftNow) {
      p.fillRect(xM + 8, Y + 10, 26, hGear - 20, rallyRed);
      p.fillRect(xR - 34, Y + 10, 26, hGear - 20, rallyRed);
      p.fillRect(xM + 42, Y + 10, wM - 84, 34, rallyRed);
      p.text(xM + wM / 2, Y + 27, "SHIFT UP", 24, white, 0);
    } else if (hint == 2) {
      p.fillRect(xM + 8, Y + 10, 26, hGear - 20, rallyBlu);
      p.fillRect(xR - 34, Y + 10, 26, hGear - 20, rallyBlu);
      p.fillRect(xM + 42, Y + 10, wM - 84, 34, rallyBlu);
      p.text(xM + wM / 2, Y + 27, "DOWNSHIFT", 24, 0x000000, 0);
    } else {
      p.text(xM + 18, Y + 22, "GEAR", 18, labelCol, -1);
      p.text(xR - 18, Y + 22, gear >= 5 ? "AUTO D" : "Gear", 15, labelCol, 1);
    }
    p.text(xM + wM / 2, Y + (shiftNow || hint == 2 ? 172 : 156), gNames[gear], 184, gearCol, 0);

    p.fillRect(xM, yRpm, wM, 3, heavyLine);
    if (rpm >= 6200.0) p.fillRect(xM + 3, yRpm + 3, wM - 3, hRpm - 6, rallyRed);
    p.text(xM + 18, yRpm + 22, "RPM", 18, rpm >= 6200 ? 0x000000 : rallyYel, -1);
    p.text(xR - 18, yRpm + 22, "RPM", 15, rpm >= 6200 ? 0x000000 : labelCol, 1);
    p.text(xM + wM / 2, yRpm + 70, Num(v, 46, 0).s, 66, rpm >= 6200 ? 0x000000 : white, 0);
  }
  {
    const int h1 = 154, hw = wR / 2;
    p.fillRect(xR + hw, Y, 2, h1, subLine);
    p.text(xR + 14, Y + 22, "TRQ", 18, rallyOrg, -1);
    p.text(xR + hw - 10, Y + 22, "Torque Nm", 15, labelCol, 1);
    p.text(xR + hw / 2, Y + 92, Num(v, 6, 0).s, 66, white, 0);

    p.text(xR + hw + 14, Y + 22, "PWR", 18, rallyBlu, -1);
    p.text(xR + wR - 14, Y + 22, "Power kW", 15, labelCol, 1);
    p.text(xR + hw + hw / 2, Y + 92, Num(v, 7, 0).s, 66, white, 0);
    p.fillRect(xR, Y + h1, wR, 3, heavyLine);
  }
  {
    const int y2 = Y + 154, h2 = 138;
    bool liveG = valid(v, 8) && valid(v, 9);
    double gx = liveG ? v.v[8] : 0.0, gyv = liveG ? v.v[9] : 0.0, gMag = sqrt(gx * gx + gyv * gyv);
    double gMax = 0; bool hasMax = false;
    for (int k = 10; k <= 13; ++k) if (valid(v, k)) { hasMax = true; if (v.v[k] > gMax) gMax = v.v[k]; }
    p.text(xR + 16, y2 + 22, "G-FORCE", 18, rallyYel, -1);
    char gm[32];
    if (hasMax) snprintf(gm, sizeof gm, "MAX %.2fg", gMax); else strcpy(gm, "MAX —");
    p.text(xR + wR - 14, y2 + 22, gm, 15, rallyOrg, 1);
    char gb[24];
    if (liveG) snprintf(gb, sizeof gb, "%.2fg", gMag); else strcpy(gb, "—");
    p.text(xR + wR / 2, y2 + 60, gb, 52, gMag >= 0.7 ? rallyYel : white, 0);
    int bx = xR + 34, bw = wR - 68, by = y2 + 106, bh = 18;
    p.text(xR + 16, by + 9, "L", 13, labelCol, 0);
    p.text(xR + wR - 16, by + 9, "R", 13, labelCol, 0);
    p.fillRect(bx, by, bw, bh, 0x161c24);
    p.rectOutline(bx, by, bw, bh, 0x45505e, 1);
    int midX = bx + bw / 2;
    p.fillRect(midX - 1, by - 3, 2, bh + 6, white);
    int gW = (int)((bw / 2 - 2) * sat(fabs(gx) / 1.2));
    if (gW > 0) {
      Color gc = fabs(gx) >= 0.65 ? rallyYel : rallyBlu;
      if (gx > 0) p.fillRect(midX - gW, by + 2, gW, bh - 4, gc);
      else        p.fillRect(midX + 1,  by + 2, gW, bh - 4, gc);
    }
    p.fillRect(xR, y2 + h2, wR, 3, heavyLine);
  }
  {
    const int y3 = Y + 292, h3 = H_IN - 292, hw = wR / 2;
    p.fillRect(xR + hw, y3, 2, h3, subLine);
    bool lowF = valid(v, 20) && v.v[20] < 8.0;
    if (lowF) p.fillRect(xR + 3, y3 + 3, hw - 3, h3 - 6, rallyYel);
    p.text(xR + 14, y3 + 22, "FUEL", 18, lowF ? 0x000000 : rallyGrn, -1);
    p.text(xR + hw - 10, y3 + 22, "Fuel L", 15, lowF ? 0x000000 : labelCol, 1);
    p.text(xR + hw / 2, y3 + 74, Num(v, 20, 1).s, 52, lowF ? 0x000000 : white, 0);

    bool lowB = valid(v, 42) && v.v[42] < 40.0;
    if (lowB) p.fillRect(xR + hw + 2, y3 + 3, hw - 5, h3 - 6, rallyRed);
    p.text(xR + hw + 14, y3 + 22, "BATT", 18, lowB ? 0x000000 : rallyBlu, -1);
    p.text(xR + wR - 14, y3 + 22, "Charge %", 15, lowB ? 0x000000 : labelCol, 1);
    p.text(xR + hw + hw / 2, y3 + 74, Num(v, 42, 0).s, 52, lowB ? 0x000000 : white, 0);
  }
}

void drawP1(Canvas &p, const View &v) {
  drawShell(p, v, false, "FUEL P1");
  const int X = 60, Y = 48, Win = 1160, H_IN = 408;
  p.rectOutline(X, Y, Win, H_IN, heavyLine, 3);
  bool idleFuel = !valid(v, 24) && valid(v, 25);
  const int hTop = 148, hMid = 170;
  p.fillRect(X, Y + hTop, Win, 3, heavyLine);
  p.fillRect(X, Y + hTop + hMid, Win, 3, heavyLine);

  const int cw = Win / 4;
  for (int i = 1; i < 4; ++i) p.fillRect(X + i * cw, Y, 2, hTop, subLine);
  p.text(X + 14, Y + 22, "FUEL REM", 18, rallyGrn, -1); p.text(X + cw - 12, Y + 22, "Fuel L", 15, labelCol, 1);
  p.text(X + cw / 2, Y + 90, Num(v, 20, 1).s, 66, white, 0);
  p.text(X + cw + 14, Y + 22, "RANGE", 18, rallyBlu, -1); p.text(X + 2 * cw - 12, Y + 22, "Range km", 15, labelCol, 1);
  p.text(X + cw + cw / 2, Y + 90, Num(v, 21, 0).s, 66, white, 0);
  p.text(X + 2 * cw + 14, Y + 22, "STAGE AVG", 18, rallyYel, -1); p.text(X + 3 * cw - 12, Y + 22, "Avg fuel", 15, labelCol, 1);
  p.text(X + 2 * cw + cw / 2, Y + 90, Num(v, 22, 1).s, 66, rallyYel, 0);
  p.text(X + 3 * cw + 14, Y + 22, "INSTANT", 18, rallyOrg, -1); p.text(X + Win - 14, Y + 22, idleFuel ? "L/h" : "L/100", 13, labelCol, 1);
  p.text(X + 3 * cw + cw / 2, Y + 90, idleFuel ? Num(v, 25, 1).s : Num(v, 24, 1).s, 66, rallyOrg, 0);

  const int y2 = Y + hTop;
  p.text(X + 16, y2 + 20, "5-MIN STAGE CONSUMPTION (L/100)", 15, labelCol, -1);
  const int gx = X + 52, gy = y2 + 36, gw = Win - 72, gh = hMid - 54;
  const int nB = 30; double bg = 5.0, bw = (gw - bg * (nB - 1)) / nB;
  for (int i = 0; i < nB; ++i) {
    int bx = (int)(gx + i * (bw + bg));
    if (!v.historyOk[i] || !(v.history[i] >= 0.0 && v.history[i] < 1e12)) { p.fillRect(bx, gy + gh - 4, (int)bw, 4, 0x202630); continue; }
    double val = hi(0.0, lo(20.0, v.history[i]));
    int bh = (int)hi(5.0, (val / 20.0) * gh);
    Color c = val < 7.5 ? rallyGrn : (val < 12.0 ? rallyYel : rallyRed);
    p.fillRect(bx, gy + gh - bh, (int)bw, bh, c);
  }
  if (valid(v, 22) && v.v[22] > 0) p.fillRect(gx, gy + gh - (int)(sat(v.v[22] / 20.0) * gh), gw, 2, white);
  p.text(gx - 8, gy + 6, "20", 11, labelCol, 1);
  p.text(gx - 8, gy + gh / 2, "10", 11, labelCol, 1);
  p.text(gx - 8, gy + gh - 2, "0", 11, labelCol, 1);

  const int y3 = Y + hTop + hMid, h3 = H_IN - hTop - hMid, w3 = Win / 3;
  char dur[24]; fmtDuration(v, dur, sizeof dur);
  p.fillRect(X + w3, y3, 2, h3, subLine);
  p.fillRect(X + 2 * w3, y3, 2, h3, subLine);
  p.text(X + 16, y3 + 20, "TRIP", 15, labelCol, -1);
  p.text(X + w3 - 18, y3 + 50, Num(v, 26, 1, " km").s, 44, white, 1);
  p.text(X + w3 + 16, y3 + 20, "TIME", 15, labelCol, -1);
  p.text(X + 2 * w3 - 18, y3 + 50, dur, 44, white, 1);
  p.text(X + 2 * w3 + 16, y3 + 20, "USED", 15, labelCol, -1);
  p.text(X + Win - 18, y3 + 50, Num(v, 23, 2, " L").s, 44, rallyYel, 1);
}

void drawP2(Canvas &p, const View &v) {
  bool running = valid(v, 29);
  drawShell(p, v, false, running ? "RUN P2" : "STAGE P2");
  const int X = 60, Y = 48, Win = 1160, H_IN = 408;
  p.rectOutline(X, Y, Win, H_IN, heavyLine, 3);
  const int wL = 510, xR = X + wL, wR = Win - wL;
  p.fillRect(xR, Y, 3, H_IN, heavyLine);

  if (running) {
    p.fillRect(X + 3, Y + 3, wL - 3, 42, rallyGrn);
    p.text(X + wL / 2, Y + 24, "STAGE LAUNCH", 24, 0x000000, 0);
  } else {
    p.fillRect(X + 3, Y + 3, wL - 3, 42, rallyYel);
    p.text(X + wL / 2, Y + 24, "0–100 km/h  ACCEL", 24, 0x000000, 0);
  }
  char mainT[32];
  if (running) snprintf(mainT, sizeof mainT, "%.2fs", v.v[29]);
  else if (valid(v, 31)) snprintf(mainT, sizeof mainT, "%.2fs", v.v[31]);
  else if (valid(v, 30)) snprintf(mainT, sizeof mainT, "%.2fs", v.v[30]);
  else strcpy(mainT, "—");
  p.text(X + wL / 2, Y + 150, mainT, 104, running ? rallyGrn : white, 0);

  double spd = valid(v, 28) ? v.v[28] : 0;
  p.fillRect(X + 18, Y + 230, wL - 36, 30, 0x161c24);
  p.rectOutline(X + 18, Y + 230, wL - 36, 30, heavyLine, 2);
  int fw = (int)((wL - 42) * sat(spd / 100.0));
  if (fw > 0) p.fillRect(X + 21, Y + 233, fw, 24, running ? rallyGrn : rallyBlu);
  char sb[32]; snprintf(sb, sizeof sb, "%s km/h", Num(v, 28, 0).s);
  p.text(X + wL / 2, Y + 245, sb, 18, white, 0);

  p.fillRect(X, Y + 286, wL, 3, heavyLine);
  p.fillRect(X + wL / 2, Y + 286, 2, H_IN - 286, subLine);
  p.text(X + wL / 4, Y + 310, "BEST", 18, rallyGrn, 0);
  p.text(X + wL / 4, Y + 362, Num(v, 31, 2, "s").s, 52, rallyGrn, 0);
  p.text(X + (wL * 3) / 4, Y + 310, "LAST", 18, rallyYel, 0);
  p.text(X + (wL * 3) / 4, Y + 362, Num(v, 30, 2, "s").s, 52, white, 0);

  struct Split { const char *en; const char *cn; int id; int prec; const char *u; Color col; };
  Split sp[4] = {
    {"60–100 km/h", "Acceleration",     32, 2, "s", rallyBlu},
    {"80–120 km/h", "Overtaking",     33, 2, "s", rallyGrn},
    {"100–0 BRAKE", "Braking distance",   34, 1, "m", rallyRed},
    {"1/4 MILE",    "Quarter mile", 35, 2, "s", rallyYel},
  };
  for (int i = 0; i < 4; ++i) {
    int ry0 = Y + (i * H_IN) / 4, rh = ((i + 1) * H_IN) / 4 - (i * H_IN) / 4;
    if (i > 0) p.fillRect(xR, ry0, wR, 3, heavyLine);
    p.fillRect(xR + 3, ry0 + 3, 10, rh - 6, sp[i].col);
    p.text(xR + 24, ry0 + 34, sp[i].en, 24, sp[i].col, -1);
    p.text(xR + 24, ry0 + 68, sp[i].cn, 15, labelCol, -1);
    bool has = valid(v, sp[i].id);
    p.text(xR + wR - 20, ry0 + rh / 2 + 2, has ? Num(v, sp[i].id, sp[i].prec, sp[i].u).s : "—",
           66, has ? white : mutedText, 1);
  }
}

void drawP3(Canvas &p, const View &v) {
  drawShell(p, v, false, "SYS P3");
  const int X = 60, Y = 48, Win = 1160, H_IN = 408;
  p.rectOutline(X, Y, Win, H_IN, heavyLine, 3);
  const int wL = 390, wM = 400, wR = Win - wL - wM;
  const int xM = X + wL, xR = xM + wM;
  p.fillRect(xM, Y, 3, H_IN, heavyLine);
  p.fillRect(xR, Y, 3, H_IN, heavyLine);

  p.text(X + 16, Y + 22, "STEERING", 18, rallyYel, -1);
  p.text(X + wL - 16, Y + 22, "Steering angle", 15, labelCol, 1);
  double deg = clampedSteer(v);
  double cx = X + wL / 2.0, cy = Y + 166.0, r = 104.0;
  p.ringArc(cx, cy, r, 0, 359, 0x45505e, 4.5, 240);
  p.fillRect((int)cx - 2, (int)(cy - r - 9), 5, 16, rallyYel);
  if (valid(v, 38) && fabs(deg) >= 2.0) {
    double sw = lo(175.0, fabs(deg));
    p.ringArc(cx, cy, r, -90.0, deg > 0 ? -90.0 - sw : -90.0 + sw, rallyGrn, 7.5, 255);
  }
  const double rad = 3.141592653589793 / 180.0;
  double rot = -deg * rad, wr = r * 0.64;
  p.ringArc(cx, cy, wr, 0, 359, 0x8a96a4, 7.5, 240);
  p.ringArc(cx, cy, wr, -90.0 - deg - 8.0, -90.0 - deg + 8.0, rallyYel, 10.0, 255);
  double spk[3] = {170.0, 10.0, 90.0};
  for (int i = 0; i < 3; ++i) {
    double a = spk[i] * rad + rot;
    p.thickLine(cx + 18 * cos(a), cy + 18 * sin(a), cx + (wr - 4) * cos(a), cy + (wr - 4) * sin(a), 0x627080, 6.5);
  }
  p.dot(cx, cy, 20.0, 0x10141a);
  p.ringArc(cx, cy, 20.0, 0, 359, 0x6c7886, 2.0);
  double clampedDeg = hi(-175.0, lo(175.0, deg));
  double topA = (-90.0 - clampedDeg) * rad;
  p.dot(cx + r * cos(topA), cy + r * sin(topA), 6.5, rallyYel);
  p.fillRect(X, Y + 302, wL, 3, heavyLine);
  char stTxt[32];
  if (valid(v, 38)) {
    int d = (int)(fabs(deg) + 0.5);
    if (d < 2) strcpy(stTxt, "0° CENTER");
    else snprintf(stTxt, sizeof stTxt, "%s %d°", deg > 0 ? "L" : "R", d);
  } else strcpy(stTxt, "—");
  p.text(X + wL / 2, Y + 356, stTxt, 52, white, 0);

  struct TSpec { const char *en; const char *cn; int id; Color col; };
  TSpec ts[3] = {
    {"EXTERNAL", "Outside",   39, rallyBlu},
    {"INTERIOR", "Cabin",   40, rallyYel},
    {"A/C EVAP", "Evaporator", 41, white},
  };
  for (int i = 0; i < 3; ++i) {
    int ty = Y + (i * H_IN) / 3, th = ((i + 1) * H_IN) / 3 - (i * H_IN) / 3;
    if (i > 0) p.fillRect(xM, ty, wM, 3, heavyLine);
    p.text(xM + 18, ty + 42, ts[i].en, 24, ts[i].col, -1);
    p.text(xM + 18, ty + 78, ts[i].cn, 15, labelCol, -1);
    p.text(xM + wM - 18, ty + th / 2 + 4, Num(v, ts[i].id, 1, "°").s, 66, white, 1);
  }

  int eng = engineCode(v);
  bool engOn = (eng == 2);
  const int hE = 128, hB = 138;
  if (engOn) p.fillRect(xR + 3, Y + 3, wR - 6, hE - 3, rallyGrn);
  p.text(xR + 16, Y + 22, "ENGINE", 15, engOn ? 0x000000 : labelCol, -1);
  const char *engStr = eng == 2 ? "RUNNING" : (eng == 1 ? "STARTING" : (eng == 0 ? "OFF" : "—"));
  p.text(xR + wR / 2, Y + 74, engStr, 32, engOn ? 0x000000 : (eng < 0 ? mutedText : rallyYel), 0);
  p.fillRect(xR, Y + hE, wR, 3, heavyLine);

  bool lowB = valid(v, 42) && v.v[42] < 40.0;
  if (lowB) p.fillRect(xR + 3, Y + hE + 3, wR - 6, hB - 3, rallyRed);
  p.text(xR + 16, Y + hE + 22, "12V BATT", 15, lowB ? 0x000000 : rallyBlu, -1);
  p.text(xR + wR / 2, Y + hE + 80, Num(v, 42, 0, "%").s, 66, lowB ? 0x000000 : white, 0);
  p.fillRect(xR, Y + hE + hB, wR, 3, heavyLine);

  const int yBC = Y + hE + hB, hBC = H_IN - hE - hB;
  p.fillRect(xR + wR / 2, yBC, 2, hBC, subLine);
  p.text(xR + wR / 4, yBC + 24, "BC AVG", 15, labelCol, 0);
  p.text(xR + wR / 4, yBC + 82, Num(v, 44, 1).s, 52, magenta, 0);
  p.text(xR + (wR * 3) / 4, yBC + 24, "BC SPD", 15, labelCol, 0);
  p.text(xR + (wR * 3) / 4, yBC + 82, Num(v, 45, 1).s, 52, rallyBlu, 0);
}
} // namespace wrc

// Z JCW: dense, road-focused layout. Every number comes from an existing CDS
// subscription; absent signals stay blank rather than being estimated.
namespace z_jcw {
const Color bg = 0x080a0d, panel = 0x10151b, edge = 0x34404b;
const Color white = 0xf5f7f8, muted = 0xa9b7c1, red = 0xd91e39, cyan = 0x38d4dc;

unsigned be32(const Byte *p) {
  return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
}

// Decode the committed 650x650 RGBA PNG. The allowlisted
// size/format and bounded allocations keep this asset path independent of HMI
// framework codecs.
const Byte *officialPixels() {
  static Byte *pixels = 0;
  static bool attempted = false;
  if (attempted) return pixels;
  attempted = true;
  FILE *f = fopen(GAUGE_PLUGIN_DIR "/z-jcw-logo-source.png", "rb");
  if (!f) return 0;
  if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
  long fileSize = ftell(f);
  if (fileSize < 100 || fileSize > 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
  Byte *file = (Byte*)malloc((size_t)fileSize), *packed = (Byte*)malloc((size_t)fileSize);
  if (!file || !packed || fread(file, 1, (size_t)fileSize, f) != (size_t)fileSize) {
    fclose(f); free(file); free(packed); return 0;
  }
  fclose(f);
  const Byte sig[8] = {137,80,78,71,13,10,26,10};
  bool good = memcmp(file, sig, 8) == 0, ihdr = false;
  size_t off = 8, count = 0;
  while (good && off + 12 <= (size_t)fileSize) {
    unsigned n = be32(file + off);
    if (n > (size_t)fileSize - off - 12) { good = false; break; }
    const Byte *type = file + off + 4, *data = file + off + 8;
    if (!memcmp(type, "IHDR", 4)) {
      ihdr = n == 13 && be32(data) == 650 && be32(data + 4) == 650 &&
             data[8] == 8 && data[9] == 6 && data[10] == 0 && data[11] == 0 && data[12] == 0;
    } else if (!memcmp(type, "IDAT", 4)) {
      if (n > (size_t)fileSize - count) { good = false; break; }
      memcpy(packed + count, data, n); count += n;
    }
    off += 12 + n;
    if (!memcmp(type, "IEND", 4)) break;
  }
  free(file);
  if (!good || !ihdr || !count) { free(packed); return 0; }
  const size_t stride = 650u * 4u, rawSize = 650u * (stride + 1u);
  Byte *raw = (Byte*)malloc(rawSize);
  pixels = (Byte*)malloc(650u * stride);
  uLongf unzipped = (uLongf)rawSize;
  if (!raw || !pixels || uncompress(raw, &unzipped, packed, (uLong)count) != Z_OK || unzipped != rawSize) {
    free(packed); free(raw); free(pixels); pixels = 0; return 0;
  }
  free(packed);
  for (int y = 0; y < 650; ++y) {
    int filter = raw[y * (stride + 1u)];
    if (filter < 0 || filter > 4) { free(raw); free(pixels); pixels = 0; return 0; }
    Byte *dst = pixels + y * stride;
    const Byte *src = raw + y * (stride + 1u) + 1u;
    const Byte *prev = y ? dst - stride : 0;
    for (size_t x = 0; x < stride; ++x) {
      int a = x >= 4 ? dst[x - 4] : 0, b = prev ? prev[x] : 0;
      int c = prev && x >= 4 ? prev[x - 4] : 0, predict = 0;
      if (filter == 1) predict = a;
      else if (filter == 2) predict = b;
      else if (filter == 3) predict = (a + b) / 2;
      else if (filter == 4) {
        int p = a + b - c, da = abs(p - a), db = abs(p - b), dc = abs(p - c);
        predict = da <= db && da <= dc ? a : (db <= dc ? b : c);
      }
      dst[x] = (Byte)(src[x] + predict);
    }
  }
  free(raw);
  return pixels;
}

void logo(Canvas &p) {
  const Byte *source = officialPixels();
  if (source) {
    // Sample only the actual mark from the source image; no generated or
    // retyped glyphs. The dark round photo background is transparent here.
    for (int y = 0; y < 54; ++y) for (int x = 0; x < 210; ++x) {
      int sx = 100 + x * 440 / 210, sy = 282 + y * 116 / 54;
      const Byte *q = source + 4 * (sy * 650 + sx);
      bool whiteInk = q[0] > 75 && q[1] > 75 && q[2] > 75;
      bool redInk = q[0] > 60 && q[0] > q[1] * 1.35 && q[0] > q[2] * 1.25;
      if (whiteInk || redInk) p.pix(54 + x, 8 + y, ((Color)q[0] << 16) | ((Color)q[1] << 8) | q[2], q[3]);
    }
    return;
  }
  // Fallback if the installed logo asset is missing or damaged.
  p.fillRect(56, 20, 55, 10, white);
  p.fillRect(67, 37, 44, 10, white);
  p.thickLine(105, 25, 120, 14, white, 10);
  p.thickLine(110, 42, 125, 31, white, 10);
  p.text(136, 17, "JOHN", 18, white, -1);
  p.text(136, 36, "COOPER", 18, white, -1);
  p.text(136, 55, "WORKS", 18, red, -1);
}

void shell(Canvas &p, const View &v, const char *page) {
  p.fillRect(0, 0, 1280, 480, bg);
  p.rectOutline(46, 4, 1136, 472, 0x242b32);
  logo(p);
  const double rpm = valid(v, 46) ? v.v[46] : 0.0;
  if (valid(v, 46)) {
    char rpmText[40]; snprintf(rpmText, sizeof rpmText, "%.0f rpm", v.v[46]);
    p.text(1162, 34, rpmText, 24, white, 1);
  } else p.text(1162, 34, page, 18, muted, 1);
  for (int i = 0; i <= 7; ++i) {
    char scale[8]; snprintf(scale, sizeof scale, "%d", i * 1000);
    p.text(315 + i * 106, 13, scale, 13, white);
  }
  for (int i = 0; i < 22; ++i) {
    Color c = i >= 18 ? red : (i >= 14 ? 0xd79a34 : white);
    if (rpm < (i + 1) * (7000.0 / 22)) c = 0x303942;
    p.fillRect(315 + i * 34, 24, 29, 11, c);
  }
  p.fillRect(56, 68, 1112, 1, edge);
}

void tile(Canvas &p, int x, int y, int w, const char *label, const char *value, const char *unit,
          Color accent = red) {
  p.fillRect(x, y, w, 76, panel);
  p.rectOutline(x, y, w, 76, edge);
  p.fillRect(x, y, 4, 76, accent);
  p.text(x + 15, y + 20, label, 15, muted, -1);
  p.text(x + 15, y + 57, value, 38, white, -1);
  p.text(x + w - 12, y + 58, unit, 15, muted, 1);
}

void homeIcon(Canvas &p, int x, int y, int kind) {
  const Color c = white;
  if (kind == 0) { // turbo
    p.ringArc(x, y, 15, 0, 345, c, 3);
    p.dot(x, y, 3, c);
    p.thickLine(x + 12, y - 8, x + 23, y - 8, c, 3);
    p.thickLine(x + 23, y - 8, x + 23, y + 4, c, 3);
  } else if (kind == 1) { // pedal
    p.thickLine(x - 12, y + 15, x + 8, y - 15, c, 5);
    p.thickLine(x - 14, y + 17, x + 3, y + 17, c, 3);
  } else if (kind == 2) { // gear
    p.ringArc(x, y, 15, 0, 360, c, 3);
    p.ringArc(x, y, 7, 0, 360, c, 2);
    for (int i = 0; i < 8; ++i) {
      double a = i * 3.141592653589793 / 4.0;
      p.thickLine(x + 16*cos(a), y + 16*sin(a), x + 21*cos(a), y + 21*sin(a), c, 4);
    }
  } else if (kind == 3) { // power
    p.thickLine(x + 3, y - 18, x - 8, y + 1, c, 7);
    p.thickLine(x - 8, y + 1, x + 5, y + 1, c, 6);
    p.thickLine(x + 5, y + 1, x - 4, y + 19, c, 7);
  } else if (kind == 4) { // oil
    p.thickLine(x - 18, y + 7, x + 13, y + 7, c, 3);
    p.thickLine(x - 12, y - 4, x + 6, y + 7, c, 3);
    p.thickLine(x - 12, y - 4, x - 18, y + 7, c, 3);
    p.dot(x + 20, y + 12, 4, c);
  } else if (kind == 5) { // coolant
    p.thickLine(x, y - 19, x, y + 8, c, 4);
    p.dot(x, y + 12, 7, c);
    p.thickLine(x - 18, y + 20, x - 9, y + 17, c, 2);
    p.thickLine(x + 9, y + 17, x + 18, y + 20, c, 2);
  } else if (kind == 6) { // intake
    p.rectOutline(x - 18, y - 15, 36, 30, c, 2);
    for (int i = -10; i <= 10; i += 7) p.thickLine(x + i, y - 11, x + i, y + 11, c, 2);
  } else { // oil pressure
    p.ringArc(x, y + 4, 18, 195, 345, c, 3);
    p.thickLine(x, y + 4, x + 9, y - 5, c, 3);
    p.dot(x, y + 4, 3, c);
  }
}

void homeTile(Canvas &p, int x, int y, const char *label, const char *value, const char *unit, int icon) {
  p.fillRect(x, y, 280, 76, 0x0b0d11);
  p.rectOutline(x, y, 280, 76, 0x78818a);
  p.fillRect(x, y, 5, 76, red);
  p.fillRect(x + 75, y + 12, 1, 52, edge);
  homeIcon(p, x + 38, y + 38, icon);
  p.text(x + 91, y + 23, label, 15, white, -1);
  p.text(x + 91, y + 57, value, 38, white, -1);
  p.text(x + 268, y + 57, unit, 15, muted, 1);
}

void drawHome(Canvas &p, const View &v) {
  shell(p, v, "Z JCW");
  char fuel[40], g[40];
  if (valid(v, 20)) snprintf(fuel, sizeof fuel, "%.0f", v.v[20]); else strcpy(fuel, "--");
  if (valid(v, 8) && valid(v, 9))
    snprintf(g, sizeof g, "%.2f", sqrt(v.v[8]*v.v[8] + v.v[9]*v.v[9]));
  else strcpy(g, "--");
  homeTile(p, 34, 84, "BOOST", EngineNum(v, kBoost, 1, 14.5037738).s, "psi", 0);
  homeTile(p, 18, 168, "THROTTLE", Num(v, 2, 0).s, "%", 1);
  homeTile(p, 18, 252, "TORQUE", Num(v, 6, 0).s, "Nm", 2);
  homeTile(p, 34, 336, "POWER", Num(v, 7, 0).s, "kW", 3);
  homeTile(p, 866, 84, "OIL TEMP", Num(v, 1, 0).s, "°C", 4);
  homeTile(p, 886, 168, "COOLANT", Num(v, 0, 0).s, "°C", 5);
  homeTile(p, 886, 252, "INTAKE", EngineNum(v, kIat, 0).s, "°C", 6);
  homeTile(p, 866, 336, "OIL PRESS", EngineNum(v, kOilPress, 1).s, "bar", 7);

  const double cx = 600, cy = 246, radius = 183;
  p.ringArc(cx, cy, radius, 145, 395, 0xbcc5cd, 2);
  if (valid(v, 28)) p.ringArc(cx, cy, radius, 145, 145 + 250 * sat(v.v[28] / 260.0), red, 5);
  for (int i = 0; i <= 52; ++i) {
    double a = (145.0 + i * 250.0 / 52.0) * 3.141592653589793 / 180.0;
    double inner = i % 4 == 0 ? 163.0 : 170.0;
    p.thickLine(cx + inner*cos(a), cy + inner*sin(a), cx + 176*cos(a), cy + 176*sin(a), white, i % 4 == 0 ? 2.0 : 1.0);
  }
  for (int i = 0; i <= 13; ++i) {
    double a = (145.0 + i * 250.0 / 13.0) * 3.141592653589793 / 180.0;
    char n[8]; snprintf(n, sizeof n, "%d", i * 20);
    p.text(cx + 145*cos(a), cy + 145*sin(a), n, 15, white);
  }
  p.ringArc(cx, cy, 231, 146, 185, cyan, 5);
  p.ringArc(cx, cy, 231, 185, 215, red, 5);
  p.ringArc(cx, cy, 231, 325, 360, red, 5);
  p.ringArc(cx, cy, 231, 360, 394, cyan, 5);
  p.text(349, 150, "POWER", 15, white);
  p.text(349, 348, "BOOST", 15, white);
  p.text(847, 150, "TORQUE", 15, white);
  p.text(847, 348, "TEMP", 15, white);
  p.text(cx, 244, Num(v, 28, 0).s, 104, white);
  p.text(cx, 292, "km/h", 24, muted);
  p.thickLine(cx + 138 * cos(145.0 * 3.141592653589793 / 180.0),
              cy + 138 * sin(145.0 * 3.141592653589793 / 180.0),
              cx + 180 * cos(145.0 * 3.141592653589793 / 180.0),
              cy + 180 * sin(145.0 * 3.141592653589793 / 180.0), red, 3);
  const char *gears[] = {"--", "N", "R", "P", "D", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8"};
  int gear = valid(v, 4) && v.v[4] >= 1 && v.v[4] <= 12 ? (int)v.v[4] : 0;
  p.text(cx, 359, gears[gear], 44, white);
  p.fillRect(34, 428, 1132, 40, panel);
  p.rectOutline(34, 428, 1132, 40, edge);
  p.text(80, 449, "BATTERY 12V", 15, muted, -1);
  p.text(245, 450, EngineNum(v, kBatteryV, 1).s, 24, white, -1);
  p.text(395, 449, "G-FORCE", 15, muted, -1);
  p.text(525, 450, g, 24, white, -1);
  p.text(690, 449, "FUEL", 15, muted, -1);
  p.text(770, 450, fuel, 24, white, -1);
  p.text(900, 449, "DRIVE", 15, muted, -1);
  p.text(1040, 450, "--", 24, white, -1);
  p.text(305, 450, "V", 15, muted, -1);
  p.text(590, 450, "g", 15, muted, -1);
  p.text(820, 450, "L", 15, muted, -1);
  p.ringArc(600, 246, 590, 164, 196, red, 3);
  p.ringArc(600, 246, 568, -16, 16, red, 3);
}

void drawOther(Canvas &p, const View &v, int page) {
  const char *names[] = {"", "FUEL & TRIP", "PERFORMANCE", "VEHICLE STATUS", "ENGINE DETAILS"};
  shell(p, v, names[page]);
  p.text(58, 80, names[page], 15, white, -1);
  if (page == 1) {
    tile(p, 58, 93, 340, "FUEL LEVEL", Num(v, 20, 1).s, "L");
    tile(p, 440, 93, 340, "RANGE", Num(v, 21, 0).s, "km");
    tile(p, 822, 93, 340, "SPEED", Num(v, 28, 0).s, "km/h");
    tile(p, 58, 200, 340, "TRIP DISTANCE", Num(v, 26, 1).s, "km");
    tile(p, 440, 200, 340, "TRIP FUEL", Num(v, 23, 1).s, "L");
    tile(p, 822, 200, 340, "TRIP AVERAGE", Num(v, 22, 1).s, "L/100");
    tile(p, 58, 307, 340, "LIVE CONSUMPTION", Num(v, 24, 1).s, "L/100");
    tile(p, 440, 307, 340, "IDLE FUEL RATE", Num(v, 25, 1).s, "L/h");
    tile(p, 822, 307, 340, "TRIP TIME", Num(v, 27, 0).s, "min");
    p.text(58, 407, "CONSUMPTION HISTORY  /  10 s intervals", 15, muted, -1);
    for (int i = 0; i < 30; ++i) {
      int x = 58 + i * 37;
      int h = v.historyOk[i] ? (int)(sat(v.history[i] / 20.0) * 42.0) : 0;
      p.fillRect(x, 454 - h, 29, h, i == 29 ? red : white);
    }
    p.fillRect(58, 455, 1110, 1, edge);
  } else if (page == 2) {
    tile(p, 58, 93, 340, "0-100", Num(v, 30, 2).s, "s");
    tile(p, 440, 93, 340, "BEST 0-100", Num(v, 31, 2).s, "s");
    tile(p, 822, 93, 340, "60-100", Num(v, 32, 2).s, "s");
    tile(p, 58, 200, 340, "80-120", Num(v, 33, 2).s, "s");
    tile(p, 440, 200, 340, "100-0", Num(v, 34, 1).s, "m");
    tile(p, 822, 200, 340, "SPEED", Num(v, 28, 0).s, "km/h");
    tile(p, 58, 307, 340, "LIVE TIMER", Num(v, 29, 2).s, "s");
    tile(p, 440, 307, 340, "QUARTER MILE", Num(v, 35, 2).s, "s");
    const char *status = "--";
    if (valid(v, 36)) {
      int s = (int)v.v[36];
      status = s == 1 ? "READY" : (s == 2 ? "RUNNING" : (s == 3 ? "FINISHED" : (s == 4 ? "BRAKING" : "--")));
    }
    tile(p, 822, 307, 340, "RUN STATUS", status, "", cyan);
    p.fillRect(58, 411, 1110, 1, edge);
    p.text(58, 441, "TIMING USES VEHICLE SPEED", 15, muted, -1);
    p.text(1162, 441, "LAST AND BEST RESULTS", 15, muted, 1);
  } else if (page == 3) {
    tile(p, 58, 93, 340, "OUTSIDE", Num(v, 39, 0).s, "°C");
    tile(p, 440, 93, 340, "INSIDE", Num(v, 40, 0).s, "°C");
    tile(p, 822, 93, 340, "EVAPORATOR", Num(v, 41, 0).s, "°C");
    tile(p, 58, 200, 340, "BATTERY SOC", Num(v, 42, 0).s, "%");
    tile(p, 440, 200, 340, "BC FUEL", Num(v, 44, 1).s, "L/100");
    tile(p, 822, 200, 340, "BC SPEED", Num(v, 45, 0).s, "km/h");
    tile(p, 58, 307, 340, "STEERING ANGLE", Num(v, 38, 0).s, "°");
    const char *engine = "--";
    if (valid(v, 43)) {
      int e = (int)v.v[43];
      engine = e == 0 ? "OFF" : (e == 1 ? "STARTING" : (e == 2 ? "RUNNING" : "--"));
    }
    tile(p, 440, 307, 340, "ENGINE", engine, "", cyan);
    char delta[32];
    if (valid(v, 39) && valid(v, 40)) snprintf(delta, sizeof delta, "%.0f", v.v[39] - v.v[40]);
    else strcpy(delta, "--");
    tile(p, 822, 307, 340, "OUTSIDE - INSIDE", delta, "°C");
    p.fillRect(58, 411, 1110, 1, edge);
    p.text(58, 441, "LIVE VEHICLE STATUS", 15, muted, -1);
    p.text(1162, 441, "UNAVAILABLE VALUES SHOW --", 15, muted, 1);
  } else {
    tile(p, 58, 93, 340, "RAIL PRESSURE", EngineNum(v, kRailPress, 1).s, "bar");
    tile(p, 440, 93, 340, "LAMBDA", EngineNum(v, kLambda, 3).s, "ratio");
    tile(p, 822, 93, 340, "AFR", EngineNum(v, kAfr, 2).s, "ratio");
    tile(p, 58, 200, 340, "IGNITION TIMING", EngineNum(v, kTiming, 1).s, "deg");
    tile(p, 440, 200, 340, "SHORT FUEL TRIM", EngineNum(v, kStft, 1).s, "%");
    tile(p, 822, 200, 340, "LONG FUEL TRIM", EngineNum(v, kLtft, 1).s, "%");
    tile(p, 58, 307, 340, "MASS AIR FLOW", EngineNum(v, kMaf, 1).s, "g/s");
    tile(p, 440, 307, 340, "ENGINE LOAD", EngineNum(v, kLoad, 0).s, "%");
    tile(p, 822, 307, 340, "RON ADAPTATION", EngineNum(v, kRon, 1).s, "RON");
    p.fillRect(58, 411, 1110, 1, edge);
    p.text(58, 441, "MINI STATS ENGINE FEED", 15, muted, -1);
    p.text(1162, 441, "UNAVAILABLE VALUES SHOW --", 15, muted, 1);
  }
}
} // namespace z_jcw

#include "../res/jcw-native/race_atlas.inc"

const Glyph *findGlyph(unsigned code, int n) {
  int low = 0, high = (int)(sizeof raceGlyphs / sizeof *raceGlyphs);
  while (low < high) {
    int mid = low + (high - low) / 2;
    const Glyph &g = raceGlyphs[mid];
    if (g.n < n || (g.n == n && g.code < code)) low = mid + 1;
    else if (g.n == n && g.code == code) return &g;
    else high = mid;
  }
  return 0;
}

int glyphMask(const Glyph &g, int x, int y) {
  int i = g.w * y + x, a = raceCov[g.start + i / 2];
  return ((i & 1) ? a & 15 : a >> 4) * 17;
}
} // anonymous namespace

void drawTheme(int theme, int screen, const View &v, unsigned char *rgb) {
  if (!rgb) return;
  if (screenToPage(screen) == 4) {
    releaseCache();
    memset(rgb, 0, (size_t)W * H * 4);
    Canvas detail(rgb);
    z_jcw::drawOther(detail, v, 4);
    return;
  }
  if (theme <= kThemeJcwRing || theme >= kThemeCount) {
    draw(screen, v, rgb);
    return;
  }
  // Free any 2.4 MB JCW Ring 3D backdrop cache when rendering a dead-black motorsport theme.
  releaseCache();
  memset(rgb, 0, (size_t)W * H * 4);
  Canvas p(rgb);
  int page = screenToPage(screen);
  if (theme == kThemeM4Gt4) {
    if (page == 0) gt4::drawP0(p, v);
    else if (page == 1) gt4::drawP1(p, v);
    else if (page == 2) gt4::drawP2(p, v);
    else gt4::drawP3(p, v);
  } else if (theme == kThemeF1Pcu8d) {
    if (page == 0) f1::drawP0(p, v);
    else if (page == 1) f1::drawP1(p, v);
    else if (page == 2) f1::drawP2(p, v);
    else f1::drawP3(p, v);
  } else if (theme == kThemeWrc) {
    if (page == 0) wrc::drawP0(p, v);
    else if (page == 1) wrc::drawP1(p, v);
    else if (page == 2) wrc::drawP2(p, v);
    else wrc::drawP3(p, v);
  } else {
    if (page == 0) z_jcw::drawHome(p, v);
    else z_jcw::drawOther(p, v, page);
  }
}
} // namespace jcw
