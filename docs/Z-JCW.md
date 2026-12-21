# Z JCW (EntryNav2)

Z JCW is theme 4 in the native Theme menu. Its home layout follows the approved three-gauge concept: RPM bar at the top, central speedometer and gear, four tiles on each side, and a four-field strip at the bottom. It uses the existing CDS subscriptions for speed, gear, RPM, throttle, torque, power, G-force, oil and coolant temperature, fuel level, and battery state of charge. The Boost, intake temperature, oil pressure, and drive mode positions display `--` until verified read-only feeds are added. Battery shows state of charge (%) and fuel shows litres, because this plugin does not have a verified battery voltage or fuel-percentage feed. Nothing is estimated or invented.

The Fuel & Trip, Performance, and Vehicle Status pages use three rows of tiles. Fuel & Trip also plots the existing 10-second consumption history. Performance includes the live timer, quarter-mile result, and run status. Vehicle Status includes steering angle, engine status, and the outside-minus-inside temperature derived from the two measured temperatures. A missing value displays as unavailable.

The new logo comes from the committed 650x650 RGBA PNG at `res/z-jcw-logo-source.png`. The plugin reads `z-jcw-logo-source.png` in its own installation folder and draws only the logo region. If that file is absent, the source build uses a simple fallback mark.

`toolchain/jcw_arm.py build` includes the committed logo by default; `--logo` can override it. The package contains the logo as `GaugeApp/z-jcw-logo-source.png`; `FILES` verifies its size on installation. `--runtime` must point to a private dump of libraries from the target head unit. The runtime and resulting private package must stay outside this repository.

The package changes only the GaugeApp plugin folder. It does not install itself or restart the head unit. Retain the previous plugin folder as a backup before installation.
