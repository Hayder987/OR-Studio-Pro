# HANDOFF.md — Live Development State

- **Updated:** 2026-12-23
- **Current Phase:** Phase 3 — Media System
- **Current Task:** `P3-01` — Real FFprobe metadata & media import engine
- **Status:** In Progress

## Completed Work
- **P0-01..P0-03 (Done):** Repo/git/media/UI-ref audit, environment check, created root docs.
- **P1-01..P1-05 (Done, M1 `ce8379d`):** CMake/Ninja/Qt 6.8.3 MinGW foundation, `core/`, `render/` D3D11 backend (GT 730 FL 11_0 SRV→UAV fix + WARP fallback), app icon/rc, smoke test + 6/6 tests.
- **P2-01..P2-06 (Done, M2):**
  - `storage/StorageDb.h/cpp`: SQLite (`qsqlite`, WAL mode) `media_cache` + `recovery_entries` with non-null string binding fix.
  - `timeline/TimelineTypes.h/cpp` & `TimelineModel.h/cpp`: Full track/clip/transition/marker model, rational ticks, undo/redo snapshots, add/move/trim/split/delete/ripple/dissolve/snap, JSON round-trip.
  - `project/ProjectModel.h/cpp`: `.orsp` v1 JSON, atomic `QSaveFile` + `.bak`, `RecentProjects` search/remove (test-isolated via `ORSTUDIO_TEST_DATA_DIR`), autosave timer + crash recovery.
  - `ui/`: `Theme.qml`, `qmldir`, `OrIcon.qml` (Canvas vector icons w/ `roundRect` helper), `TopBar.qml`, `LeftRail.qml`, `LeftBrowserPanel.qml`, `ProgramMonitor.qml`, `InspectorPanel.qml`, `TimelinePanel.qml` (strictly matching `lower-ui-timeline-design.png`!), `WelcomeScreen.qml`, `SettingsDialog.qml`, `Main.qml`.
  - Visual screenshot QA passed (`build/phase2-welcome.png`, `build/phase2-editor.png`) with **0 QML warnings / 0 stderr**!

## Files Created / Modified in M2
- `CMakeLists.txt`, `resources/app.qrc`, `app/main.cpp`, `tests/FoundationTests.cpp`
- `storage/StorageDb.h`, `storage/StorageDb.cpp`
- `timeline/TimelineTypes.h`, `timeline/TimelineTypes.cpp`, `timeline/TimelineModel.h`, `timeline/TimelineModel.cpp`
- `project/ProjectModel.h`, `project/ProjectModel.cpp`
- `ui/qmldir`, `ui/Theme.qml`, `ui/OrIcon.qml`, `ui/TopBar.qml`, `ui/LeftRail.qml`, `ui/LeftBrowserPanel.qml`, `ui/ProgramMonitor.qml`, `ui/InspectorPanel.qml`, `ui/TimelinePanel.qml`, `ui/WelcomeScreen.qml`, `ui/SettingsDialog.qml`, `ui/Main.qml`

## Build & Test Verification
- `cmake --build build -j 6`: clean, 0 warnings.
- `or_foundation_tests.exe`: **8 passed, 0 failed** (232 ms), isolated from user `%LOCALAPPDATA%`.
- `phase2-welcome.png` & `phase2-editor.png`: visually inspected, zero QML warnings, strictly English labels, original OR Studio Pro branding.

## Next Exact Task
- Implement **Phase 3 (`media/`)**: `MediaManager` (single/multi file + folder import, real `ffprobe` JSON metadata parser, duplicate detection, relink missing media, SQLite caching), background FFmpeg **thumbnail & tiled filmstrip generator**, background FFmpeg **audio waveform peak generator**, optional **proxy generator**, drag-and-drop import onto window, and verify against ALL 11 real files in `sample-media/` (`video-1.mp4`, `video-2.mp4` AV1 10-bit, `video-3.mp4`, `images-1.jpg`, `images-2.jpg` 3213×5712, `images-3.avif`, 3 MP3s, `.srt`/`.vtt`).

## Git Status
- Branch: `main` — committing Milestone 2 & pushing to `origin/main`.
