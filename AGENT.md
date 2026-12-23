# AGENT.md — OR Studio Pro Master Specification

## 1. Product Identity
- **Product Name:** OR Studio Pro
- **Developer:** hayder ali (`hayderbd4290@gmail.com`, Bangladesh)
- **Package ID:** `com.hayderali.orstudiopro`
- **Executable:** `ORStudioPro.exe`
- **Copyright:** `Copyright © 2026 hayder ali. All rights reserved.`
- **Repository:** `https://github.com/Hayder987/OR-Studio-Pro.git` (branch `main`, preserve history/remote)
- **Branding Rule:** Strictly **OR Studio Pro**. Never use "HDR Studio" or third-party branding, logos, or copied assets.

## 2. Product Vision
Windows-first, GPU-accelerated, AI-enabled professional video editor combining Premiere Pro multitrack editing, After Effects-style motion graphics/compositing, DaVinci Resolve-style color grading, CapCut-style beginner usability, real-time audio mixing, and an integrated AI CLI terminal + Application Control API. Deliver working, tested slices progressively rather than stubs or decorative UI.

## 3. Verified Host Environment & Toolchain
Inspected `2026-12-23`:
- **OS:** Windows 11/10 Pro Build 26300 (26H2), x86_64
- **Hardware:** AMD Ryzen 5 5600G (6C/12T), 15.86 GB RAM (~5.6 GB free), AMD Radeon Vega 7 (`31.0.21916.2`), NVIDIA GeForce GT 730 (`23.21.13.9135`, Fermi-era FL 11_0 — no AV1 HW decode or modern NVENC), C: 68.5 GB free, D: 82.7 GB free
- **Installed & Verified:**
  - Qt **6.8.3** `mingw_64` (`C:\Qt\6.8.3\mingw_64`) — Core, Gui, Qml, Quick, QuickControls2, QuickLayouts, QuickDialogs2, QuickShapes, Multimedia (FFmpeg plugin w/ `avcodec-61`, `avformat-61`, `avutil-59`), Svg, Sql (`qsqlite`), Concurrent, Network, Test, `windeployqt.exe`
  - Compiler: MinGW-w64 **GCC 13.1.0** (`C:\Qt\Tools\mingw1310_64\bin\g++.exe`, `x86_64-posix-seh-rev1`) — includes `d3d11.h`, `d3d11_1.h`, `dxgi1_2.h`, `d3dcompiler.h`, `audioclient.h`, `mmdeviceapi.h`, `mfapi.h`, `mfidl.h`
  - CMake **4.4.4**, Ninja **1.13.2** (WinLibs on PATH)
  - FFmpeg **9.0.2-full_build** CLI (`ffmpeg.exe`, `ffprobe.exe` on PATH) — **GPLv3 build; dev headers not installed**
  - Git (`C:\Program Files\Git\cmd\git.exe`), Python 3.10/3.11/3.12, Node.js, Cargo
  - AI CLIs detected: `opencode`, `claude`, `codex`, `agy` (`gemini` not on PATH)
- **Missing (Preferred vs Active):** MSVC 2022 Build Tools, Windows SDK, Qt MSVC kit, FFmpeg dev headers/import libs, DXC, OpenColorIO, libplacebo, spdlog, GoogleTest, WiX Toolset.

### Architectural Toolchain Decision
Because **Qt 6.8.3 `mingw_64` + GCC 13.1.0** are installed and MSVC 2022/Qt MSVC are absent (>10 GB download + admin UAC), the active build toolchain is **CMake + Ninja + MinGW-w64 GCC 13.1.0 (C++20) + Qt 6.8.3 `mingw_64`**, linking native **Direct3D 11 (`d3d11`, `dxgi`, `d3dcompiler`)**, **WASAPI/MMDevice**, and Qt 6. All C++ code must remain standard C++20 and MSVC-compatible so switching to MSVC 2022 + Qt MSVC later requires no rewrites. HLSL shaders target SM 5.0 via `d3dcompiler_47.dll` (compatible with GT 730 FL 11_0 and Vega 7; DXC optional later). Media inspection/thumbnails/waveforms/export initially wrap `ffprobe`/`ffmpeg` subprocesses cleanly behind interfaces until LGPL FFmpeg dev libraries (`libav*`) are integrated for zero-copy in-process decoding/encoding.

