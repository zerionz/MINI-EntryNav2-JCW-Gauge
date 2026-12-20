# Z JCW (EntryNav2)

Z JCW is theme 4 in the native Theme menu. Its home layout follows the approved three-gauge concept: RPM bar at the top, central speedometer and gear, four tiles on each side, and a four-field strip at the bottom. It uses the existing CDS subscriptions for speed, gear, RPM, throttle, torque, power, G-force, oil and coolant temperature, fuel level, and battery state of charge. The Boost, intake temperature, oil pressure, and drive mode positions display `--` until verified read-only feeds are added. Battery shows state of charge (%) and fuel shows litres, because this plugin does not have a verified battery voltage or fuel-percentage feed. Nothing is estimated or invented.

The new logo is taken from an unmodified 650x650 RGBA PNG supplied at private build time. The plugin reads `z-jcw-logo-source.png` in its own installation folder and draws only the logo region. If that file is absent, the source build uses a simple fallback mark. Do not commit the original branded PNG to this public repository.

For a private EntryNav2 package, pass the local PNG to `toolchain/jcw_arm.py build` with `--logo /path/to/source.png`. The package contains the logo as `GaugeApp/z-jcw-logo-source.png`; `FILES` verifies its size on installation. `--runtime` must point to a private dump of libraries from the target head unit. The runtime and resulting private package must stay outside this repository.

The package changes only the GaugeApp plugin folder. It does not install itself or restart the head unit. Retain the previous plugin folder as a backup before installation.
