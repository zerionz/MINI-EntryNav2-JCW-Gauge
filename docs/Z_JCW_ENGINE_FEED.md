# Z JCW engine feed (EntryNav2)

Z JCW obtains engine values from the separate MINI Stats worker over the local
`/tmp/mini_stats.sock` Unix socket. The worker must support `GET_ENGINE_FEED`
and `RELEASE_ENGINE_FEED`; an older worker leaves these fields as `--`. The
request never changes the MINI Stats page or its polling master switch.

While Z JCW Home or Engine Details is visible, the Gauge client renews the
worker's engine lease and reads a versioned feed on its own thread. Leaving
those pages releases the lease. A crash or interrupted release still expires
the worker lease after 10 seconds. Turning off MINI Stats polling takes
precedence and stops MOST polling. Simulated values are always rejected.

The Home page shows boost in psi, intake temperature in °C, oil pressure in
bar, and the measured 12 V system voltage. Engine Details shows rail
pressure, lambda, AFR, ignition timing, short and long fuel trims, MAF,
engine load, and RON adaptation. Most readings expire after 5 seconds; RON
adaptation expires after 2 minutes. An absent, stale, out-of-range or
unsupported reading displays `--` rather than zero. CDS still supplies the
existing Fuel & Trip, Performance and Vehicle Status pages.

## Deployment order and rollback

The new Gauge package depends on the updated `mini_stats_worker` from the
MINIStats-English build. Keep copies of the installed worker, GaugeApp plugin
folder and MINIStatsApp plugin folder before replacing anything on a car.
Check the head unit's architecture, dynamic dependencies, disk space and
existing installation paths first. The car should be parked with stable power.
No ECU coding, firmware flashing, FSC or CarPlay change is involved.

Install the worker using the MINI Stats deploy instructions, then install the
EntryNav2 GaugeApp package and restart HmiMain3D or the head unit as documented
by each project. Confirm the worker answers `GET_ENGINE_FEED` with `V=1`,
`POLLING=1`, `MOCK=0`, `MOST=1` while Z JCW is visible. Check the Gauge and
MINI Stats logs and verify numbers change plausibly. If the new versions do
not work, restore the saved plugin folders and worker binary, restart their
services and HmiMain3D, then verify the previous versions. Do not use the
uninstaller as a rollback substitute because it removes the app rather than
restoring the previous version.