## 4. Architecture & Directory Structure
Modular CMake targets / directories:
- `app/` — `main.cpp`, lifecycle, crash handler, CLI args, QML engine boot.
- `core/` — App metadata, config, logging (async rotating file + console), hardware probe, error types, undo/redo command stack.
- `project/` — Versioned JSON project schema (`.orsp`), recent projects, atomic safe writes, autosave, backup/recovery.
- `storage/` — SQLite index (`qsqlite`) for media metadata cache, thumbnail/waveform cache paths, history.
- `media/` — Import service, folder scan, duplicate detection, relink, `ffprobe` metadata parser, async thumbnail filmstrip & waveform peak generators, proxy manager.
- `timeline/` — Rational timebase, `Track`, `Clip`, `Transition`, `Marker`, `Keyframe`, track/clip operations, snapping, ripple/roll/split/trim/detach audio, Qt list/timeline models.
- `playback/` — Transport controller, playback clock, QtMultimedia/FFmpeg frame decode + preview scheduling, A/V sync.
- `render/` — Backend abstraction (`IRenderBackend`), **D3D11 backend** (adapter enumeration, feature level, VRAM, SM 5.0 shaders, swap/texture pipeline), software fallback, render graph spec.
- `effects/` — Effect & transition registry, parameter descriptors, presets, stack evaluation (video & shader/filter mappings).
- `color/` — Basic/advanced grading model, scopes (histogram/waveform/parade/vectorscope), 3D LUT `.cube` parser, OCIO-ready interface.
- `audio/` — Audio engine interface, WASAPI device enumeration, mixer (gain/pan/mute/solo/meters/master), EQ/compressor/limiter/fade, extract/detach audio service.
- `motion/` — Text/subtitle layers (SRT/VTT import/export), shape layers, animation presets, keyframe interpolation (Linear/Ease/Hold/Bezier).
- `ai/` — AI task manager (scene detection, silence detection, captions/whisper check, diagnostics reporting unavailable models honestly).
- `agent/` — AI CLI terminal session manager (`QProcess`, multi-tab history, runtime detection for OpenCode/Claude/Gemini/Codex/AGY) + validated JSON Application Control API (permissions, confirmation, undo/redo).
- `export/` — Export job spec, codec/encoder capability probe (AMF/NVENC/MF/SW), render queue, progress/stats parsing, output verification.
- `ui/` — Qt Quick/QML theme tokens, custom components, Welcome screen, TopBar, LeftRail, MediaBrowser, ProgramMonitor, Inspector, Timeline (strictly matching reference), ExportDialog, AgentTerminalPanel, Settings.
- `resources/` — Original SVG icons, app `.ico`, QML resources, shader HLSL files.
- `tests/` — Focused QtTest / C++ unit & integration tests (core, project JSON, timeline edits, SRT/VTT, media probe, export verify).
- `packaging/` — `stage_portable.ps1` (`windeployqt` portable staging into `dist/ORStudioPro-portable/`), `ORStudioPro.iss` (Inno Setup 6.7.3 installer producing verified `dist/ORStudioPro-Setup-1.0.0-x64.exe` w/ Start Menu, Desktop & `.orsp` association), `ORStudioPro.wxs` (optional WiX v4 MSI definition), root `THIRD_PARTY_NOTICES.md`.

## 5. UI/UX Design System & Mandatory References
- **Mandatory Visual References (in `ref-ui-sample/`):**
  1. `upper-ui.png` — Overall application layout, panel proportions, toolbar, left icon rail + media browser, central Program monitor, right Inspector tabs & collapsible groups.
  2. `lower-ui-timeline-design.png` — **MANDATORY timeline layout source of truth.** Full-width timeline with: editing toolbar (add track, select, undo/redo, split, trim L/R, delete, marker, extract/freeze, auto-cut; right side: voiceover, magnet snap, ripple, link, preview axis, shortcuts, zoom `-`/slider/`+`), crisp time ruler (`MM:SS` + minor ticks), full-height white playhead with rounded cap, pinned left track headers (Text `TI` lock/eye; Video/Image icon/lock/eye/mute/`...` + `Cover` slot on main video; Audio icon/lock/mute/`...`), terracotta text clips, teal video/image clips with filename + duration header and tiled thumbnail strips, frosted hatched transition blocks with dissolve icon across boundaries, deep navy audio clips with blue waveform bars + peak caps + fade envelope, horizontal/vertical scrolling.
