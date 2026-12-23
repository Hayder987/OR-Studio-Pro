# HANDOFF.md — Live Development State

- **Updated:** 2026-12-23 21:41 (+06:00)
- **Session State:** Production Release Complete — **OR Studio Pro v1.0.0** (`P0-01`..`P10-05` all Done)
- **Current Phase:** Release complete (no pending roadmap tasks)
- **Last Verified Milestone Push:** **M10 / v1.0.0** (pushing now; follows M9 `01fe6b1`, M8 `64e4835`, M7 `d243b56`, M6 `6aa3ddf`, M5 `8827e11`, M4 `e36e4d6`, M3 `c3b917a`, M2 `542eb25`, M1 `ce8379d`)

## Completed & Verified Production Release (`v1.0.0`)
- **M0–M9:** Foundation, D3D11 compute backend + WARP fallback, SQLite/`.orsp`, UI shell & timeline matching reference images, `MediaManager` (FFprobe, thumbnails, filmstrips, waveforms, proxies), Timeline engine + keyframes + compound clips, `PlaybackController` + D3D11 color pass, `EffectRegistry`, `ColorEngine` (`.cube` LUT, scopes, wheels), `SubtitleCodec` (SRT/VTT), `AudioEngine` (WASAPI, meters, FX, voiceover), `AiAnalyzer` (scene/silence + honest Whisper probe), `AppControlApi`, `AgentTerminalManager`, `ExportEngine` (runtime HW encoder probe, full render graph, queue) & `ExportDialog`.
- **M10 (`P10-01`..`P10-05`, Done):**
  - **Version bumped to `1.0.0`** in `CMakeLists.txt`, `core/AppInfo.h`, and `resources/app.rc` (`FILEVERSION 1,0,0,0`, `ProductName: OR Studio Pro`, `CompanyName: hayder ali`).
  - **QA & Branding Audit (`P10-01`):** 0 hits for `HDR Studio`, `TODO`, `FIXME`, `STUB`, `connect in Phase`, or `not yet implemented` across all QML/C++ files. `or_foundation_tests.exe` **15/15 PASS (13.7 s, 0 failed, 0 skipped)** incl. real export MP4 & re-import.
  - **Performance & Memory Tuning (`P10-02`):**
    - Deferred `AgentTerminalManager` initial PowerShell tab creation from `Component.onCompleted` to `onOpened` (avoids idle child shell process on app boot).
    - Bounded `%LOCALAPPDATA%\ORStudioPro\cache\preview\` disk cache to **300 files / 200 MB** (oldest pruned first) in `PlaybackController`.
    - Replaced non-ASCII em-dash in `ExportEngine` log line for clean Windows log output.
    - Verified cold smoke startup: **~2.79 s** (build) / **3.40 s** (portable, incl. 900 ms screenshot timer), **148.6–167.3 MB peak RAM**, **0.73 MB cache**, **0 stderr bytes**.
  - **Licensing (`P10-03`):** Authored `THIRD_PARTY_NOTICES.md` covering Qt 6.8.3 LGPLv3, Qt Multimedia FFmpeg LGPLv2.1+, MinGW GCC Runtime Exception, SQLite public domain, external FFmpeg GPLv3 dev vs LGPL redistribution rule, codec patent notice, and original assets.
  - **Packaging (`P10-04`):**
    - Authored `packaging/stage_portable.ps1` and staged **`dist/ORStudioPro-portable/`** (1369 files, **113.4 MB**, excludes GPLv3 dev FFmpeg by default; includes `README.txt` and `THIRD_PARTY_NOTICES.md`).
    - Authored `packaging/ORStudioPro.wxs` (WiX Toolset v4 MSI template: Start Menu & Desktop shortcuts, `.orsp` file association, icons, metadata).
  - **Standalone Verification (`P10-05`):** Launched `dist/ORStudioPro-portable/ORStudioPro.exe` with Qt 6.8.3 & MinGW-w64 stripped from `PATH`:
    - `--smoke-test`: `version: "1.0.0"`, D3D11 GT 730 FL `11_0`, `computeSelfTestPassed: true`, `errBytes=0`.
    - `--import-sample-media --screenshot build/release-standalone.png`: `exit=0`, `errBytes=0`, visually verified against both reference images.

## Known Environment Notes / Remaining Manual Build Steps
- **MSI Installer compilation:** WiX Toolset v4 is not installed on this workstation (`wix`/`candle`/`light`/`iscc`/`makensis` absent). To compile the `.msi` later: install WiX v4 (`dotnet tool install -g wix`) and run:
  `wix build packaging/ORStudioPro.wxs -arch x64 -d StageDir=dist/ORStudioPro-portable -o dist/ORStudioPro-1.0.0-x64.msi`
- **Commercial distribution:** Replace external `ffmpeg.exe`/`ffprobe.exe` with an LGPL build (no `--enable-gpl`/`--enable-nonfree`) and Authenticode-sign the executable/MSI before public release.
- **Hardware note:** Host Ryzen 5 5600G + Vega 7 (`h264_amf`/`hevc_amf` working) + GT 730 (FL 11_0; `h264_nvenc`/`hevc_nvenc` honestly excluded by runtime probe).
- **Sample media limits:** `sample-media/` covers MP4 (H.264, AV1 10-bit), JPG, AVIF, MP3, SRT, VTT; MKV/MOV/AVI/WebM/WAV/FLAC/PNG/TIFF/EXR were not in `sample-media/`.
