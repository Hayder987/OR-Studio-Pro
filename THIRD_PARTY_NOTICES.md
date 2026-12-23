# Third-Party Notices — OR Studio Pro

**Product:** OR Studio Pro v1.0.0 (`com.hayderali.orstudiopro`)  
**Developer:** hayder ali (`hayderbd4290@gmail.com`, Bangladesh)  
**Copyright:** Copyright © 2026 hayder ali. All rights reserved.

This document summarizes the third-party software components used by OR Studio Pro and their licensing obligations for redistribution.

---

## 1. Qt 6.8.3 (`mingw_64`)
- **License:** GNU Lesser General Public License v3.0 (LGPLv3)
- **Website:** https://www.qt.io/
- **Usage:** Dynamically linked shared libraries deployed via `windeployqt` (`Qt6Core`, `Qt6Gui`, `Qt6Qml`, `Qt6Quick`, `Qt6QuickControls2`, `Qt6QuickLayouts`, `Qt6QuickDialogs2`, `Qt6QuickShapes`, `Qt6Multimedia`, `Qt6Sql`, `Qt6Svg`, `Qt6Concurrent`, `Qt6Network`, and associated QML/platform/multimedia plugins).
- **Compliance:** Qt libraries are dynamically linked (not statically linked). End users may replace the bundled Qt DLLs with compatible modified versions under the terms of LGPLv3. Source code for Qt is available from The Qt Company Ltd.

## 2. Qt Multimedia Bundled FFmpeg Libraries (`avcodec-61`, `avformat-61`, `avutil-59`, `swresample-5`, `swscale-8`)
- **License:** GNU LGPL v2.1 or later (confirmed at runtime by Qt Multimedia FFmpeg backend)
- **Usage:** In-process media decoding/capture support distributed alongside Qt 6.8.3 Multimedia plugin.

## 3. MinGW-w64 / GCC 13.1.0 Runtime Libraries
- **Files:** `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`
- **License:**
  - `libstdc++` / `libgcc`: GPLv3 with the **GCC Runtime Library Exception 3.1** (permits linking with proprietary/non-GPL applications)
  - `libwinpthread`: MIT / BSD-style permissive license

## 4. SQLite (via Qt `qsqlite` plugin)
- **License:** Public Domain
- **Website:** https://www.sqlite.org/

## 5. External FFmpeg CLI (`ffmpeg.exe`, `ffprobe.exe`) — **Important Redistribution Notice**
- **Local Development Build:** Gyan.dev `ffmpeg 9.0.2-full_build` (**GPLv3**, compiled with `--enable-gpl` components including `libx264` and `libx265`).
- **Default Packaging Policy:** The portable bundle built by `packaging/stage_portable.ps1` does **NOT** bundle the GPLv3 development `ffmpeg.exe` / `ffprobe.exe` binaries by default. At runtime, OR Studio Pro detects `ffmpeg` and `ffprobe` on the user's `PATH` (or alongside the executable if supplied).
- **Commercial / Standalone Redistribution Requirement:** Before redistributing FFmpeg binaries inside a commercial or closed-source installer, replace them with an **LGPLv2.1+/v3** build of FFmpeg (built without `--enable-gpl` or `--enable-nonfree`).
- **Codec Patent Notice:** Encoders/decoders such as H.264/AVC, HEVC/H.265, and AAC may be subject to third-party patent licensing depending on jurisdiction and distribution model.

## 6. Microsoft Windows System APIs
- **Components:** Direct3D 11 (`d3d11.dll`), DXGI (`dxgi.dll`), D3DCompiler (`d3dcompiler_47.dll`), WASAPI / MMDevice API.
- **License:** Provided by Microsoft Windows operating system (not redistributed in the portable package).

## 7. Optional External AI CLIs
- OR Studio Pro's AI Agent Terminal detects user-installed local CLI tools (`opencode`, `claude`, `gemini`, `codex`, `agy`, `powershell`). None of these CLIs, models, or credentials are bundled with OR Studio Pro.

## 8. Original Assets
- Application icon (`resources/icons/or_studio_pro.svg` / `.ico`), vector UI icons (`ui/OrIcon.qml`), QML theme, and HLSL shaders are original works created for OR Studio Pro. No copyrighted third-party images, logos, or sample media are distributed in the application package.
