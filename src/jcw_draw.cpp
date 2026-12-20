// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// JCW RGBA8888 software display (1280x480 transparent canvas centered on MINI F56 physical ring).
// Unified 3D CNC metallic-channel & deep smoked-obsidian aesthetic adapting cleanly across:
//   - MINI ID5 dark navy ambient theme
//   - MINI ID6 light cool-grey/cyan radial-glow theme (Lounge/Classic)
//   - MINI ID6 pure black theme (Sport/Dark)
// Caches the active page's static 3D backdrop (~2.4 MB) on demand and frees it via releaseCache() when hidden.
#include "jcw_draw.hpp"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace jcw {
namespace {
typedef unsigned char Byte;
typedef unsigned Color;

const int width = 1280, height = 480, centerX = 542;
const size_t kCanvasBytes = (size_t)width * height * 4;

const Color white     = 0xf6f8fb;
const Color labelCol  = 0xc7d1dc;
const Color unitCol   = 0xadb9c7;
const Color dimCol    = 0xb6c2cf;
const Color red       = 0xff4f4b;
const Color green     = 0x4cd985;
const Color greenText = 0x76f2a6;
const Color gold      = 0xffd36e;
const Color mint      = 0x62d4ad;
const Color ice       = 0x5cccf5;

const double kSteerSign = -1.0; // BMW CDS driving.steeringWheel.angle is +left / -right; canvas angles are +clockwise (right)
const double rad = 0.017453292519943295;

// Single-page on-demand static 3D backdrop cache (serialized by render.cpp drawMutex).
Byte *g_staticBg = 0;
int g_cachedKey = -1;
double g_trailStamp[21][21];
double g_trailPrev = 0.0;
bool g_trailSeen[21][21];

double lo(double a, double b) { return a < b ? a : b; }
double hi(double a, double b) { return a > b ? a : b; }
double sat(double x) { return hi(0.0, lo(1.0, x)); }
double smoothstep(double a, double b, double x) {
  double t = sat((x - a) / (b - a));
  return t * t * (3.0 - 2.0 * t);
}
bool valid(const View &v, int i) { return v.ok[i] && v.v[i] > -1e12 && v.v[i] < 1e12; }

Color mix(Color a, Color b, double f) {
  unsigned out = 0;
  f = sat(f);
  for (int n = 0; n <= 16; n += 8) {
    int x = (a >> n) & 255, y = (b >> n) & 255;
    out |= unsigned(x + (y - x) * f + 0.5) << n;
  }
  return out;
}

Color scaleCol(Color c, double f) {
  unsigned out = 0;
  for (int n = 0; n <= 16; n += 8) {
    int x = (int)(((c >> n) & 255) * f + 0.5);
    if (x < 0) x = 0;
    if (x > 255) x = 255;
    out |= unsigned(x) << n;
  }
  return out;
}

// Packed 4-bit coverage glyphs, generated offline. See provenance below.
struct Glyph {
  unsigned code;
  int n, w, h, x, y, adv, start;
};
const Glyph *glyph(unsigned c, int n);
int mask(const Glyph &, int, int);

unsigned decode(const char *&p) {
  unsigned c = (Byte)*p++;
  if (c < 128) return c;
  int n = c >= 240 ? 3 : c >= 224 ? 2 : 1;
  c &= (1 << (6 - n)) - 1;
  while (n-- && (*p & 0xc0) == 0x80)
    c = (c << 6) | ((Byte)*p++ & 63);
  return c;
}

struct Canvas {
  Byte *rgb;
  int cx, cy, top, bottom;
  Canvas(Byte *data, int x, int y) : rgb(data), cx(x), cy(y), top(0), bottom(height) {}

  void pix(int x, int y, Color c, int a) {
    if (a <= 0 || x < 0 || x >= width || y < top || y >= bottom) return;
    if (a > 255) a = 255;
    Byte *p = rgb + 4 * (y * width + x);
    if (a >= 255 || p[3] == 0) {
      p[0] = (Byte)((c >> 16) & 255);
      p[1] = (Byte)((c >> 8) & 255);
      p[2] = (Byte)(c & 255);
      p[3] = (Byte)a;
      return;
    }
    int sa = a, da = p[3], inv = 255 - sa;
    int outA = sa + (da * inv + 127) / 255;
    if (outA <= 0) return;
    for (int j = 0; j < 3; ++j) {
      int sc = (c >> (16 - 8 * j)) & 255;
      p[j] = (Byte)((sc * sa * 255 + p[j] * da * inv) / (outA * 255));
    }
    p[3] = (Byte)outA;
  }

  void arc(double r, double a, double b, Color c, double w, int alpha = 255) {
    if (a == b || alpha <= 0) return;
    if (b < a) { double t = a; a = b; b = t; }
    if (b - a > 180.001) {
      double m = (a + b) * 0.5;
      arc(r, a, m, c, w, alpha);
      arc(r, m, b, c, w, alpha);
      return;
    }
    const double sa = sin(a * rad), ca = cos(a * rad), sb = sin(b * rad), cb = cos(b * rad);
    const double ri = r - w * 0.5, ro = r + w * 0.5;
    for (int y = (int)hi(top, floor(cy - ro - 1)); y < (int)lo(bottom, ceil(cy + ro + 1)); ++y) {
      double dy = y + 0.5 - cy, Y = dy * dy;
      if (Y >= (ro + 0.5) * (ro + 0.5)) continue;
      int outer = (int)ceil(sqrt((ro + 0.5) * (ro + 0.5) - Y));
      int inner = (int)floor(sqrt(hi(0.0, (ri - 0.5) * (ri - 0.5) - Y)));
      for (int side = 0; side < 2; ++side) {
        int start = side ? inner : -outer, end = side ? outer : -inner;
        for (int i = start; i < end; ++i) {
          double dx = i + 0.5, q = dx * dx + Y;
          double edge = lo(dy * ca - dx * sa, dx * sb - dy * cb);
          if (edge <= -0.5) continue;
          double f = lo(edge, lo((q - ri * ri) / (2.0 * ri), (ro * ro - q) / (2.0 * ro))) + 0.5;
          pix(cx + i, y, c, (int)(alpha * sat(f)));
        }
      }
    }
  }

  // Smooth elliptical feathered scrim (zero hard corners)
  void softEllipseScrim(double ex, double ey, double rx, double ry, int maxAlpha) {
    int y0 = (int)hi(top, floor(ey - ry)), y1 = (int)lo(bottom, ceil(ey + ry));
    int x0 = (int)hi(0, floor(ex - rx)), x1 = (int)lo(width, ceil(ex + rx));
    for (int y = y0; y < y1; ++y) {
      double ny = (y + 0.5 - ey) / ry;
      double ny2 = ny * ny;
      if (ny2 >= 1.0) continue;
      for (int x = x0; x < x1; ++x) {
        double nx = (x + 0.5 - ex) / rx;
        double d2 = nx * nx + ny2;
        if (d2 >= 1.0) continue;
        double t = 1.0 - d2;
        int a = (int)(maxAlpha * t * t + 0.5);
        if (a > 0) pix(x, y, 0x04070c, a);
      }
    }
  }

