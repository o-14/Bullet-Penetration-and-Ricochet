# BPR 3.2.0 dependencies

The source archive vendors the exact dependency files used by this build.
`SOURCE-MANIFEST.csv` identifies their contents by SHA256. Git internals and
worktree/submodule pointer files are intentionally excluded.

Recorded upstream provenance commits:

| Dependency | Repository | Commit |
| --- | --- | --- |
| CommonLibF4 | https://github.com/Dear-Modding-FO4/commonlibf4 | `2aaefd104754b59b16e435b2859b299bb68dd8a2` |
| commonlib-shared | https://github.com/Dear-Modding-FO4/commonlib-shared | `e30b310a19621ff9f635cf2c456fe633559c1c24` |
| DearModdingUI-API | https://github.com/Dear-Modding-FO4/DearModdingUI-API | `9ddb9a8dacef8c5a116fabd3fe3a453cc446f830` |

These are the recorded development pins, not a claim that the vendored trees
are unmodified upstream checkouts. The included files and manifest are the
authoritative build input. DearModdingUI-API is included by the dependency's
build definition; BPR does not call its API.

XMake resolves spdlog **1.16.0** as a compiled library with `wchar=true` and
`std_format=true`. Its MIT license is in `licenses/spdlog-MIT.txt`.
CommonLib's optional INI, JSON, TOML, Xbyak and random support are disabled in
this build; SimpleIni and fmt are not required by this configuration.

Preserve the included dependency licenses, exceptions and third-party notices.
See `THIRD_PARTY_NOTICES.md`, `LICENSE`, `EXCEPTIONS` and `CREDITS.md`.
