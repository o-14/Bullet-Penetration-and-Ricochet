BPRDiagnostics 3.2.0 - optional diagnostics companion
===================================================

Use alongside the matching BPR 3.2.0 release, not instead of it. Supported
Fallout 4 runtimes are 1.10.163, 1.10.984, 1.11.221 and 1.11.240, with matching
F4SE and Address Library versions. Fallout 4 1.11.191 is not supported.

This companion is intended for troubleshooting and testing. It records ray,
projectile, power-transfer and native-visual evidence. It does not change
ballistics and is not needed for normal play or BPR's built-in logging.
Restart the game after installing, removing or changing companion settings.

Files
-----
Log:      Documents/My Games/Fallout4/F4SE/BPRDiagnostics.log
Loader:   Documents/My Games/Fallout4/F4SE/BPRDiagnostics-loader.log
Settings: Data/F4SE/Plugins/BPRDiagnostics.ini

Capture settings
----------------
MaxEvents defaults to 50000. When that budget is reached, capture stops until
the game is restarted. A capped log does not cover later actions or settings
changes. Increase the budget only when a longer capture is needed; the
supported maximum is 1000000 events, and logs can become very large.

ObjectDetails defaults to true for detailed individual-shot investigation.
For automatic weapons or sustained firing, set ObjectDetails=false. This
retains root/endpoint/state, impact, launch and power evidence while omitting
verbose object/controller/lifecycle detail. Intentional omissions are counted
separately from dropped events.

Keep CategoryMask at its default unless asked to capture specific categories.

Limits
------
Capture uses a bounded queue. Any reported dropped events mean the diagnostic
capture is incomplete; they do not mean game projectiles were dropped. Count
all drop notices, not just the final one. Deep diagnostics can affect timing,
so disable or remove the companion when it is not needed.

Events are JSON lines following the startup information. Native visual probes
measure scenegraph objects and transforms; logs alone do not prove how every
rendered pixel appeared. Lifecycle callbacks do not necessarily mean a pooled
visual object was destroyed.

This is not a crash logger and does not replace a compatible crash logger.
The last buffered events may not survive a crash. Include the matching BPR
version and crash log when reporting a problem.