  // Subtle smoked-glass band behind labels between concentric arcs (feathered radially & at left bezel).
  void labelScrim(double rInner, double rOuter, int side, int maxAlpha = 88) {
    const double pad = 11.0;
    const double ri = hi(1.0, rInner - pad), ro = rOuter + pad;
    const double rMid = 0.5 * (rInner + rOuter), halfSpan = 0.5 * (rOuter - rInner);
    for (int y = top; y < bottom; ++y) {
      double dy = y + 0.5 - cy, Y = dy * dy;
      if (Y >= ro * ro) continue;
      int outer = (int)ceil(sqrt(ro * ro - Y));
      int inner = (int)floor(sqrt(hi(0.0, ri * ri - Y)));
      int start = side > 0 ? inner : -outer;
      int end   = side > 0 ? outer : -inner;
      double vFade = smoothstep(0.0, 26.0, (double)y) * smoothstep(0.0, 26.0, (double)(height - 1 - y));
      for (int i = start; i < end; ++i) {
        int px = cx + i;
        if (px < 0 || px >= width) continue;
        double dx = i + 0.5;
        double d = sqrt(dx * dx + Y);
        double distFromMid = fabs(d - rMid);
        if (distFromMid >= halfSpan + pad) continue;
        double radFade = 1.0 - smoothstep(halfSpan - 8.0, halfSpan + pad, distFromMid);
        double leftFade = px < 22 ? smoothstep(2.0, 22.0, (double)px) : 1.0;
        int a = (int)(maxAlpha * radFade * leftFade * (0.55 + 0.45 * vFade) + 0.5);
        if (a > 0) pix(px, y, 0x05090f, a);
      }
    }
  }

  // 3D Recessed Machined Track Channel with unified top-directional metallic chamfer.
  void arcChannel(double r, double a, double b, double tw) {
    if (a == b) return;
    if (b < a) { double t = a; a = b; b = t; }
    if (b - a > 180.001) {
      double m = (a + b) * 0.5;
      arcChannel(r, a, m, tw);
      arcChannel(r, m, b, tw);
      return;
    }
    const double sa = sin(a * rad), ca = cos(a * rad), sb = sin(b * rad), cb = cos(b * rad);
    const double shadowW = 7.0;
    const double ri = r - tw * 0.5, ro = r + tw * 0.5;
    const double riS = ri - shadowW, roS = ro + shadowW;
    for (int y = (int)hi(top, floor(cy - roS - 1)); y < (int)lo(bottom, ceil(cy + roS + 1)); ++y) {
      double dy = y + 0.5 - cy, Y = dy * dy;
      if (Y >= (roS + 0.5) * (roS + 0.5)) continue;
      int outer = (int)ceil(sqrt((roS + 0.5) * (roS + 0.5) - Y));
      int inner = (int)floor(sqrt(hi(0.0, (riS - 0.5) * (riS - 0.5) - Y)));
      double topLight = sat(0.54 - dy / (height * 0.92));
      double edgeShade = 0.72 + 0.28 * (smoothstep(0.0, 14.0, (double)y) * smoothstep(0.0, 14.0, (double)(height - 1 - y)));
      for (int side = 0; side < 2; ++side) {
        int start = side ? inner : -outer, end = side ? outer : -inner;
        for (int i = start; i < end; ++i) {
          int px = cx + i;
          if (px < 0 || px >= width) continue;
          double dx = i + 0.5;
          double edge = lo(dy * ca - dx * sa, dx * sb - dy * cb);
          if (edge <= -1.0) continue;
          double angCov = sat(edge + 0.5);
          double d = sqrt(dx * dx + Y);
          if (d < ri - 0.5) {
            double t = sat(1.0 - (ri - d) / shadowW);
            int saPix = (int)(78.0 * t * t * angCov);
            if (saPix > 0) pix(px, y, 0x020509, saPix);
          } else if (d > ro + 0.5) {
            double t = sat(1.0 - (d - ro) / shadowW);
            int saPix = (int)(84.0 * t * t * angCov);
            if (saPix > 0) pix(px, y, 0x020509, saPix);
          } else {
            double radCov = sat(lo(d - ri, ro - d) + 0.5);
            double cov = angCov * radCov;
            double u = sat((d - ri) / tw);
            Color c;
            int alpha = 224;
            if (u < 0.075) {
              double f = u / 0.075;
              Color innerLip = mix(0x05080c, 0x26313e, 0.28 * topLight);
              c = mix(innerLip, 0x10161e, f);
              alpha = 238;
            } else if (u > 0.925) {
              double rimF = (u - 0.925) / 0.075;
              double peak = sin(rimF * 3.14159265);
              Color rimHi = mix(0x3a4654, 0x99acc2, pow(topLight, 0.8));
              c = mix(0x161d26, rimHi, pow(peak, 0.65));
              alpha = 226;
            } else {
              double innerShadow = exp(-((u - 0.08) * (u - 0.08)) / 0.025);
              double outerBounce = exp(-((u - 0.72) * (u - 0.72)) / 0.09);
              Color troughCol = mix(0x111720, 0x222c38, outerBounce * (0.45 + 0.55 * topLight));
              troughCol = mix(troughCol, 0x090d13, innerShadow * 0.62);
              c = troughCol;
              alpha = 218;
            }
            if (edgeShade < 0.999) c = scaleCol(c, edgeShade);
            pix(px, y, c, (int)(alpha * cov + 0.5));
          }
        }
      }
    }
  }

  // 3D Domed Light-Guide Fill Bar recessed inside the channel + optional tapered end caps.
  void arcDomedFill(double r, double a, double b, Color col, double tw, int alpha = 255, bool softCaps = false) {
    if (a == b || alpha <= 0) return;
    if (b < a) { double t = a; a = b; b = t; }
    if (b - a > 180.001) {
      double m = (a + b) * 0.5;
      arcDomedFill(r, a, m, col, tw, alpha, false);
      arcDomedFill(r, m, b, col, tw, alpha, false);
      return;
    }
    const double sa = sin(a * rad), ca = cos(a * rad), sb = sin(b * rad), cb = cos(b * rad);
    const double inset = 2.4;
    const double w = tw - inset * 2.0;
    const double ri = r - w * 0.5, ro = r + w * 0.5;
    const double glowW = 4.2;
    const double riG = ri - glowW, roG = ro + glowW;
    const Color darkCol = scaleCol(col, 0.56);
    const Color midCol  = scaleCol(col, 0.94);
    const Color hiCol   = mix(col, 0xffffff, 0.34);

    for (int y = (int)hi(top, floor(cy - roG - 1)); y < (int)lo(bottom, ceil(cy + roG + 1)); ++y) {
      double dy = y + 0.5 - cy, Y = dy * dy;
      if (Y >= (roG + 0.5) * (roG + 0.5)) continue;
      int outer = (int)ceil(sqrt((roG + 0.5) * (roG + 0.5) - Y));
      int inner = (int)floor(sqrt(hi(0.0, (riG - 0.5) * (riG - 0.5) - Y)));
      double edgeShade = 0.78 + 0.22 * (smoothstep(0.0, 12.0, (double)y) * smoothstep(0.0, 12.0, (double)(height - 1 - y)));
      for (int side = 0; side < 2; ++side) {
        int start = side ? inner : -outer, end = side ? outer : -inner;
        for (int i = start; i < end; ++i) {
          int px = cx + i;
          if (px < 0 || px >= width) continue;
          double dx = i + 0.5;
          double edgeA = dy * ca - dx * sa;
          double edgeB = dx * sb - dy * cb;
          double edge = lo(edgeA, edgeB);
          if (edge <= -1.0) continue;
          double angCov = sat(edge + 0.5);
          double capShade = 1.0;
          if (softCaps) {
            double endDist = lo(edgeA, edgeB);
            angCov = smoothstep(-0.5, 4.5, endDist);
            capShade = 0.72 + 0.28 * smoothstep(0.0, 9.0, endDist);
          }
          double d = sqrt(dx * dx + Y);
          if (d < ri - 0.5 || d > ro + 0.5) {
            double dist = d < ri ? (ri - d) : (d - ro);
            double t = sat(1.0 - dist / glowW);
            int ga = (int)(40.0 * t * t * angCov * (alpha / 255.0));
            if (ga > 0) pix(px, y, col, ga);
          } else {
            double radCov = sat(lo(d - ri, ro - d) + 0.5);
            double cov = angCov * radCov;
            double u = sat((d - ri) / w);
            double dome = sin(u * 3.14159265);
            double spec = exp(-((u - 0.36) * (u - 0.36)) / 0.042);
            Color c = mix(darkCol, midCol, pow(dome, 0.52));
            c = mix(c, hiCol, spec * 0.62);
            double rim = exp(-((u - 0.14) * (u - 0.14)) / 0.008);
            c = mix(c, 0xffffff, rim * 0.15);
            c = scaleCol(c, edgeShade * capShade);
            pix(px, y, c, (int)(alpha * cov + 0.5));
          }
        }
      }
    }
  }

