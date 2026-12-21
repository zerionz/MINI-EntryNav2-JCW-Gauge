// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef JCW_DRAW_HPP
#define JCW_DRAW_HPP
namespace jcw {
enum EngineSignal { kBoost, kIat, kOilPress, kBatteryV, kRailPress, kLambda,
  kAfr, kTiming, kStft, kLtft, kMaf, kLoad, kRon, kEngineSignalCount };
// Compact RGBA8888 (transparent background), row stride 1280*4; caller owns 1280*480*4 bytes.
// Use one serialized render thread. No vehicle, graphics or font-library dependencies.
struct View {
  double v[48];
  bool ok[48];
  double history[30];
  bool historyOk[30];
  double engine[kEngineSignalCount];
  bool engineOk[kEngineSignalCount];
};
enum Theme {
  kThemeJcwRing = 0, // JCW 圆环 (default)
  kThemeM4Gt4   = 1, // BMW M4 GT4 (Bosch DDU)
  kThemeF1Pcu8d = 2, // F1 PCU-8D (McLaren Applied)
  kThemeWrc     = 3, // WRC Rally1 (STAGE MODE)
  kThemeZJcw    = 4, // Z JCW
  kThemeCount   = 5
};
// v[37] = monotonic seconds; v[38..45] = Vehicle Status page (steer, tempExt, tempInt, evap, battery %, engStatus, bcFuel, bcSpeed);
// v[46..47] = Engine RPM & session peak RPM (Home page); history = oldest to newest 10-second L/100 km buckets.
void draw(int screen, const View &, unsigned char *rgb);
// Multi-theme dispatcher (0=JCW Ring, 1=BMW M4 GT4, 2=F1 PCU-8D, 3=WRC Rally1, 4=Z JCW).
void drawTheme(int theme, int screen, const View &, unsigned char *rgb);
// Releases the active page's cached static 3D backdrop (~2.4 MB) when hidden or finalizing.
void releaseCache();
} // namespace jcw
#endif
