> **English UI fork:** All four themes, dashboard pages and OPTION menus use English. Visible author footers and credits are removed; upstream licensing and font notices remain intact. Generate native resources with `python3 toolchain/jcw_resources.py /tmp/jcw-resources`; use `toolchain/jcw_arm.py` to build a new ARM package. Original upstream releases do not include these changes.

# MINI EntryNav2 JCW Panoramic Sport Gauge (`MINI-EntryNav2-JCW-Gauge`)

**Language / 语言：** [简体中文](README.md) | [English](README.en.md)

> **If this project helped or inspired you, please consider giving it a Star ⭐!**
>
> **Sister Project**: Looking for native CarPlay turn-by-turn navigation on the factory optical windshield HUD? Check out **[MINI EntryNav2 CarPlay → OEM Optical MOST HUD](https://github.com/cerary/mini-entrynav2-carplay-hud)** — both plugins have been co-tested long-term on the same 2021 MINI F56 JCW with zero conflicts.
>
> **License & Upstream Attribution**: Built on the BMW RHMI `PluginApp` framework glue from [MGD4096/Gauge-App-for-NBTEvo-and-EntryNav2](https://github.com/MGD4096/Gauge-App-for-NBTEvo-and-EntryNav2), this repository **completely rewrites the UI renderer into a concentric native C++ RGBA gauge tailored for MINI F56 JCW, re-calibrates telemetry against live F56 B48 bus captures, hardens background idle/CPU/eMMC load, and introduces an offline Zig + `llvm-ifs` toolchain**. Licensed under **[PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/)** (noncommercial use only — **strictly no commercial use**); compiled glyph atlas follows SIL Open Font License 1.1 (see [res/jcw-native/OFL.txt](res/jcw-native/OFL.txt)).

A native **MINI F56 JCW** sport instrumentation `PluginApp` (`libGaugeApp.so`) running directly inside EntryNav2's `HmiMain3D` process. Reads **26+ live vehicle telemetry fields** straight from BMW's **CDS (Car Data Service)** bus: **zero external hardware, no OBD dongle, and runs natively without occupying CarPlay**.

> **🚗 Vehicle Compatibility & Prerequisites (Read First)**:
> - The concentric arc geometry (`centerX = 542` aligned with the F56 circular display), brake deceleration fusion, B48 fuel pulse factor, steering sign calibration, and 4-page UI were **developed, calibrated, and car-verified on a 2021 MINI F56 JCW (EntryNav2 ARMv7 Linux 3.12.25, firmware `202005181837`, 1280×480 display)**.
> - Extracting head-unit libraries for cross-linking and deploying plugins **strictly requires existing `root` SSH access over ENET** on your EntryNav2 head unit. **This repository does NOT provide any tools, keys, or instructions for unlocking SSH access.**
> - Source-only repository: proprietary OEM libraries (`runtime.tar`, `lib*Framework.A.so`) and companion Android APKs are excluded.

---

## 1. Four Built-in Theme Posters & Real-Vehicle Shots

### 1. Four Built-in Themes (`JCW-1.1.0`, Switchable via `OPTION → 主题风格` · Native `1280×480` C++ Renders)

| Default · JCW Ring (7-Arc 3D Concentric) | Theme 01 · BMW M4 GT4 (Bosch DDU Grid) |
| :---: | :---: |
| ![JCW Ring Theme Poster](docs/images/theme-00-jcw-ring.png) | ![BMW M4 GT4 Theme Poster](docs/images/theme-01-bmw-m4-gt4.png) |

| Theme 02 · F1 PCU-8D (Pure White Formula Grid) | Theme 03 · WRC Rally1 (STAGE MODE) |
| :---: | :---: |
| ![F1 PCU-8D Theme Poster](docs/images/theme-02-f1-pcu-8d.png) | ![WRC Rally1 Theme Poster](docs/images/theme-03-wrc-rally1.png) |

### 2. Real-Vehicle Cockpit Shots (Concentric Arcs Aligned with the MINI LED Ring)

| 01 · Sport Monitor (`JCW Gauge`) | 02 · Fuel & Trip (`油耗与行程`) |
| :---: | :---: |
| ![01 Sport Monitor](docs/images/realcar-01-sport.jpg) | ![02 Fuel & Trip](docs/images/realcar-02-fuel-trip.jpg) |

| 03 · Performance Timer (`性能计时`) | 04 · Vehicle Status (`车辆状态`) |
| :---: | :---: |
| ![03 Performance Timer](docs/images/realcar-03-performance.jpg) | ![04 Vehicle Status](docs/images/realcar-04-vehicle.jpg) |

---

## 2. Key Highlights & Deep Refactoring Over Upstream

### 1. Four Built-in Themes: 3D Concentric JCW Ring + 3 Motorsport Displays (`JCW-1.1.0`)
- **Switchable via `OPTION → 主题风格` (`hmiState 18`, persisted to `settings.txt`)**:
  - **JCW Ring (`JCW 圆环`, default)**: 7-arc symmetric 3D concentric sport monitor centered at MINI F56's physical optical center (`centerX = 542`) — Left 3 arcs (Throttle/Brake, Engine RPM `0–7000`, Gear), Center obsidian G-FORCE dot matrix, Right 4 arcs (Oil, Coolant, Torque, Power) — designed to blend cleanly across ID5 dark and ID6 grey-blue/dark themes.
  - **BMW M4 GT4 (Bosch DDU)**: High-contrast motorsport grid, 14-LED compact top shift bar, 4+4 side status LEDs, and full-width red over-temp alarm banner.
  - **F1 PCU-8D**: Pure black 1px crisp white shared grid, 15-LED (5-5-5) shift bar, 3+3 wing alert LEDs, and full-height `THR`/`BRK` vertical bars.
  - **WRC Rally1**: `STAGE / ROAD` badge, 12 chunky shift blocks, bold 3px white lines, and `184px` green-to-red oversized gear readout.
- **100% Open-Source Compiled Glyph Atlases**: [res/jcw-native/atlas.inc](res/jcw-native/atlas.inc) and [res/jcw-native/race_atlas.inc](res/jcw-native/race_atlas.inc) are pre-rasterized from SIL OFL 1.1 **Noto Sans SC** and **Barlow Condensed Bold** into 4-bit coverage atlases with tabular numerals — zero runtime font dependencies.

### 2. Real-Vehicle Telemetry Calibration on 2021 MINI F56 JCW (B48)
Every sensor mapping was verified and tuned against live F56 EntryNav2 CDS captures:
- **Brake Contact + Longitudinal Deceleration Fusion** ([src/render.cpp](src/render.cpp)): On EntryNav2 F56, `driving.brakeContact` is a coarse contact byte (a light tap jumps straight to `16 / 20 / 23`). We normalize stationary contact and dynamically modulate active braking while moving using real longitudinal deceleration (`0.08g ~ 0.85g`), producing smooth, realistic brake arcs with peak hold.
- **Steering Wheel Angle Sign Calibration** ([src/jcw_draw.cpp](src/jcw_draw.cpp)): BMW CDS `driving.steeringWheel.angle` uses `+left / -right`, whereas canvas rotation is clockwise-positive. Calibrated `kSteerSign = -1.0` so spokes, 12-o'clock red marker, outer blue sweep arc, and `← 左打 / 回正 / 右打 →` labels match real wheel movement 1:1.
- **Cold-Start Oil Placeholder Filtering** ([src/cds_values.hpp](src/cds_values.hpp)): Filters EntryNav2's placeholder `oil = 0` when the oil sensor has not reported yet (avoiding false `0°C` readings).
- **Instant B48 Fuel Consumption + Tank Auto-Calibration** ([src/drive_stats.hpp](src/drive_stats.hpp)): Ships with a sensible B48 default injector pulse factor (`1.0 μL/step`) for immediate live fuel readout from mile zero, while automatically refining calibration against tank-level deltas (≥ 8 L) and persisting to `fuel-cal.txt`.
- **Speed-Derived Longitudinal G Fallback**: Automatically computes smoothed longitudinal acceleration from `driving.speedActual` whenever `driving.acceleration.longitudinal` reports the invalid sentinel `65535.00`.

### 3. Production-Grade Zero-Idle-RAM Architecture (`JCW-1.1.0`)
Because `libGaugeApp.so` runs directly inside `HmiMain3D` on a dual-core Cortex-A15, `JCW-1.1.0` minimizes CPU, RAM, and eMMC impact:
- **Zero-Background Rendering & `0 KB` Idle Render RAM**: Parses both `menuTitle` and `appType` from `hmi.graphicalContext`. Switching to CarPlay, Reverse Camera, OEM menus, `OPTION`, or `MINI Connected` immediately enters `kVisOther` (**0 draws, 0 PNG encodes, 0 Etch IPC**), backs off the timer to **`1000 ms` (1 Hz)**, and frees all on-demand RGBA/PNG/zlib/3D backdrop buffers (`~7.6 MB -> 0 KB`).
- **5 FPS Active Cadence (`200 ms`) + Quantized Dirty-Diff + Cached 3D Backdrop**: Suppresses sub-precision redraws (including threshold-discretized bezel LEDs on secondary motorsport pages); the 3 motorsport themes encode to just `53–75 KB` per frame (~4× lighter than the 3D ring theme).
- **Concurrency & Re-init Hardening**: Persistent `zlib` stream reuse, `pthread_once` process-origin `monoMs()` avoiding 32-bit 24.85-day overflow, per-`Runnable` immutable generation tokens preventing duplicate timer loops on `onFinalize -> onInit`, and strict atomic write error checking.
- **Built-in Safety Guards**: `app-guard` auto-disables after 3 crashes within 120s, and `/var/local/data/GaugeApp/app.disable` provides a zero-uninstall kill switch without touching read-only `/`.

### 4. Reproducible Offline Cross-Build Toolchain (Zig + `llvm-ifs`)
- Compiles ARMv7 hard-float (`arm-linux-gnueabihf.2.15`, `cortex_a15+neon`) directly via [toolchain/jcw_arm.py](toolchain/jcw_arm.py) against your head unit's `runtime.tar` with no legacy Ubuntu 12.04 Docker container required, verifying all **72 strong dynamic imports** (12 BMW framework symbols + `Runnable` vtable) and global RHMI XML ID uniqueness.

---

## 3. Detailed Breakdown of the 4 Pages & Theme Switcher

Accessible under **MINI Connected → JCW Gauge** with full iDrive rotary controller and touchscreen support; press the physical **`OPTION`** button to switch between the 4 pages or open **`主题风格` (`hmiState 18`)** to switch among all 4 built-in themes with persistent memory across restarts:

1. **Page 1 · Sport Monitor (`JCW Gauge`)**: Left 3 arcs for throttle/fused brake + peak, live engine RPM (`0–7000 rpm` with 6500 redline), and gear & shift advisor (`P/R/N/D1–D8`); Center 2D G-Force obsidian dot matrix (live dot, decaying trail, 4-way max G); Right 4 arcs for oil & coolant temperatures (cold/warm/hot ramps + peak ticks), live torque (`0–360 N·m`) + peak, and live power (`0–170 kW`) + peak. Motorsport themes add hardware-style shift LED bars and status annunciators.
2. **Page 2 · Fuel & Trip (`油耗与行程`)**: Live fuel consumption (`L/100km` moving, auto-switches to `L/h` at idle), 5-minute 30-bar fuel history chart, tank level (L), estimated range (km), trip average consumption, fuel consumed (L), trip distance & elapsed time, plus automatic tank-level fuel calibration.
3. **Page 3 · Performance Timer (`性能计时`)**: Live `0–100 km/h` sprint timer with progress halo & best run (with F56 JCW 6.1s factory reference), `60–100 km/h` and `80–120 km/h` rolling acceleration timers, `100–0 km/h` braking distance (m), and `1/4 mile` (400 m) drag timer.
4. **Page 4 · Vehicle Status (`车辆状态`)**: Live 3-spoke steering wheel angle simulator (synced 12-o'clock red marker, outer blue sweep arc, exact degrees, `← 左打 / 回正 / 右打 →`), engine state (Running / Cranking / Off), exterior & interior temperatures (`0.1°C`), A/C evaporator temperature, 12V battery charge % (low-charge alert color), and factory trip-computer average fuel/speed footer.

---

## 4. Installation & Building (Prebuilt Package / Build from Source)

> **⚠️ Safety Rule**: **Never power off the ignition while `/` is mounted `rw`.** Always confirm `ro` in `/proc/mounts` after installing before rebooting.

### Option A: Prebuilt Release Package (No Compilation Required)

End users on a matching head unit can download the latest ready-to-install **`GaugeApp.tar`** directly from **[GitHub Releases](https://github.com/cerary/MINI-EntryNav2-JCW-Gauge/releases/latest)** (includes `install.sh`, `uninstall.sh`, and `FILES` integrity manifest; zero proprietary OEM libraries):

> **⚠️ Firmware Compatibility Note**: The prebuilt package was compiled and car-verified on a **2021 MINI F56 JCW (EntryNav2 1280×480 / firmware `202005181837` / `eglibc 2.15`)**. **If your head unit firmware, hardware variant, or screen resolution differs, building from source (Option B below) against your own head unit's `runtime.tar` is recommended.** `install.sh` also runs an on-unit dynamic linker pre-check before touching `/` and aborts cleanly if any symbol is missing.

**Prerequisites**: ENET cable connected to the vehicle OBD port with head-unit SSH enabled (`169.254.1.0`).

```sh
# 1. Copy the downloaded package to /tmp on the head unit
scp GaugeApp.tar root@169.254.1.0:/tmp/

# 2. SSH into the head unit and install
ssh root@169.254.1.0
cd /tmp && tar -xf GaugeApp.tar
cd /tmp/GaugeApp && sh install.sh

# 3. Verify '/' is back to 'ro' before rebooting
grep ' / ' /proc/mounts
reboot
```

- **Disable without uninstalling**: `touch /var/local/data/GaugeApp/app.disable && reboot`.
- **Uninstall**: run `sh /tmp/GaugeApp/uninstall.sh`, verify `/` is `ro`, then `reboot`.
- **Diagnostics**: `/var/local/data/GaugeApp/gauge-app.log`.

---

### Option B: Build from Source (Recommended for Different Firmware Versions)

#### Host Unit Tests
```bash
make -C tests check
python3 tests/jcw_resource_test.py
```

#### Offline EntryNav2 Cross-Build & ELF Verification
Requires Python 3.9+, [Zig](https://ziglang.org/) (tested `0.17.1`), `llvm-ifs`, `llvm-readelf`, and your own head unit's `runtime.tar`:
```bash
python3 toolchain/jcw_arm.py build  --runtime /path/to/runtime.tar
python3 toolchain/jcw_arm.py verify --runtime /path/to/runtime.tar
python3 tests/accept_jcw_artifact.py dist/EntryNav2/JCW-1280x480/GaugeApp.tar
```
The output package is `dist/EntryNav2/JCW-1280x480/GaugeApp.tar` (install with the same commands as Option A; see [docs/JCW_EntryNav2_build.md](docs/JCW_EntryNav2_build.md) for full details).

---

## 5. Credits & License

- **Upstream & Font Credits**: [MGD4096/Gauge-App-for-NBTEvo-and-EntryNav2](https://github.com/MGD4096/Gauge-App-for-NBTEvo-and-EntryNav2), [Noto Sans SC](https://github.com/notofonts/noto-cjk), and [Barlow Condensed](https://github.com/jpt/barlow) (SIL OFL 1.1).
- **License**: **[PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/)** — personal, educational, and noncommercial use only. **Commercial use is strictly prohibited.**

> **If you like this project, please drop a Star ⭐!**
