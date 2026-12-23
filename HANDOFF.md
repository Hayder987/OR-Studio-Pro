# HANDOFF.md — Live Development State

- **Updated:** 2026-12-23 22:03 (+06:00)
- **Session State:** Production Release **v1.0.0** Complete — Verified Executable, Windows Installer & Portable Deployment Package
- **Current Phase:** Release complete (no pending roadmap tasks)
- **Last Verified Milestone Push:** **M10.1 / v1.0.0 Installer** (pushing now; follows M10 `bcc275c`, M9 `01fe6b1`, M8 `64e4835`, M7 `d243b56`, M6 `6aa3ddf`, M5 `8827e11`, M4 `e36e4d6`, M3 `c3b917a`, M2 `542eb25`, M1 `ce8379d`)

## Verified Release Artifacts (`dist/`, gitignored)
| Artifact | Size | SHA-256 | Verification |
|---|---|---|---|
| `dist/ORStudioPro-Setup-1.0.0-x64.exe` | 31.45 MB | `5319d01d590918fc44dc2bd35bb3bb3cd6b8f86e04392a1537001f89ae3a7273` | Built w/ Inno Setup 6.7.3 (`lzma2/max`); silent install (`exit=0`), clean Qt/MinGW-stripped launch (`exit=0`, `errBytes=0`), `.orsp` CLI open (`exit=0`, `errBytes=0`), silent uninstall (`exit=0`, `dirExistsAfter=False`) |
| `dist/ORStudioPro-1.0.0-win64-portable.zip` | 45.18 MB | `1707be392c4ef561365a1799c3ea68e47e63c370500e25361f0947038e2a1167` | Packaged from `dist/ORStudioPro-portable/` (1,369 files, 113.4 MB) |
| `dist/SHA256SUMS.txt` | — | — | Checksum manifest for both release packages |

## Latest Additions (`M10.1`)
- **`app/main.cpp`:** Added positional `.orsp` project file argument handling (`parser.addPositionalArgument`) so double-clicking an associated `.orsp` file launches directly into the Editor workspace with that project loaded (verified visually via `build/inst-cli-orsp.png` showing `PROJECT CLI_ORSP_QA`).
- **`packaging/ORStudioPro.iss`:** Inno Setup 6.7.3 installer script (`com.hayderali.orstudiopro`, `hayder ali`, v1.0.0, per-user default with dialog override, `or_studio_pro.ico`, Start Menu + optional Desktop shortcut, `HKA` `.orsp` file association, `THIRD_PARTY_NOTICES.md` license screen, clean uninstaller).
- Rebuilt `ORStudioPro.exe` cleanly (0 warnings), re-staged `dist/ORStudioPro-portable/`, compiled real Windows installer `dist/ORStudioPro-Setup-1.0.0-x64.exe`, created `dist/ORStudioPro-1.0.0-win64-portable.zip`.

## Previously Verified Foundation (`M0`–`M10`)
- All phases `P0-01`..`P10-05` Done; 0 branding/TODO/stub hits.
- `build/or_foundation_tests.exe`: **15/15 PASS (13.7 s, 0 failed, 0 skipped)** incl. real `sample-media/` import, filmstrips, waveforms, timeline edits, keyframes, D3D11 color pass, effects/color/subtitles, WASAPI audio, AI scene detect, JSON Control API, and real MP4 export + `ffprobe` verify + re-import.
- Standalone portable launch (Qt/MinGW stripped from `PATH`): D3D11 GT 730 FL `11_0`, `computeSelfTestPassed: true`, **167.3 MB peak RAM**, `exit=0`, `errBytes=0`, visually verified against `upper-ui.png` & `lower-ui-timeline-design.png`.

## Known Distribution Notes
- **Commercial distribution:** Replace external `ffmpeg.exe`/`ffprobe.exe` (excluded from installer/portable by default; located on `PATH`) with an **LGPL** FFmpeg build (no `--enable-gpl`/`--enable-nonfree`), use commercial-licensed Inno Setup / WiX (note Inno Setup 6.7.3 output reports `Non-commercial use only`), and Authenticode-sign the executable and installer before public release.
- **Optional MSI:** `packaging/ORStudioPro.wxs` is ready for WiX Toolset v4 (requires .NET SDK / WiX v4 installed).
- **Sample media limits:** `sample-media/` covers MP4 (H.264, AV1 10-bit), JPG, AVIF, MP3, SRT, VTT; MKV/MOV/AVI/WebM/WAV/FLAC/PNG/TIFF/EXR were not present in `sample-media/`.
