# Bullet Penetration and Ricochet

BPR 3.2.0 adds real-time, material-aware penetration and ricochets to Fallout 4.
It is an F4SE plugin with no ESP or per-weapon patch requirement.

## Requirements

- Fallout 4 **1.10.163**, **1.10.984**, **1.11.221** or **1.11.240**
- Matching F4SE and Address Library versions
- Mod Configuration Menu, optional

Fallout 4 1.11.191 is no longer supported.

## Features

- Penetration based on ammunition, projectile profile, receiver configuration,
  material and measured thickness—not total gameplay damage or actor bonuses.
- Cumulative damage and power loss across penetrated surfaces and ricochets.
- Material- and angle-aware ricochets with configurable chance and variation.
- Separate player/NPC controls, prop ricochet control, continuation limits and
  protection against immediately hitting the same actor again.
- Vanilla, DLC and modded ammunition support, with safe unknown-ammo/material
  fallbacks and additive compatibility INIs.
- Preserves the original projectile record, custom flight physics, weapon
  instance, ammunition and shooter attribution on continuations.
- Native ricochet tracers and vapor trails begin near the impact, not the muzzle.
- Optional stock trail hiding; native laser beams, explosive models, muzzle
  flashes and impact effects are excluded from hiding.

Maximum penetration depth is ammo base depth × projectile profile × receiver
modifier × material multiplier. Remaining damage is multiplied by
`clamp(1 - (thickness / maximum depth)^curve, 0, 1)` at each penetrated surface.

## Installation and configuration

Install the main archive with a mod manager, replacing the previous BPR version.
Do not install multiple BPR versions together. Optional Armament, Munitions and
Caliber Complex compatibility patches are separate downloads.

Use MCM or edit:

- `Data/F4SE/Plugins/BPR.ini` — main settings
- `Data/F4SE/Plugins/BPR/*.ini` — ammunition, material and compatibility layers
- `Data/MCM/Settings/BPR.ini` — saved MCM settings

Additional INIs load alphabetically; later files override earlier files. MCM
changes apply when the Pause menu closes; no save reload is required.
Saved MCM settings override the INI defaults.

The **Receiver & Visuals** page contains receiver scaling and stock trail hiding.
Trail hiding defaults to On and does not hide laser beams. Material-specific
ricochet angles default to On; material-specific loss defaults to Off.

BPR adds no ESP records or Papyrus scripts. Let active shots finish before
uninstalling.

## Logging

The MCM **Diagnostics** page enables lightweight `BPR.log` output: settings,
MCM changes and concise impact results, limited to eight impact lines per
second. Logging defaults to Off; startup information, warnings and errors
remain available.

The separately installed, optional **BPRDiagnostics** companion provides deep
ray, projectile and native-visual capture. It is not required for normal play
or built-in logging. See its included README for capture settings and limits.

Logs are written to `Documents/My Games/Fallout4/F4SE/`.

## Source and building

The source archive includes the required dependency sources. See
[BUILDING.md](BUILDING.md) for prerequisites, dependency details and build
commands. See [CHANGELOG.md](CHANGELOG.md) for release changes.

## License and credits

BPR — Copyright © 2026 o14

BPR is licensed under GNU GPL version 3 with the additional permissions stated
in the included `EXCEPTIONS` file.

See `LICENSE`, `EXCEPTIONS`, `COPYRIGHT.md`, `THIRD_PARTY_NOTICES.md` and
`CREDITS.md` for the project and third-party notices.