- **Palette (OR Studio Pro Original Identity):** Dark charcoal-navy surfaces (`#0B0E14` root, `#11151D` panels, `#161B25` raised, `#1E2532` inputs, `#283040` borders) with restrained cyan/blue accents (`#22B8E6` primary, `#38BDF8` hover, `#0EA5E9` active, `#0D4F6B` clip teal, `#163A5F` audio clip navy, `#994D36` text clip terracotta).
- **Text & Language:** Strictly **English** UI labels throughout. Never include Chinese/Thai/non-English UI labels from references. (UTF-8 Bengali in `sample-captions.*` is user media data only.)
- **No Fake Controls:** Every visible control works or is clearly disabled with an explanatory tooltip/status stating it is not yet implemented.
- **High-DPI & Responsiveness:** Use `SplitView`/flexible layouts, scalable fonts, keyboard shortcuts, tooltips, and verify screenshots against both reference images.

## 6. Coding, Reliability & Error Handling
- C++20 (`-Wall -Wextra -Wpedantic`), zero unhandled exceptions across Qt/QML boundaries.
- Smart pointers / RAII for Win32/COM/D3D11 handles (`Microsoft::WRL::ComPtr` or minimal `ComPtr` wrapper).
- Rational timebase (`int64_t` ticks, e.g., `1/60000`s or microseconds) — avoid floating-point drift in timeline math.
- Atomic project saves (write temp file → flush → rename with `.bak`). Never overwrite or delete original `sample-media/`.
- Logging to `%LOCALAPPDATA%\ORStudioPro\logs\orstudiopro.log` with rotation and clear error codes.
- All long I/O, probes, thumbnail/waveform generation, and exports run off the UI thread.

## 7. Licensing & Distribution Rules
- **Qt 6.8.3:** LGPLv3 dynamic linking (`windeployqt`). Do not statically link LGPL modules.
- **FFmpeg:** Gyan `full_build` on dev PC is **GPLv3** (includes `libx264`/`libx265`). Before commercial distribution, replace bundled FFmpeg with an **LGPL** build or obtain appropriate licensing; document codec patent caveats (H.264/HEVC/AAC).
- Keep `THIRD_PARTY_NOTICES.md` accurate at release.

## 8. Sample Media Inventory (`sample-media/`, gitignored, read-only)
- `video-1.mp4`: H.264 1920×1080 30fps `yuv420p`, 29.77s, AAC stereo 44.1 kHz (6.9 MB)
- `video-2.mp4`: AV1 10-bit 1920×1080 59.94fps `yuv420p10le`, 101.31s, AAC 5.1 48 kHz (64.5 MB)
- `video-3.mp4`: H.264 1920×1080 59.94fps `yuv420p`, 267.63s, AAC stereo 44.1 kHz (171.7 MB)
- `images-1.jpg`: JPEG 678×452; `images-2.jpg`: JPEG 3213×5712 (vertical 9:16); `images-3.avif`: AV1 still 740×493
- `zzzz9999333.mp3`, `zzzzz99999444.mp3`, `zzzzzz999999.mp3`: MP3 stereo 48 kHz, 7.93s each
- `sample-captions.srt` (8 cues), `sample-captions.vtt` (8 cues): UTF-8 Bengali captions (00:00–00:20)
- Not present in sample-media: MKV, MOV, AVI, WebM, WAV, FLAC, AAC, PNG, TIFF, EXR (test with generated scratch copies when needed; report honestly).

## 9. Continuity, Git & Definition of Done
- Session startup: read `AGENT.md`, `ROADMAP.md`, `HANDOFF.md`; inspect only relevant files.
- Only maintain these three root-level planning/memory documents (no extra status docs).
- Update `HANDOFF.md` immediately after every verified task/subtask; update `ROADMAP.md` statuses.
- Commit and push after each major verified milestone on `main` (never force-push, never commit secrets or `sample-media/`).
- **Done means:** Implemented + built cleanly + verified functionally (and visually for UI) + docs updated + milestone Git push verified.
