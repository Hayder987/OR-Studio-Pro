# HANDOFF.md — Live Development State

- **Updated:** 2026-12-23 20:50 (+06:00)
- **Session State:** Active — advancing automatically through roadmap
- **Current Phase:** Phase 5 — Playback & Rendering Pipeline (`P5-01`..`P5-04`)
- **Current Task:** Build `playback/PlaybackController` (QtMultimedia/FFmpeg decode, A/V sync, compositor, D3D11 pass)
- **Last Verified Milestone Push:** **M4** (pushing now, follows M3 `c3b917a`, M2 `542eb25`, M1 `ce8379d`)

## Completed & Verified Milestones
- **M0 (`P0-01`..`P0-03`, Done):** Repo/git/sample-media/UI-ref audit, environment check, root docs.
- **M1 (`P1-01`..`P1-05`, Done — `ce8379d`, pushed):** CMake/Ninja/Qt 6.8.3 MinGW foundation, `core/`, `render/D3D11Backend` (FL 11_0 + WARP), SVG/ICO/`app.rc`.
- **M2 (`P2-01`..`P2-06`, Done — `542eb25`, pushed):** SQLite cache, `.orsp` v1 JSON project model, Welcome + Editor UI shell matching both refs.
- **M3 (`P3-01`..`P3-05`, Done — `c3b917a`, pushed):** `or_media` (`MediaManager`), `ffprobe` metadata, fast keyframe `-ss` filmstrips/thumbnails, waveforms, 540p H.264 proxies, audio extraction, drag-drop UI.
- **M4 (`P4-01`..`P4-05`, Done):**
  - `timeline/TimelineTypes.h/cpp`: `KeyframeItem` (`linear`, `ease_in`, `ease_out`, `ease_in_out`, `hold`, cubic `bezier`), `ClipItem::isCompound`/`nestedClips`/`keyframes`/`basePropertyValue`.
  - `timeline/TimelineModel.h/cpp`: multi-select (`selectedClipIds`), `moveClipToTrack`, `rollEdit`, `slipClip`, `slideClip`, `rateStretchClip`, `splitClipAtTicks` (partitions keyframes), `duplicateSelectedClips`, `groupSelectedClips`/`ungroupSelectedClips`, `linkClips`/`unlinkClip` (linked move/delete honoring `linkEnabled`), `createCompoundClipFromSelection`/`expandCompoundClip`, `removeMarker`, In/Out range (`inPointTicks`/`outPointTicks`), `toggleTrackSyncLocked`, `setTrackVolume`/`setTrackPan`, `addOrUpdateKeyframe`/`removeKeyframe`/`setKeyframeEasing`/copy/paste/`evaluatePropertyAt`/`applyEasing`.
  - `media/MediaManager.cpp`: auto-links extracted WAV clip to source video clip via `linkClips`.
  - `ui/InspectorPanel.qml`: styled dark `Reverse`/`Disabled` checkboxes, cleanly spaced `FREEZE sec` row, Duplicate/Unlink/Expand/Group controls, diamond keyframe buttons beside animatable sliders, full `Keys` tab with interactive easing curve preview `Canvas`, add/copy/paste/jump/delete keyframes.
  - `ui/TimelinePanel.qml` & `ui/Main.qml`: tool dropdown (`Select V`, `Razor C`, `Slip`, `Rate Stretch`, `Hand H`), In/Out ruler bar, sync-lock menu, keyframe diamond markers on clips, Shift/Ctrl multi-select, expanded context menu, keyboard shortcuts (`V`/`C`/`H`/`I`/`O`/`Ctrl+D`/`Ctrl+G`/`Ctrl+Shift+G`).
  - Verified: `or_foundation_tests.exe` **10/10 PASS (8.37 s)**; `phase4-editor-v2.png` visually inspected with **0 compiler warnings / 0 QML warnings / empty stderr**.

## Exact Next Steps
1. Commit & push M4 to `origin/main` and verify remote tracking.
2. Phase 5 (`P5-01`..`P5-04`):
   - Create `playback/PlaybackController.h/cpp` (`or_playback` static lib): real play/pause/stop/step/shuttle/loop/speed (`0.25x..4x`), preview resolution (`Full`, `1/2`, `1/4`), master playback clock, active video/image/text/audio layer queries using `TimelineModel::evaluatePropertyAt()` + `MediaManager::activePlaybackPath()`.
   - Wire real QtMultimedia (`VideoOutput` + `MediaPlayer` / `AudioOutput`) inside `ui/ProgramMonitor.qml` for live H.264/AV1 video + MP3/WAV audio decoding with accurate seeking, mute/solo/volume, Full/1/2/1/4 display scaling, live D3D11 color-adjust preview readout (`runColorAdjustSelfTest` + shader uniform evaluation via `render::D3D11Backend` CPU/GPU path!), live transform/opacity/rotation/position overlay, layered text/caption compositing, interactive crop/fullscreen toggle!
   - Add real `playback` unit test verifying clock, A/V clip scheduling, keyframe-evaluated opacity/scale/volume at timestamps, and frame-decode probe on `sample-media/video-1.mp4`!
   - Commit & push **M5**.
3. Phases 6–10: Effects/Transitions/Text/SRT-VTT/Color/Scopes → Audio Studio (WASAPI + Mixer + FX + Voiceover) → AI & Agent Terminal + App Control API → Export Studio (real FFmpeg render graph + queue + verify) → Packaging & Release (`windeployqt` + installer + docs).

## Known Hardware / Environment Notes
- Toolchain: Qt 6.8.3 `mingw_64` + MinGW-w64 GCC 13.1.0, CMake 4.4.4, Ninja 1.13.2, FFmpeg 9.0.2 CLI (GPLv3).
- Host: Ryzen 5 5600G, 15.86 GB RAM, AMD Vega 7 + NVIDIA GT 730 (FL 11_0).
