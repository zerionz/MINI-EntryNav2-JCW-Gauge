# Z JCW (EntryNav2)

Z JCW is theme 4 in the native Theme menu. It uses the existing CDS subscriptions. On the home page it shows speed, gear, RPM, throttle, torque, power, G-force, oil and coolant temperature, fuel level, battery state of charge, range, brake contact, and steering angle. Unavailable signals display `--`; Boost, intake temperature, oil pressure, and battery voltage are deliberately absent because this plugin does not subscribe to them.

The new logo is taken from an unmodified 650x650 RGBA PNG supplied at private build time. The plugin reads `z-jcw-logo-source.png` in its own installation folder and draws only the logo region. If that file is absent, the source build uses a simple fallback mark. Do not commit the original branded PNG to this public repository.

For a private EntryNav2 package, pass the local PNG to `toolchain/jcw_arm.py build` with `--logo /path/to/source.png`. The package contains the logo as `GaugeApp/z-jcw-logo-source.png`; `FILES` verifies its size on installation. `--runtime` must point to a private dump of libraries from the target head unit. The runtime and resulting private package must stay outside this repository.

The package changes only the GaugeApp plugin folder. It does not install itself or restart the head unit. Retain the previous plugin folder as a backup before installation.
