Bullet Penetration and Ricochet 3.2.0
===================================

BPR adds real-time, material-aware bullet penetration and ricochets without an
ESP or per-weapon patch requirement.

Requirements
------------
- Fallout 4 1.10.163, 1.10.984, 1.11.221 or 1.11.240
- Matching F4SE and Address Library versions
- Mod Configuration Menu is optional

Fallout 4 1.11.191 is no longer supported.

Installation
------------
Install this archive with a mod manager, replacing the previous BPR version.
Do not install multiple BPR versions together. Armament, Munitions and Caliber
Complex compatibility patches are separate downloads; install only those for
ammunition mods you use.

Features
--------
- Caliber-, projectile-, receiver-, material- and thickness-aware penetration.
- Cumulative damage and power loss through multiple surfaces and ricochets.
- Material- and angle-aware ricochets with configurable chance and variation.
- Separate player/NPC controls, prop ricochet control and continuation limits.
- Repeat-actor protection and safe unknown-ammo/material fallbacks.
- Preserves custom projectile physics, ammunition, weapon and shooter context.
- Native ricochet tracers and vapor trails begin near the impact point.
- Optional hiding of non-laser tracers and vapor trails.

Configuration
-------------
Use MCM or edit these files under the game's Data folder:
  F4SE/Plugins/BPR.ini          Main settings
  F4SE/Plugins/BPR/*.ini       Ammo, material and compatibility layers
  MCM/Settings/BPR.ini         Saved MCM settings

Layer files load alphabetically; later files override earlier files. MCM
changes apply when the Pause menu closes. No save reload is required.
Saved MCM settings override the INI defaults.

Receiver & Visuals contains receiver scaling and the Hide original tracer and
vapor trails toggle. Hiding defaults to On. Native laser beams, explosive
models, muzzle flashes and impact effects are excluded and remain visible.

Material-specific ricochet angles default to On; material-specific power loss
defaults to Off. Penetrations are unlimited by default; ricochets are limited
to two per projectile chain. Zero means unlimited for either limit.

Logging
-------
The MCM Diagnostics page enables lightweight built-in logging. It records
settings, MCM changes and concise impact results, limited to eight impact
lines per second. Logging defaults to Off. Startup information, warnings and
errors remain available.

Log location: Documents/My Games/Fallout4/F4SE/BPR.log

The optional, separately installed BPRDiagnostics companion provides deep
capture for troubleshooting. It is not required for normal play or built-in
logging and can produce large logs.

Save safety
-----------
BPR adds no ESP records or Papyrus scripts. Let active shots finish before
uninstalling.

See CHANGELOG.txt for this release's changes. Required license and third-party
notices are included in Licenses/, COPYRIGHT.md and THIRD_PARTY_NOTICES.md.