  // Recessed 3D Metallic Indicator Needle strictly contained inside the channel.
  void channelNeedle(double r, double angleDeg, double tw) {
    const double halfLen = tw * 0.5 - 2.2;
    mark(r, angleDeg, -halfLen, halfLen, 0x04070b, 9.5, 130);
    mark(r, angleDeg, -halfLen, halfLen, 0x04070b, 5.8, 210);
    mark(r, angleDeg, -halfLen + 0.8, halfLen - 0.8, 0xe8eff7, 3.2, 255);
    mark(r, angleDeg, -halfLen + 2.0, halfLen - 2.0, 0xffffff, 1.5, 255);
  }

  // Clean Deep Smoked Obsidian Dial Well + Precision Directional Metallic Bezel (zero foggy haze rings).
  void drawDialWell(double R) {
    const double shadowOut = 20.0;
    const double rMax = R + shadowOut;
    for (int y = (int)hi(top, floor(cy - rMax - 1)); y < (int)lo(bottom, ceil(cy + rMax + 1)); ++y) {
      double dy = y + 0.5 - cy, Y = dy * dy;
      if (Y >= rMax * rMax) continue;
      int halfX = (int)ceil(sqrt(rMax * rMax - Y));
      for (int i = -halfX; i <= halfX; ++i) {
        int px = cx + i;
        if (px < 0 || px >= width) continue;
        double dx = i + 0.5;
        double d = sqrt(dx * dx + Y);
        if (d >= rMax) continue;

        if (d > R + 1.8) {
          double t = sat(1.0 - (d - (R + 1.8)) / (shadowOut - 1.8));
          int a = (int)(86.0 * t * t * t);
          if (a > 0) pix(px, y, 0x020408, a);
        } else if (d > R - 2.0) {
          double topLight = sat(0.5 - dy / (2.0 * R));
          double bezelU = (d - (R - 2.0)) / 3.8;
          double ridge = sin(bezelU * 3.14159265);
          Color hiMetal = mix(0x2a3340, 0xbccce0, pow(topLight, 0.85));
          Color loMetal = mix(0x0b0f15, 0x3e4b5b, topLight);
          Color c = mix(loMetal, hiMetal, pow(ridge, 0.65));
          if (bezelU > 0.78) {
            c = mix(c, 0x04070b, (bezelU - 0.78) / 0.22);
          }
          double cov = sat(lo(d - (R - 2.0), (R + 1.8) - d) + 0.5);
          pix(px, y, c, (int)(242.0 * cov));
        } else {
          double rn = d / (R - 2.0);
          double ny = dy / R;
          Color base = mix(0x0d1117, 0x05070b, smoothstep(0.0, 1.0, rn * rn));
          double topRimShadow = smoothstep(0.62, 1.0, rn) * smoothstep(0.20, -0.82, ny);
          base = mix(base, 0x020306, topRimShadow * 0.85);
          double rimDark = smoothstep(0.88, 1.0, rn);
          base = mix(base, 0x020306, rimDark * 0.78);
          int alpha = (int)(216.0 + 24.0 * smoothstep(0.60, 1.0, rn) + 0.5);
          if (alpha > 242) alpha = 242;
          pix(px, y, base, alpha);
        }
      }
    }
  }

  void mark(double r, double a, double l, double h, Color c, double w, int alpha = 255) {
    double co = cos(a * rad), si = sin(a * rad);
    double x = cx + (r + (l + h) * 0.5) * co, y = cy + (r + (l + h) * 0.5) * si;
    double ex = fabs(co) * (h - l) * 0.5 + fabs(si) * w * 0.5 + 1;
    double ey = fabs(si) * (h - l) * 0.5 + fabs(co) * w * 0.5 + 1;
    for (int j = (int)(y - ey); j <= y + ey; ++j)
      for (int i = (int)(x - ex); i <= x + ex; ++i) {
        double dx = i + 0.5 - x, dy = j + 0.5 - y;
        double f = lo((h - l) * 0.5 - fabs(dx * co + dy * si), w * 0.5 - fabs(dy * co - dx * si));
        pix(i, j, c, (int)(alpha * sat(f + 0.5)));
      }
  }

  void rect(double x0, double y0, double w, double h, Color c, int alpha = 255) {
    int ix0 = (int)floor(x0), iy0 = (int)floor(y0);
    int ix1 = (int)ceil(x0 + w), iy1 = (int)ceil(y0 + h);
    for (int j = iy0; j < iy1; ++j)
      for (int i = ix0; i < ix1; ++i)
        pix(i, j, c, alpha);
  }

  void dot(double x, double y, double r, Color c, int alpha = 255) {
    for (int j = (int)(y - r - 1); j <= y + r + 1; ++j)
      for (int i = (int)(x - r - 1); i <= x + r + 1; ++i) {
        double dx = i + 0.5 - x, dy = j + 0.5 - y;
        pix(i, j, c, (int)(alpha * sat(r + 0.5 - sqrt(dx * dx + dy * dy))));
      }
  }

  // Crisp pure-white 3D bead for live G-force indicator.
  void glowDot(double x, double y, double r, Color coreCol, Color haloCol) {
    const double haloW = 5.5;
    const double R = r + haloW;
    for (int j = (int)(y - R - 1); j <= y + R + 1; ++j)
      for (int i = (int)(x - R - 1); i <= x + R + 1; ++i) {
        double dx = i + 0.5 - x, dy = j + 0.5 - y;
        double d = sqrt(dx * dx + dy * dy);
        if (d > R) continue;
        if (d > r + 0.4) {
          double t = sat(1.0 - (d - r) / haloW);
          pix(i, j, haloCol, (int)(92.0 * t * t * t));
        } else {
          double cov = sat(r + 0.5 - d);
          double rn = d / r;
          Color c = mix(coreCol, 0xd8dee6, rn * rn * rn * 0.22);
          pix(i, j, c, (int)(255.0 * cov));
        }
      }
  }

  void drawTextRaw(double x, double y, const char *s, int n, Color c, double rotation, int alphaScale) {
    int len = 0;
    for (const char *p = s; *p;) {
      const Glyph *g = glyph(decode(p), n);
      if (g) len += g->adv;
    }
    int pen = -len / 2;
    double co = cos(rotation * rad), si = sin(rotation * rad);
    while (*s) {
      const Glyph *g = glyph(decode(s), n);
      if (!g) continue;
      int left = pen + g->x, topG = g->y;
      pen += g->adv;
      if (!rotation) {
        for (int j = 0; j < g->h; ++j)
          for (int i = 0; i < g->w; ++i) {
            int m = (mask(*g, i, j) * alphaScale) / 255;
            if (m > 0) pix((int)(x + 0.5) + left + i, (int)(y + 0.5) + topG + j, c, m);
          }
      } else {
        int m = g->w + g->h + 3;
        for (int j = -m; j <= m; ++j)
          for (int i = -m; i <= m; ++i) {
            int u = (int)floor(i * co + j * si - left + 0.5);
            int v = (int)floor(-i * si + j * co - topG + 0.5);
            if (u >= 0 && u < g->w && v >= 0 && v < g->h) {
              int ma = (mask(*g, u, v) * alphaScale) / 255;
              if (ma > 0) pix((int)(x + 0.5) + i, (int)(y + 0.5) + j, c, ma);
            }
          }
      }
    }
  }

