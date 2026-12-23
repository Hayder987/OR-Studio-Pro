# HANDOFF.md — Live Development State

- **Updated:** 2026-12-23
- **Current Phase:** Phase 2 — UI Shell & Project System
- **Current Task:** `P2-01` — Project schema & persistence (`.orsp` JSON + autosave/recovery)
- **Status:** In Progress

## Completed Work
- **P0-01..P0-03 (Done):** Repo/git/sample-media/UI ref audit, environment check, created `AGENT.md`, `ROADMAP.md`, `HANDOFF.md`.
- **P1-01..P1-05 (Done):**
  - Root `CMakeLists.txt` (C++20, Ninja, Qt 6.8.3 `mingw_64`, `-Wall -Wextra -Wpedantic`), zero warnings.
  - `core/`: `AppInfo.h`, `RationalTime.h` (60000 ticks/sec), `Logger.h/cpp` (rotating UTF-8 file + Qt message hook), `Settings.h/cpp`, `CommandStack.h/cpp`, `HardwareInfo.h/cpp` (Win32 CPU/RAM/DXGI GPU enum, FFmpeg/ffprobe discovery, AI CLI detection: `opencode`, `claude`, `codex`, `agy`).
  - `render/`: `ComPtr.h`, `IRenderBackend.h`, `D3D11Backend.h/cpp` (DXGI hardware selection, GT 730 FL 11_0 compat via separate SRV input + UAV output in HLSL SM 5.0 compute shader, WARP software fallback).
  - `resources/`: original `or_studio_pro.svg`, multi-size `or_studio_pro.ico`, `app.rc` version metadata, `app.qrc`.
  - `app/main.cpp` & `ui/Main.qml`: D3D11 Qt Quick boot, `--smoke-test`, `--screenshot`.
  - `tests/FoundationTests.cpp`: 6/6 QtTest PASS (203 ms) on both GT 730 hardware and WARP software fallback.
  - Smoke screenshot visually inspected (`build/phase1-smoke.png`).

## Files Created / Modified
- Docs: `AGENT.md`, `ROADMAP.md`, `HANDOFF.md`
- Build: `CMakeLists.txt`
- Core: `core/AppInfo.h`, `core/RationalTime.h`, `core/Logger.h`, `core/Logger.cpp`, `core/Settings.h`, `core/Settings.cpp`, `core/CommandStack.h`, `core/CommandStack.cpp`, `core/HardwareInfo.h`, `core/HardwareInfo.cpp`
- Render: `render/ComPtr.h`, `render/IRenderBackend.h`, `render/D3D11Backend.h`, `render/D3D11Backend.cpp`
- App/UI/Res: `app/main.cpp`, `ui/Main.qml`, `resources/app.qrc`, `resources/app.rc`, `resources/icons/or_studio_pro.svg`, `resources/icons/or_studio_pro.ico`
- Tests: `tests/FoundationTests.cpp`

## Build & Test Verification
- `cmake --build build -j 6`: 23/23 clean build, 0 warnings, 0 errors.
- `or_foundation_tests.exe`: **6 passed, 0 failed** (203 ms).
- `ORStudioPro.exe --smoke-test`: exit 0, D3D11 GT 730 FL 11_0 compute shader self-test PASS (after SRV→UAV fix).

## Known Issues / Hardware Findings
- **GT 730 FL 11_0 note:** Typed UAV load on `R32G32B32A32_FLOAT` fails on GT 730 (Fermi); always use separate SRV input + UAV output or pixel shader pass.
- **GPU selection:** AMD Vega 7 reports 15 MB dedicated / 8122 MB shared UMA memory, whereas GT 730 reports 4031 MB slow DDR3. Add user-selectable GPU adapter preference in Settings during Phase 2/5.
- Standard sandbox blocks `C:\Qt` executables/DLLs; invoke Qt/MinGW build & test commands outside sandbox.

## Next Exact Task
- Implement `P2-01` & `P2-02`: `project/` (`.orsp` versioned JSON, atomic writes + `.bak`, `RecentProjects`, autosave/recovery) and `storage/` (`StorageDb` SQLite cache).
- Then `P2-03` Welcome Screen, `P2-04` full editor shell matching `upper-ui.png`, `P2-05` timeline matching `lower-ui-timeline-design.png`, and `P2-06` screenshot QA + M2 push.

## Git Status
- Branch: `main` — preparing Milestone 1 commit & push to `origin/main`.
