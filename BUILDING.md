# Building BPR 3.2.0

Use 64-bit Windows, Visual Studio 2022 or newer with C++23 tools and a Windows
SDK, and XMake 3.0 or newer. The source archive includes the actual CommonLibF4,
commonlib-shared and DearModdingUI-API source trees; do not initialize submodules
when using that archive. XMake downloads spdlog 1.16.0 on the first build, so
Internet access is required unless that package is already cached.

Before building, ensure `XSE_FO4_GAME_PATH` and `XSE_FO4_MODS_PATH` are unset in
the build terminal. The upstream build rules can auto-install when these are
set. The commands below build locally; do not run `xmake install` to package BPR.

Run from the extracted source folder:

```powershell
xmake f -p windows -a x64 -m release
xmake build BPR
xmake build BPRDiagnostics
xmake build BPRPolicyTests
.\build\windows\x64\release\BPRPolicyTests.exe
.\tools\build-package.ps1
```

The DLLs and debugging symbols are in `build/windows/x64/release`. The packaging
script creates separate main and optional diagnostic companion ZIPs in `dist`.
It refuses to overwrite an existing release ZIP. To package the complete source:

```powershell
.\tools\build-source-package.ps1
```

No game executable, Address Library database, saves or game data are needed to
compile. Testing in Fallout 4 requires the matching F4SE and Address Library.
The supported runtimes are 1.10.163, 1.10.984, 1.11.221 and 1.11.240.

See `DEPENDENCIES.md` for dependency provenance and `SOURCE-MANIFEST.csv` in the
source archive for SHA256 hashes of the actual included files. A different
compiler/toolchain can produce different binary hashes from the same source.