  void text(double x, double y, const char *s, int n, Color c = white, double rotation = 0, int shadowA = 165) {
    if (shadowA > 0) {
      drawTextRaw(x, y + 1.5, s, n, 0x020408, rotation, shadowA);
    }
    drawTextRaw(x, y, s, n, c, rotation, 255);
  }
};

struct Number {
  char s[48];
  Number(const View &v, int i, int precision, const char *unit = "") {
    if (valid(v, i)) {
      double x = v.v[i];
      double eps = 0.5;
      for (int k = 0; k < precision; ++k) eps *= 0.1;
      if (x < 0.0 && -x < eps) x = 0.0;
      snprintf(s, sizeof s, "%.*f%s", precision, x, unit);
    } else
      strcpy(s, "—");
  }
};

Color temp(int k, double t) {
  const int stops[2][6] = {{60, 70, 85, 108, 115, 120}, {60, 70, 90, 115, 125, 135}};
  // Crisp ice-blue cold start -> vivid green normal -> amber/red hot
  const unsigned cols[] = {0x6bc7ff, 0x5cccf5, 0x4cd985, 0x4cd985, 0xffb347, 0xff4b44};
  for (int i = 1; i < 6; ++i)
    if (t <= stops[k][i]) {
      double f = sat((t - stops[k][i - 1]) / (stops[k][i] - stops[k][i - 1]));
      return mix(cols[i - 1], cols[i], f * f * (3.0 - 2.0 * f));
    }
  return cols[5];
}

// B48 JCW RPM color curve: ice-blue idle/cruise -> cyan-mint -> amber -> redline (>=6200)
Color rpmCol(double rpm) {
  const double stops[5] = {800, 3200, 4800, 5800, 6500};
  const unsigned cols[5] = {0x5cccf5, 0x58d4be, 0xf2c852, 0xff8c42, 0xff4b44};
  if (rpm <= stops[0]) return cols[0];
  for (int i = 1; i < 5; ++i) {
    if (rpm <= stops[i]) {
      double f = sat((rpm - stops[i - 1]) / (stops[i] - stops[i - 1]));
      return mix(cols[i - 1], cols[i], f * f * (3.0 - 2.0 * f));
    }
  }
  return cols[4];
}

double sweep(double r) { return asin(lo(0.95, 222.0 / (r + 24.0))) / rad; }

// Dynamic fill + optional redline + scale ticks + recessed needle + peak jewel (static channel already cached).
void gaugeDynamic(Canvas &p, const View &v, int id, int peak, double r, int side, bool pedal, double full, Color col,
                  double hot, bool ticksInside = false) {
  const double tw = 32.0;
  double m = side < 0 ? 180.0 : 0.0;
  double h = sweep(r);
  // side=+1: normal up=-1, brake down=+1; side=-1: normal/throttle up=+1, brake down=-1
  double dir = (id == 3) ? (double)side : (double)(-side);
  double a = pedal ? m : m - dir * h;
  double b = m + dir * h;
  double edge = asin(lo(0.995, (height * 0.5 + 12.0) / (r - tw * 0.5))) / rad;

  if (valid(v, id) && v.v[id] > 0.0) {
    double frac = sat(v.v[id] / full);
    if (frac >= 0.005) {
      double endA = v.v[id] >= full ? m + dir * edge : a + (b - a) * frac;
      p.arcDomedFill(r, pedal ? a : m - dir * edge, endA, col, tw);
    }
  }
  double tickSign = ticksInside ? -1.0 : 1.0;
  if (hot > 0.0) {
    double hotR = r + tickSign * (tw * 0.5 + 2.6);
    p.arc(hotR, a + (b - a) * hot, b, red, 5.2, 46);
    p.arc(hotR, a + (b - a) * hot, b, red, 2.4, 245);
  }
  for (int i = 0; i <= 8; ++i) {
    bool major = (i % 2 == 0);
    double t0 = tickSign * (tw * 0.5 + 1.0);
    double t1 = tickSign * (tw * 0.5 + (major ? 4.2 : 2.6));
    p.mark(r, a + (b - a) * i / 8.0, lo(t0, t1), hi(t0, t1),
           major ? 0xe5ecf4 : 0x9aa8b8, major ? 1.2 : 1.0, major ? 205 : 140);
  }
  if (valid(v, id)) {
    double t = a + (b - a) * sat(v.v[id] / full);
    p.channelNeedle(r, t, tw);
  }
  if (valid(v, peak) && v.v[peak] > 0.0) {
    double tp = a + (b - a) * sat(v.v[peak] / full);
    double p0 = tickSign * (tw * 0.5 + 2.0), p1 = tickSign * (tw * 0.5 + 8.6);
    p.mark(r, tp, lo(p0, p1), hi(p0, p1), 0x05080c, 4.8, 185);
    p.mark(r, tp, lo(p0, p1), hi(p0, p1), gold, 2.6, 255);
  }
}

void watermark(Canvas &p) {
}

// ---- Page 0: Home (7-Arc Symmetric Sport Monitor) -------------------------------------------------------------------
// Left 3: R3=496 Throttle/Brake (top/bottom wedges) | R2=384 RPM (0..7000) | R1=270 Gear (mirrored)
// Center: G-FORCE clean obsidian dial (R=214, full pure-white dot matrix)
// Right 4: R1=270 Oil | R2=384 Coolant | R3=496 Torque | R4=608 Power
void buildHomeStatic(Canvas &p) {
  const double tw = 32.0;
  p.top = 0;
  p.bottom = height;

  // Smoked-glass inter-ring backing bands (80..82px clear channels) + top/bottom left corner wedges
  p.labelScrim(402, 478, -1, 90);
  p.labelScrim(288, 366, -1, 92);
  p.labelScrim(288, 366,  1, 92);
  p.labelScrim(402, 478,  1, 92);
  p.labelScrim(514, 590,  1, 90);
  p.labelScrim(626, 708,  1, 86);
  p.softEllipseScrim(36, 40, 44, 34, 112);
  p.softEllipseScrim(36, height - 40, 44, 34, 112);

  // All 7 concentric 3D CNC recessed track channels: Left 3 (496/384/270) + Right 4 (270/384/496/608)
  const double radiiL[3] = {496.0, 384.0, 270.0};
  for (int i = 0; i < 3; ++i) {
    double e = asin(lo(0.995, (height * 0.5 + 12.0) / (radiiL[i] - tw * 0.5))) / rad;
    p.arcChannel(radiiL[i], 180.0 - e, 180.0 + e, tw);
  }
  const double radiiR[4] = {270.0, 384.0, 496.0, 608.0};
  for (int i = 0; i < 4; ++i) {
    double e = asin(lo(0.995, (height * 0.5 + 12.0) / (radiiR[i] - tw * 0.5))) / rad;
    p.arcChannel(radiiR[i], -e, e, tw);
  }
  // Horizontal divider notch at 180° (9 o'clock) separating Throttle (top) & Brake (bottom) on Left Ring 3
  p.mark(496.0, 180.0, -14.5, 14.5, 0x05080c, 2.8, 225);
  p.mark(496.0, 180.0, -13.0, 13.0, 0x6c7d90, 1.2, 175);

  // Static titles & units — all 6 midline columns share exact horizontal baselines (cy-36 / cy+2 / cy+38)
  p.text(36, 24,          "Throttle",   15, greenText);
  p.text(36, height - 52, "Brake",   15, 0xff928e);
  p.text(p.cx - 440, p.cy - 36, "RPM",   15, labelCol);
  p.text(p.cx - 440, p.cy + 38, "rpm",    12, unitCol);
  p.text(p.cx - 327, p.cy - 36, "Gear",   15, labelCol);

  p.text(p.cx + 327, p.cy - 36, "Oil",   15, labelCol);
  p.text(p.cx + 327, p.cy + 38, "°C",     12, unitCol);
  p.text(p.cx + 440, p.cy - 36, "Coolant", 15, labelCol);
  p.text(p.cx + 440, p.cy + 38, "°C",     12, unitCol);
  p.text(p.cx + 552, p.cy - 36, "Torque",   15, labelCol);
  p.text(p.cx + 552, p.cy + 38, "N·m",    12, unitCol);
  p.text(p.cx + 664, p.cy - 36, "Power",   15, labelCol);
  p.text(p.cx + 664, p.cy + 38, "kW",     12, unitCol);

  // Central clean obsidian dial well + directional metallic bezel + full circular pure-white dot matrix
  p.drawDialWell(214.0);
  const double radius = 168.0, grid = 15.6;
  for (int j = -10; j <= 10; ++j)
    for (int i = -10; i <= 10; ++i) {
      double x = i * grid, y = j * grid, d = sqrt(x * x + y * y);
      if (d > radius) continue;
      double falloff = 1.0 - 0.68 * pow(d / radius, 1.35);
      double tx1 = x / 62.0, ty1 = (y + 122.0) / 15.0;
      double tx2 = x / 38.0, ty2 = (y + 96.0) / 14.0;
      double textMask = hi(exp(-(tx1 * tx1 + ty1 * ty1) * 1.8), exp(-(tx2 * tx2 + ty2 * ty2) * 1.8));
      double dotAlpha = (42.0 + 118.0 * falloff) * (1.0 - 0.55 * textMask);
      p.dot(p.cx + x, p.cy + y, 1.85, 0xffffff, (int)(dotAlpha + 0.5));
    }

  // Inner quadrant brackets
  const int ends[] = {306, 344, 16, 74, 106, 164, 196, 234};
  for (int i = 0; i < 8; i += 2) {
    p.arc(200.0, ends[i], ends[i + 1], 0xc8d2dd, 2.4, 175);
    p.mark(200.0, ends[i], -8.0, 0.0, 0xc8d2dd, 2.2, 175);
    p.mark(200.0, ends[i + 1], -8.0, 0.0, 0xc8d2dd, 2.2, 175);
  }

  // Static G-FORCE header with tight dark cushion & 1px 4-way soft outline
  p.softEllipseScrim(p.cx, p.cy - 122, 66, 14, 155);
  p.softEllipseScrim(p.cx, p.cy - 96, 42, 13, 160);
  const double ox[4] = {-1.0, 1.0, 0.0, 0.0}, oy[4] = {0.0, 0.0, -1.0, 1.0};
  for (int k = 0; k < 4; ++k) p.drawTextRaw(p.cx + ox[k], p.cy - 122 + oy[k], "G - F O R C E", 18, 0x030508, 0, 170);
  p.text(p.cx, p.cy - 122, "G - F O R C E", 18, 0xffffff, 0, 210);
}

void drawHomeDynamic(Canvas &p, const View &v) {
  static const Color palette[] = {0x6bb8ff, 0x56d0eb, 0x4adbb8, 0x8ad96e,
                                  0xebc659, 0xf2a35c, 0xc092e8, 0x9997f5};
  const double tw = 32.0;
  p.top = 0;
  p.bottom = height;

  // Left Ring 3 (R=496): Split Throttle (top green) / Brake (bottom red), inner ticks, no redline
  gaugeDynamic(p, v, 2, 16, 496.0, -1, true, 100.0, green, 0.0, true);
  gaugeDynamic(p, v, 3, 17, 496.0, -1, true,   1.0, red,   0.0, true);

  // Left Ring 2 (R=384): Engine RPM (0..7000 rpm, 6500 redline)
  double rpmVal = valid(v, 46) ? v.v[46] : 0.0;
  gaugeDynamic(p, v, 46, 47, 384.0, -1, false, 7000.0, rpmCol(rpmVal), 6500.0 / 7000.0);

  // Left Ring 1 (R=270): Gear dynamic highlight capsule & ticks (mirrored cleanly to left!)
  int gear = valid(v, 4) && v.v[4] >= 1 && v.v[4] <= 12 ? (int)v.v[4] : 0;
  const char *names[] = {"—", "N", "R", "P", "D", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8"};
  Color gearBarCol = gear >= 5   ? palette[gear - 5]
                   : gear == 3   ? 0x58687c
                   : gear == 2   ? 0xe06d5e
                   : gear        ? 0x629fb8
                                 : 0x3b4450;
  Color gearTextCol = gear >= 5  ? palette[gear - 5]
                    : gear == 2  ? 0xff8577
                    : gear       ? 0xf0f5fa
                                 : labelCol;
  double gEdge = asin(lo(0.995, (height * 0.5 + 12.0) / (270.0 - tw * 0.5))) / rad;
  double gSweep = sweep(270.0);
  if (gear >= 5) {
    p.arcDomedFill(270.0, 180.0 - gEdge, 180.0 + gEdge, scaleCol(gearBarCol, 0.58), tw, 138, false);
    double a = 180.0 - gSweep * (1.0 - 2.0 * (gear - 5) / 7.0);
    p.arcDomedFill(270.0, a - 7.5, a + 7.5, gearBarCol, tw, 255, true);
    p.channelNeedle(270.0, a, tw);
  } else if (gear >= 1) {
    p.arcDomedFill(270.0, 180.0 - 13.0, 180.0 + 13.0, gearBarCol, tw, 235, true);
  }
  for (int i = 0; i <= 7; ++i) {
    double a = 180.0 - gSweep * (1.0 - 2.0 * i / 7.0);
    bool active = (gear >= 5 && (gear - 5) == i);
    p.mark(270.0, a, tw * 0.5 + 1.0, tw * 0.5 + (active ? 5.2 : 3.4),
           active ? white : 0x9aa8b8, active ? 2.0 : 1.0, active ? 245 : 130);
  }

  // Right Rings 1..4: Oil (270), Coolant (384), Torque (496), Power (608)
  gaugeDynamic(p, v, 1, 15, 270.0, 1, false, 150.0, temp(1, valid(v, 1) ? v.v[1] : 0.0), 0.9);
  gaugeDynamic(p, v, 0, 14, 384.0, 1, false, 130.0, temp(0, valid(v, 0) ? v.v[0] : 0.0), 120.0 / 130.0);
  gaugeDynamic(p, v, 6, 18, 496.0, 1, false, 360.0, 0xe87c6c, 0.87);
  gaugeDynamic(p, v, 7, 19, 608.0, 1, false, 170.0, 0xc3d0dc, 0.87);

  // Dynamic numeric readouts — Left side
  p.text(34, 52, Number(v, 2, 0, "%").s, 20, white);
  bool braking = valid(v, 3) && v.v[3] > 0.0;
  p.text(36, height - 24, valid(v, 3) ? (braking ? "ON" : "OFF") : "—", 20, braking ? 0xffa6a2 : white);

  // 29px RPM keeps 4 digits (e.g. 6500) generous & clean between R3 and R2
  p.text(p.cx - 440, p.cy + 2, Number(v, 46, 0).s, 29, white);
  p.text(p.cx - 327, p.cy + 2, names[gear], 35, gearTextCol);
  int hint = valid(v, 5) && v.v[5] == 1 ? 1 : valid(v, 5) && v.v[5] == 2 ? 2 : 0;
  p.text(p.cx - 327, p.cy + 38, hint == 1 ? "SHIFT UP" : hint == 2 ? "SHIFT DOWN" : "—", 17, hint ? gold : unitCol);

  // Dynamic numeric readouts — Right side
  p.text(p.cx + 327, p.cy + 2, Number(v, 1, 0).s, 35, white);
  p.text(p.cx + 440, p.cy + 2, Number(v, 0, 0).s, 35, white);
  p.text(p.cx + 552, p.cy + 2, Number(v, 6, 0).s, 35, white);
  p.text(p.cx + 664, p.cy + 2, Number(v, 7, 0).s, 35, white);

  // G-force live trail overlay (only heated dots draw per frame; static pure-white dots are already cached!)
  const double radius = 168.0, grid = 15.6;
  bool live = valid(v, 8) && valid(v, 9), clock = valid(v, 37);
  double now = clock ? v.v[37] : 0, dx = 0, dy = 0, g = 0;
  if (!clock || now < g_trailPrev) memset(g_trailSeen, 0, sizeof g_trailSeen);
  g_trailPrev = now;
  if (live) {
    double x = v.v[8], y = v.v[9];
    g = sqrt(x * x + y * y);
    double scale = radius / hi(1.5, g);
    dx = -x * scale;
    dy = y * scale;
    if (clock) {
      int i = (int)floor(dx / grid + 0.5) + 10, j = (int)floor(dy / grid + 0.5) + 10;
      if (i >= 0 && i < 21 && j >= 0 && j < 21) {
        g_trailSeen[j][i] = true;
        g_trailStamp[j][i] = now;
      }
    }
  }
  for (int j = -10; j <= 10; ++j)
    for (int i = -10; i <= 10; ++i) {
      if (!g_trailSeen[j + 10][i + 10]) continue;
      // Aligned with render.cpp kFadeMs = 4000 ms so trail fades cleanly to 0 before redraw stops.
      double f = sat(1.0 - (now - g_trailStamp[j + 10][i + 10]) / 4.0);
      if (f <= 0.01) continue;
      double x = i * grid, y = j * grid;
      if (sqrt(x * x + y * y) > radius) continue;
      if (f > 0.05) p.dot(p.cx + x, p.cy + y, 3.8 + 1.4 * f, 0xff5a64, (int)(56.0 * f));
      p.dot(p.cx + x, p.cy + y, 1.85 + 1.35 * f, mix(0xffffff, 0xff6b72, f), (int)(160.0 + 95.0 * f));
    }

  // 4-direction G MAX arc labels
  for (int i = 0; i < 4; ++i) {
    char s[50];
    snprintf(s, sizeof s, "%s%s", Number(v, 10 + i, 2).s, i == 0 ? "g MAX" : "");
    int n = 0;
    const char *q = s;
    while (*q) { decode(q); ++n; }
    q = s;
    for (int j = 0; j < n; ++j) {
      const char *start = q;
      decode(q);
      char one[5] = {0};
      memcpy(one, start, q - start);
      double a = -90.0 + i * 90.0 + (i == 2 ? -1.0 : 1.0) * (j - (n - 1) * 0.5) * 2.9;
      p.text(p.cx + 190.0 * cos(a * rad), p.cy + 190.0 * sin(a * rad), one, 14,
             i == 0 ? 0xf0f4f8 : 0xd2dbe5, a + (i == 2 ? -90.0 : 90.0), 150);
    }
  }
  char magnitude[48];
  if (live) snprintf(magnitude, sizeof magnitude, "%.2f g", g);
  else strcpy(magnitude, "—");
  const double ox[4] = {-1.0, 1.0, 0.0, 0.0}, oy[4] = {0.0, 0.0, -1.0, 1.0};
  for (int k = 0; k < 4; ++k) p.drawTextRaw(p.cx + ox[k], p.cy - 96 + oy[k], magnitude, 17, 0x030508, 0, 175);
  p.text(p.cx, p.cy - 96, magnitude, 17, 0xedf3f9, 0, 200);
  if (live) {
    p.glowDot(p.cx + dx, p.cy + dy, 6.8, 0xffffff, 0xffffff);
  }
}

// ---- Secondary Pages (1: Trip, 2: Performance, 3: Vehicle Status) ---------------------------------------------------
void buildSecondaryBaseStatic(Canvas &p) {
  const double tw = 42.0;
  p.top = 0;
  p.bottom = height;

  p.labelScrim(456, 542, -1, 84);
  p.labelScrim(310, 410, -1, 90);
  p.labelScrim(310, 410,  1, 90);
  p.labelScrim(456, 558,  1, 84);

  const double radii[2] = {434.0, 286.0};
  for (int i = 0; i < 2; ++i) {
    double e = asin(lo(0.995, (height * 0.5 + 12.0) / (radii[i] - tw * 0.5))) / rad;
    p.arcChannel(radii[i], 180.0 - e, 180.0 + e, tw);
    p.arcChannel(radii[i], -e, e, tw);
  }

  p.drawDialWell(208.0);
  p.arc(185.0, 0, 360, 0x2c3642, 3.0, 200);
  for (int j = 0; j < 60; ++j) {
    int l = j % 5 ? 2 : 5;
    p.mark(174.0, j * 6.0, -l, l, j % 5 ? 0x647282 : 0xeef3f8, j % 5 ? 1.0 : 2.0, j % 5 ? 175 : 235);
  }
  p.softEllipseScrim(p.cx, height - 20, 178, 22, 128);
  watermark(p);
}

void bandRangeDynamic(Canvas &p, const View &v, int id, int side, double r, double loV, double hiV, Color col) {
  const double tw = 42.0;
  int m = side < 0 ? 180 : 0;
  double h = asin(lo(0.95, 222.0 / (r + 24.0))) / rad;
  double e = asin(lo(0.995, (height * 0.5 + 12.0) / (r - tw * 0.5))) / rad;
  double a = m + side * h, b = m - side * h;

  if (valid(v, id)) {
    double f = sat((v.v[id] - loV) / (hiV - loV));
    double t = a + (b - a) * f;
    if (f > 0.005)
      p.arcDomedFill(r, m + side * e, f >= 1.0 ? m - side * e : t, col, tw);
    p.channelNeedle(r, t, tw);
  }
}

void bandDynamic(Canvas &p, const View &v, int id, int side, double r, double full, Color col) {
  bandRangeDynamic(p, v, id, side, r, 0.0, full, col);
}

void buildTripStatic(Canvas &p) {
  buildSecondaryBaseStatic(p);
  p.text(p.cx - 498, p.cy - 46, "Fuel", 18, labelCol);
  p.text(p.cx - 498, p.cy + 48, "L",       15, unitCol);
  p.text(p.cx - 360, p.cy - 46, "Range", 18, labelCol);
  p.text(p.cx - 360, p.cy + 48, "km",      15, unitCol);
  p.text(p.cx + 360, p.cy - 46, "Trip average", 18, labelCol);
  p.text(p.cx + 360, p.cy + 48, "L/100 km",15, unitCol);
  p.text(p.cx + 506, p.cy - 46, "Fuel used", 18, labelCol);
  p.text(p.cx + 506, p.cy + 48, "L",       15, unitCol);
  p.text(p.cx, p.cy - 120, "FUEL  /  TRIP", 16, mint);
  p.text(p.cx, p.cy - 82,  "Consumption", 23, white);
  p.text(p.cx, p.cy + 82,  "Last 5 minutes", 13, dimCol);
  p.rect(p.cx - 75, p.cy + 131, 150, 1, 0x4c5a6a, 140);
}

void drawTripDynamic(Canvas &p, const View &v) {
  bandDynamic(p, v, 20, -1, 434, 44,  mix(0xf1a14f, 0x56d1a4, valid(v, 20) ? (v.v[20] - 5) / 12 : 0));
  bandDynamic(p, v, 21, -1, 286, 600, mix(0xeeb05c, 0x62d0be, valid(v, 21) ? (v.v[21] - 60) / 130 : 0));
  bandDynamic(p, v, 22,  1, 286, 16,  mix(0x66cfbc, 0xebaa62, valid(v, 22) ? (v.v[22] - 7) / 6 : 0));
  bandDynamic(p, v, 23,  1, 434, 44,  0x76b4de);

  p.text(p.cx - 498, p.cy + 2, Number(v, 20, 0).s, 43, white);
  p.text(p.cx - 360, p.cy + 2, Number(v, 21, 0).s, 43, white);
  p.text(p.cx + 360, p.cy + 2, Number(v, 22, 1).s, 43, white);
  p.text(p.cx + 506, p.cy + 2, Number(v, 23, 1).s, 43, white);

  bool idle = !valid(v, 24) && valid(v, 25);
  int rate = idle ? 25 : 24;
  p.text(p.cx, p.cy - 16, Number(v, rate, 1).s, 73, white);
  p.text(p.cx, p.cy + 38, idle ? "L/h" : "L/100 km", 20, dimCol);
  for (int i = 0; i < 30; ++i)
    if (v.historyOk[i] && v.history[i] >= 0 && v.history[i] < 1e12) {
      int h = (int)(1 + 30 * sat(v.history[i] / 20));
      for (int y = p.cy + 130 - h; y < p.cy + 130; ++y) {
        double t = (double)(p.cy + 130 - y) / hi(1.0, (double)h);
        Color bc = i == 29 ? white : mix(scaleCol(mint, 0.62), mint, t);
        for (int x = 0; x < 3; ++x)
          p.pix(p.cx - 74 + 5 * i + x, y, bc, 255);
      }
    }
  char time[32] = "—", footer[128];
  if (valid(v, 27) && v.v[27] >= 0 && v.v[27] < 1e8) {
    int m = (int)v.v[27];
    snprintf(time, sizeof time, "%02d:%02d", m / 60, m % 60);
  }
  snprintf(footer, sizeof footer, "Trip %s / Time %s", Number(v, 26, 1, " km").s, time);
  p.text(p.cx, height - 20, footer, 17, 0xdce4ee);
  if (valid(v, rate)) {
    double endA = 138.0 + 264.0 * sat(v.v[rate] / (idle ? 4.0 : 20.0));
    p.arc(185.0, 138.0, endA, mint, 9.0, 50);
    p.arc(185.0, 138.0, endA, mint, 4.2, 255);
  }
}

void buildPerfStatic(Canvas &p) {
  buildSecondaryBaseStatic(p);
  p.text(p.cx - 498, p.cy - 46, "60–100",     18, labelCol);
  p.text(p.cx - 498, p.cy + 48, "s  ·  km/h", 15, unitCol);
  p.text(p.cx - 360, p.cy - 46, "80–120",     18, labelCol);
  p.text(p.cx - 360, p.cy + 48, "s  ·  km/h", 15, unitCol);
  p.text(p.cx + 360, p.cy - 46, "100-0 BRAKE", 18, labelCol);
  p.text(p.cx + 360, p.cy + 48, "m",          15, unitCol);
  p.text(p.cx + 506, p.cy - 46, "1/4 mile",     18, labelCol);
  p.text(p.cx + 506, p.cy + 48, "s",          15, unitCol);
  p.text(p.cx, p.cy - 118, "JCW  /  PERFORMANCE", 15, 0xff756c);
  p.text(p.cx, p.cy - 66,  "0–100 km/h", 29, white);
  p.text(p.cx, height - 19, "0-100 reference: 6.1 s / not a measured result", 14, 0xd4dde7);
}

void drawPerfDynamic(Canvas &p, const View &v) {
  bandDynamic(p, v, 32, -1, 434, 8,  0x6bcad6);
  bandDynamic(p, v, 33, -1, 286, 10, 0x68ace3);
  bandDynamic(p, v, 34,  1, 286, 60, 0xe5946c);
  bandDynamic(p, v, 35,  1, 434, 24, 0xb79ee0);

  p.text(p.cx - 498, p.cy + 2, Number(v, 32, 1).s, 43, white);
  p.text(p.cx - 360, p.cy + 2, Number(v, 33, 1).s, 43, white);
  p.text(p.cx + 360, p.cy + 2, Number(v, 34, 1).s, 35, white);
  p.text(p.cx + 506, p.cy + 2, Number(v, 35, 1).s, 35, white);

  int status = valid(v, 36) && v.v[36] >= 0 && v.v[36] < 5 ? (int)v.v[36] : 0;
  bool running = status == 2 && valid(v, 29);
  bool showLast = !running && status > 1 && valid(v, 30);
  const char *state = running ? "Timing" : showLast ? "Last result" : status ? "Ready" : "No data";
  p.text(p.cx, p.cy + 8, running ? Number(v, 29, 1).s : showLast ? Number(v, 30, 1).s : "—", 76, white);
  char line[80];
  snprintf(line, sizeof line, "%s  /  s", state);
  p.text(p.cx, p.cy + 62, line, 16, dimCol);
  snprintf(line, sizeof line, "Best %s", Number(v, 31, 1, " s").s);
  p.text(p.cx, p.cy + 110, line, 23, valid(v, 31) ? 0xffd276 : dimCol);
  if (running && valid(v, 28)) {
    double endA = -90.0 + 360.0 * sat(v.v[28] / 100.0);
    p.arc(185.0, -90.0, endA, 0xff6259, 9.0, 54);
    p.arc(185.0, -90.0, endA, 0xff6259, 4.2, 255);
  }
}

Color extTempCol(double t) {
  if (t <= 10) return mix(0x5ab9f5, 0x64d0b8, (t + 10) / 20.0);
  if (t <= 28) return mix(0x64d0b8, 0xe8b55d, (t - 10) / 18.0);
  return mix(0xe8b55d, 0xee6d5c, (t - 28) / 14.0);
}
Color intTempCol(double t) {
  if (t <= 22) return mix(0x5ec6e6, 0x68c9a3, (t - 10) / 12.0);
  return mix(0x68c9a3, 0xe9ae5c, (t - 22) / 14.0);
}
Color evapCol(double t) {
  if (t <= 12) return mix(0x3ec5ff, 0x5cc8f0, (t - 2) / 10.0);
  return mix(0x5cc8f0, 0x7c97b2, (t - 12) / 18.0);
}
Color batCol(double b) {
  if (b <= 50) return mix(0xef5a52, 0xe8a84f, (b - 25) / 25.0);
  if (b <= 75) return mix(0xe8a84f, 0x57d18c, (b - 50) / 25.0);
  return 0x57d18c;
}

void buildVehicleStatic(Canvas &p) {
  buildSecondaryBaseStatic(p);
  p.mark(185.0, -90.0, -5.0, 5.0, white, 2.5);
  p.text(p.cx - 498, p.cy - 46, "Outside", 18, labelCol);
  p.text(p.cx - 498, p.cy + 48, "°C",      15, unitCol);
  p.text(p.cx - 360, p.cy - 46, "Cabin", 18, labelCol);
  p.text(p.cx - 360, p.cy + 48, "°C",      15, unitCol);
  p.text(p.cx + 360, p.cy - 46, "Evaporator",   18, labelCol);
  p.text(p.cx + 360, p.cy + 48, "°C",      15, unitCol);
  p.text(p.cx + 506, p.cy - 46, "12V battery", 18, labelCol);
  p.text(p.cx + 506, p.cy + 48, "%",       15, unitCol);
  p.text(p.cx, p.cy - 98, "JCW  /  VEHICLE", 15, ice);
  p.text(p.cx, p.cy - 66, "Steering angle", 20, 0xe2e9f0);
}

void drawVehicleDynamic(Canvas &p, const View &v) {
  bandRangeDynamic(p, v, 39, -1, 434, -20.0, 50.0, valid(v, 39) ? extTempCol(v.v[39]) : 0x333a41);
  bandRangeDynamic(p, v, 40, -1, 286,   0.0, 50.0, valid(v, 40) ? intTempCol(v.v[40]) : 0x333a41);
  bandRangeDynamic(p, v, 41,  1, 286,   0.0, 45.0, valid(v, 41) ? evapCol(v.v[41])    : 0x333a41);
  bandRangeDynamic(p, v, 42,  1, 434,   0.0,100.0, valid(v, 42) ? batCol(v.v[42])     : 0x333a41);

  bool hasSteer = valid(v, 38);
  double steer = hasSteer ? kSteerSign * v.v[38] : 0.0;
  Color rimCol = hasSteer ? 0x3e4b5b : 0x262e38;
  Color spokeCol = hasSteer ? 0x343f4d : 0x1f252e;
  p.arc(148.0, 0, 360, 0x05080d, 15.0, 140);
  p.arc(148.0, 0, 360, rimCol, 11.0, 235);
  p.arc(148.0, 0, 360, 0x6c7d91, 1.5, hasSteer ? 190 : 90);
  p.mark(131.0, steer + 0.0,   -12, 13, spokeCol, 12, 225);
  p.mark(131.0, steer + 180.0, -12, 13, spokeCol, 12, 225);
  p.mark(131.0, steer + 82.0,  -12, 13, spokeCol, 7, 225);
  p.mark(131.0, steer + 98.0,  -12, 13, spokeCol, 7, 225);
  p.arc(148.0, -90 + steer - 4.5, -90 + steer + 4.5, hasSteer ? red : 0x693437, 12.0, 255);

  if (hasSteer && fabs(steer) >= 1.0) {
    double sweepDeg = 165.0 * sat(fabs(steer) / 500.0);
    double endA = steer < 0 ? (-90.0 - sweepDeg) : (-90.0 + sweepDeg);
    p.arc(185.0, -90.0, endA, ice, 10.0, 52);
    p.arc(185.0, -90.0, endA, ice, 5.0, 255);
    p.mark(185.0, endA, -5.5, 5.5, white, 3.0, 255);
  }

  p.text(p.cx - 498, p.cy + 2, Number(v, 39, 1).s, 35, white);
  p.text(p.cx - 360, p.cy + 2, Number(v, 40, 1).s, 35, white);
  p.text(p.cx + 360, p.cy + 2, Number(v, 41, 0).s, 43, white);
  p.text(p.cx + 506, p.cy + 2, Number(v, 42, 0).s, 43, white);

  char degBuf[32];
  if (hasSteer) snprintf(degBuf, sizeof degBuf, "%.0f°", fabs(steer));
  else strcpy(degBuf, "—");
  p.text(p.cx + (hasSteer ? 8 : 0), p.cy - 4, degBuf, 73, hasSteer ? white : dimCol);

  const char *dirTxt = "EPS standby";
  Color dirCol = dimCol;
  if (hasSteer) {
    if (fabs(steer) < 2.0) { dirTxt = "CENTER"; dirCol = 0x7ad6b0; }
    else if (steer < 0)    { dirTxt = "LEFT"; dirCol = ice; }
    else                   { dirTxt = "RIGHT"; dirCol = ice; }
  }
  p.text(p.cx, p.cy + 48, dirTxt, 20, dirCol);

  const char *engTxt = "Engine —";
  Color engCol = dimCol;
  if (valid(v, 43) && v.v[43] >= 0.0 && v.v[43] <= 20.0) {
    int st = (int)(v.v[43] + 0.5);
    if (st == 2)      { engTxt = "Engine RUNNING"; engCol = greenText; }
    else if (st == 1) { engTxt = "Engine STARTING"; engCol = gold; }
    else              { engTxt = "Engine OFF"; engCol = dimCol; }
  }
  p.text(p.cx, p.cy + 84, engTxt, 17, engCol);

  char fFuel[32] = "—", fSpd[32] = "—", footer[128];
  if (valid(v, 44)) snprintf(fFuel, sizeof fFuel, "%.1f L/100km", v.v[44]);
  if (valid(v, 45)) snprintf(fSpd,  sizeof fSpd,  "%.1f km/h", v.v[45]);
  snprintf(footer, sizeof footer, "Avg fuel %s / Avg speed %s", fFuel, fSpd);
  p.text(p.cx, height - 20, footer, 14, 0xdce4ee);
}

void buildStaticPage(int key, Byte *dst) {
  memset(dst, 0, kCanvasBytes);
  Canvas p(dst, centerX, height / 2);
  if (key == 0)      buildHomeStatic(p);
  else if (key == 1) buildTripStatic(p);
  else if (key == 2) buildPerfStatic(p);
  else if (key == 3) buildVehicleStatic(p);
}

bool prepareBackdrop(int key, Byte *rgb) {
  if (!g_staticBg) {
    g_staticBg = (Byte *)malloc(kCanvasBytes);
    g_cachedKey = -1;
  }
  if (!g_staticBg) {
    // OOM fallback: render static backdrop directly into destination buffer.
    buildStaticPage(key, rgb);
    return true;
  }
  if (g_cachedKey != key) {
    buildStaticPage(key, g_staticBg);
    g_cachedKey = key;
  }
  memcpy(rgb, g_staticBg, kCanvasBytes);
  return true;
}
} // anonymous namespace

void releaseCache() {
  if (g_staticBg) {
    free(g_staticBg);
    g_staticBg = 0;
  }
  g_cachedKey = -1;
  memset(g_trailSeen, 0, sizeof g_trailSeen);
}

void draw(int screen, const View &v, unsigned char *rgb) {
  if (!rgb) return;
  int key = (screen == 0 || screen == 10) ? 0
          : (screen == 2 || screen == 15) ? 1
          : (screen == 3 || screen == 16) ? 2
          : (screen == 4 || screen == 17) ? 3
                                          : -1;
  if (key < 0) {
    memset(rgb, 0, kCanvasBytes);
    return;
  }
  prepareBackdrop(key, rgb);
  Canvas p(rgb, centerX, height / 2);
  if (key == 0)      drawHomeDynamic(p, v);
  else if (key == 1) drawTripDynamic(p, v);
  else if (key == 2) drawPerfDynamic(p, v);
  else               drawVehicleDynamic(p, v);
}

namespace {
#include "../res/jcw-native/atlas.inc"
const Glyph *glyph(unsigned code, int n) {
  int low = 0, high = sizeof glyphs / sizeof *glyphs;
  while (low < high) {
    int mid = low + (high - low) / 2;
    const Glyph &g = glyphs[mid];
    if (g.n < n || (g.n == n && g.code < code))
      low = mid + 1;
    else if (g.n == n && g.code == code)
      return &g;
    else
      high = mid;
  }
  return 0;
}
int mask(const Glyph &g, int x, int y) {
  int i = g.w * y + x, a = coverage[g.start + i / 2];
  return ((i & 1) ? a & 15 : a >> 4) * 17;
}
} // namespace
} // namespace jcw
