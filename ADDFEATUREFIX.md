# ADDFEATUREFIX.md — OR Studio Pro Master Upgrade Specification

**Project:** `C:\Users\hayde\OneDrive\Desktop\or-studio-pro`  
**Developer:** hayder ali  
**Test Media:** `C:\Users\hayde\OneDrive\Desktop\or-studio-pro\sample-media`  
**UI Reference:** `C:\Users\hayde\OneDrive\Desktop\or-studio-pro\ref-ui-sample\lower-ui-timeline-design.png` (mandatory)  
**Active Toolchain:** CMake 4.4.4 + Ninja 1.13.2 + MinGW-w64 GCC 13.1.0 (C++20) + Qt 6.8.3 `mingw_64` + D3D11 + WASAPI + FFmpeg 9.0.2 CLI + Inno Setup 6.7.3  
**Updated:** 2026-12-24

Statuses: `[ ]` Pending | `[~]` Code Written (Pending Build/QA) | `[x]` Verified Done

> **Release Verified (2026-12-24):** Clean build (0 errors, 0 warnings), **20/20 tests passing** (`or_foundation_tests.exe`, including `testRecoveryAndRelink` and real FFmpeg 9.0.2 validation of all 30 effects + 30 transitions + parity export MP4), full visual QA across Welcome, Main Editor, all Inspector tabs, and all 4 dialogs (0 QML runtime warnings), portable + Inno Setup 6 installer + full bundle ZIP packaged with SHA-256 sums and stripped-PATH launch verified (`ExitCode: 0`). See `HANDOFF.md` for SHA-256 sums and manual optional checks.

---

## Verified Root-Cause Findings (Phase 0 Audit)

- **Project Management:** `WelcomeScreen.qml` New Project dialog lacks a save location field and Browse button; `createProject()` leaves `projectPath` empty (never added to Recent Projects until manual Save). `Main.qml` strips `file:///` with regex instead of URL decoding (`%20`/Unicode paths break). No last-project restoration or graceful close recovery prompt/save.
- **UI & Typography:** Many labels use `8px–11px` font sizes; `Export` button uses cyan/dark text rather than a clearly readable high-contrast blue button. Selected timeline objects need a crisp light-blue border (`#7DD3FC` / `#38BDF8`) and immediate visual feedback on drag/resize.
- **Drag-and-Drop & Insertion:** `LeftBrowserPanel.qml` `Drag.Automatic` + `drag.target` is unreliable; Text, Effects, and Stickers tabs have no drag-and-drop and no hover-visible `+` button. `TimelinePanel.qml` `DropArea` uses `drop.x` instead of playhead insertion position. `MediaManager::addMediaToTimeline()` always picks `firstTrackIdByKind()` instead of checking overlaps and creating/reusing compatible tracks.
- **Multitrack Timeline:** No 20-track cap; Track creation menu lacks `Caption`; track header menu lacks `Add Layer Above`, `Add Layer Below`, and `Rename`. Horizontal scrollbar is `AsNeeded` height `8px` instead of always visible and taller (`14px`); vertical scrollbar is `AsNeeded`. Transitions and applied clip effects are not individually selectable/movable/resizable timeline objects.
- **Playback & Preview:** `PlaybackController::scheduleScrubFrame()` rounds `sourceSec` to `0.1s` (causing wrong/adjacent frames!), spawns a PNG-writing FFmpeg subprocess, and keeps stale frames across clip boundaries. `ProgramMonitor.qml` uses a `350ms` seek deadband during playback and ignores preview resolution modes in `VideoOutput`.
- **Effects / Transitions / Titles / Stickers:** `EffectRegistry` has 12 effects (needs 30 distinct functional effects) and 10 transitions (needs 30 functional transitions; `ExportEngine.cpp` currently falls back to `fade` instead of real `xfade` / transition rendering!). Text has 4 plain presets (needs 30 editable templates + animations). Stickers has 5 static SVGs and `ExportEngine.cpp` skips `.svg` files (`if (isSvg) continue;`) — needs 30 original colorful animated stickers with full preview + export parity.
- **Masks & Overlays:** Image/video/text/sticker clips lack shape masks (Rectangle, Rounded Rectangle, Circle, Ellipse, Triangle, Diamond, Hexagon, Star, Heart, Custom), feather/inversion/crop/border/shadow/direct resize handles.
- **Audio Studio:** Missing clip-level parametric EQ, high-pass/low-pass filters, voice enhancement, audio ducking, pitch control, crossfade, gain staging / limiter protection & clipping warning indicators.
- **CLI / Agent Workspace:** `opencode` and `claude` resolve to `.ps1` shims (`C:\nvm4w\nodejs\opencode.ps1`, `C:\nvm4w\nodejs\claude.ps1`) which `QProcess::start()` cannot execute directly without PowerShell; `codex` resolves to `codex.exe`. `AgentTerminalManager` also lacks proper interactive PowerShell launch, working directory/project context, and live local HTTP/JSON bridge API for authorized agent edits.

---

## P0 — Documentation, Project Management, UI Readability & Core Timeline

### Phase 0 — Documentation & Planning
- [x] `P0-0.1` Read `AGENT.md`, `ROADMAP.md`, `HANDOFF.md`, and inspect `lower-ui-timeline-design.png`
- [x] `P0-0.2` Inspect relevant source files, architecture, build toolchain, FFmpeg, Inno Setup, and installed AI CLI paths
- [x] `P0-0.3` Create `ADDFEATUREFIX.md` with full prioritized task breakdown
- [x] `P0-0.4` Update `HANDOFF.md` with immediate next task

### Phase 1 — Project Management
- [x] `P1-1.1` Fix `openProject()` path normalization (URL decoding via `QUrl::toLocalFile()` helper in `ProjectModel`) and show visible error feedback when opening fails
- [~] `P1-1.2` Fix Recent Projects refresh (`exists` check on load/focus) and ensure clicking valid recent entries always opens reliably (plus double-click/Enter support) — visually confirmed `(missing)` flags on `ui_welcome.png`
- [~] `P1-1.3` Add save directory/path input + `Browse...` (`FolderDialog`) to New Project dialog in `WelcomeScreen.qml` (and template creation saves or prompts cleanly)
- [~] `P1-1.4` Persist & restore last working project option and recent project history via `Settings`
- [~] `P1-1.5` Implement atomic periodic autosave, crash recovery banner/restore, and safe project state preservation on `onClosing` without overwriting user projects or original media (`CommandStack::markDirty()` added & verified build)
- [x] `P1-1.6` Verify resource shutdown cleanly on exit (all 7 subsystem destructors stop timers/workers/QProcess/SQLite/D3D11; `main.cpp` shuts down DB, D3D11, logger cleanly with `Exited with code 0`)

### Phase 2 — UI & UX
- [x] `P2-2.1` Add centralized typography scale tokens in `Theme.qml` increasing existing small UI text sizes by ~4px while preserving layout hierarchy and preventing clipping/overflow (all QML panels/dialogs updated & built cleanly)
- [x] `P2-2.2` Upgrade readability across all panels & dialogs (visually verified on Welcome, Editor, `ExportDialog`, `AgentTerminalDialog`, `SettingsDialog`, `AudioMixerDialog`, and `InspectorPanel` tabs; 0 QML warnings)
- [x] `P2-2.3` Make `Export` button a clearly visible saturated blue button (`#2563EB` / `#3B82F6` hover) with crisp white readable text (`TopBar` visually verified + `ExportDialog` updated)
- [x] `P2-2.4` Apply light-blue selection border (`#7DD3FC`) around selected timeline clips, transitions, and effect bars with immediate drag/resize feedback (visually verified on `ui_editor_fixed.png`)

### Phase 3 — Media Import & Timeline Interaction
- [~] `P3-3.1` Implement reliable drag-and-drop (custom QML overlay drag ghost + drop target hit-test fallback so it works 100% reliably in Qt Quick Windows) from Media, Text, Effects, and Stickers into the timeline
- [~] `P3-3.2` Ensure dropped objects and `+` button clicks insert at the current playhead position
- [~] `P3-3.3` Add hover-visible `+` quick-insert button on Media, Text, Effects, Transitions, and Sticker items (preserving double-click insertion)
- [~] `P3-3.4` Support individual selection, smooth live movement preview, edge trimming, deletion, duplication, replacement (`Replace Clip`), and cross-track dragging with undo/redo for all operations
- [~] `P3-3.5` Display applied clip effects as individually selectable chips/bars on timeline clips and transitions as individually selectable/movable/resizable/removable/replaceable timeline objects

---

## P1 — Dynamic Multitrack, Playback Performance, Effects/Transitions & Export Parity

### Phase 4 — Dynamic Multitrack System
- [x] `P4-4.1` Enforce dynamic tracks with a hard maximum of **20 tracks** per project (`TimelineModel::kMaxTracks = 20`) — unit tested (21st rejected)
- [~] `P4-4.2` Update `+` Add Track menu with: `Video`, `Text`, `Image`, `Audio`, `Caption`
- [~] `P4-4.3` Upgrade per-track context menu (`...` and right-click): `Add Layer Above`, `Add Layer Below`, `Rename`, `Mute` / `Visibility`, `Lock`, `Solo`, `Sync Lock`, `Delete` (`addTrackRelative` + `renameTrack` unit tested)
- [~] `P4-4.4` Enforce track ordering rules: overlays (Text/Caption/Image/Sticker/extra Video) above Main Video; Audio tracks below Main Video
- [~] `P4-4.5` Implement smart track placement (`findOrCreateCompatibleTrack`): reuse compatible track if playhead region is free / after last clip; if overlapping an occupied clip, pick another free compatible track or create one (up to 20)
- [~] `P4-4.6` Keep horizontal timeline scrollbar always visible (`ScrollBar.AlwaysOn`) and taller (`14px`), provide working vertical scrollbar (`ScrollBar.AlwaysOn`), smooth zoom (Ctrl+Wheel + slider), snapping indicator line, and playhead navigation
- [~] `P4-4.7` Preserve `lower-ui-timeline-design.png` design language and proper compositing/audio routing order

### Phase 5 — Playback & Preview Performance
- [~] `P5-5.1` Replace rounded `0.1s` scrub key with exact frame-index keying (`round(srcSec * fps)`) so scrubbing/playhead NEVER displays an adjacent clip's or wrong timestamp frame
- [~] `P5-5.2` Add bounded in-memory LRU frame cache + fast JPEG/raw RGB FFmpeg decode (off UI thread, latest-request wins) + cancel stale decodes on rapid scrub
- [~] `P5-5.3` Clear stale preview frame immediately when playhead enters an empty gap or switches clips so adjacent frames never bleed across boundaries
- [~] `P5-5.4` Implement real `Full` / `1/2` / `1/4` preview resolution scaling (`1280px` / `640px` / `320px` + fast decoder flags) and proxy integration
- [~] `P5-5.5` Optimize `ProgramMonitor` live playback sync (tighten seek tolerance to `120ms`, responsive playhead, avoid blocking UI thread, smooth layered preview of text/stickers/images/animations)
- [~] `P5-5.6` Keep GPU acceleration (`D3D11Backend`) strictly where verified (`GT 730 FL 11_0` / `Vega 7` / WARP fallback) and document honestly

### Phase 6 — Clip-Based Effects & Transitions
- [x] `P6-6.1` Selection model for `selectedEffectInstanceId` and `selectedTransitionId` in `TimelineModel` + UI wiring in `InspectorPanel.qml` (built, Transition Inspector visually verified)
- [x] `P6-6.2` Effect stack backend actions: select, add, remove, reorder, enable/disable, edit parameters, reset, copy/paste effect settings, and `fx:<id>:<param>` keyframe evaluation (unit tested)
- [x] `P6-6.3` Transition actions: select, move along track, resize duration with clamping, remove, replace transition type, toggle enabled (unit tested + UI wired)
- [~] `P6-6.4` Display applied effects on clip body as clickable badges/pills (highlighting selected effect with light-blue border)

### Phase 7 — Professional Effect Library (30 Genuine Effects)
All 30 registered in `effects/EffectRegistry.{h,cpp}` and **verified via real FFmpeg 9.0.2 execution** (`testUpgradeEffectsAndTransitionsWithFfmpeg`):
- [x] 1–30: Gaussian Blur, Motion Blur, Radial Blur, Directional Blur, Glow, Bloom, Lens Flare, Light Leak, Vignette, Film Grain, Chromatic Aberration, RGB Split, Glitch, VHS, Retro Film, Sharpen, Edge Detection, Mosaic, Pixelate, Wave Distortion, Ripple, Lens Distortion, Zoom Blur, Color Temperature, Cinematic Teal & Orange, Black & White, Sepia, HSL Color Adjust, Exposure & Contrast, Gradient Overlay

### Phase 8 — Transition Library (30 Functional Transitions)
All 30 registered in `effects/EffectRegistry.{h,cpp}` and **verified via real FFmpeg 9.0.2 `xfade` execution** (`testUpgradeEffectsAndTransitionsWithFfmpeg`):
- [x] 1–30: Cross Dissolve, Dip to Black, Dip to White, Fade Through Color, Push Left/Right/Up/Down, Slide Left/Right, Wipe Left/Right, Iris Circle, Iris Diamond, Zoom In, Zoom Out, Cross Zoom, Spin, Flip Horizontal/Vertical, Blur Dissolve, Radial Wipe, Clock Wipe, Split Screen, Glitch Transition, RGB Split Transition, Light Leak Transition, Film Burn, Pixelate Transition, Luma Fade

---

## P2 — Titles, Stickers, Masks/Overlays & Audio Studio

### Phase 9 — Text, Titles & Animation (30 Editable Templates)
- [x] `P9-9.1` Rich `ClipItem` text properties implemented in `TimelineTypes.{h,cpp}` & `TimelineModel.{h,cpp}`
- [x] `P9-9.2` All 30 editable title templates implemented in `SubtitleCodec::titleTemplatesVariant()` & catalog UI (`LeftBrowserPanel.qml`)
- [x] `P9-9.3` Text animations (`fade`/`slide_up`/`slide_left`/`pop`/`bounce`/`typewriter`/`reveal`/`zoom`) implemented in `SubtitleCodec::renderStyledTextImage()` & `ProgramMonitor.qml` (gradient PNG parity visually verified)
- [x] `P9-9.4` User text preset save/load/remove implemented in `SubtitleCodec` (unit tested) & wired in `InspectorPanel.qml`

### Phase 10 — Stickers (30 Original Colorful Animated Stickers)
- [x] `P10-10.1` All 30 original colorful vector SVG stickers generated in `SubtitleCodec::generateStickerSvg()` with procedural animation metadata (`SUBSCRIBE`/`FOLLOW` overflow fixed & visually verified)
- [x] `P10-10.2` Original artwork only (no copyrighted third-party brand logos)
- [x] `P10-10.3` Drag-drop, `+` insert, live animation preview, and PNG rasterization (`rasterizeStickerPng`) wired & verified in parity export MP4

### Phase 11 — Image & Overlay Controls + Masks
- [x] `P11-11.1` Mask & overlay properties added to `ClipItem` (`rect`, `rounded_rect`, `circle`, `ellipse`, `triangle`, `diamond`, `hexagon`, `star`, `heart`, `custom` + crop/fit/border/shadow/anchor) & unit tested
- [x] `P11-11.2` `renderMaskAlphaPng()` wired & verified in `ExportEngine.cpp` (`alphamerge` frame-size fix verified); `MaskPreviewOverlay` `Canvas` matching `buildMaskPath` added in `ProgramMonitor.qml` for live 10-shape matte cutout preview (export uses true alpha compositing)
- [~] `P11-11.3` Direct mouse drag reposition + interactive corner resize handles added in `ProgramMonitor.qml` (handles visible on `ui_editor_fixed.png`)

### Phase 12 — Audio Workspace
- [x] `P12-12.1` Advanced clip-level audio properties added (`eqMidFreq`, `highPassHz`, `lowPassHz`, `voiceEnhance`, `duckingAmount`, `pitchSemitones`, `crossfadeSec`, `monoDownmix`, `limiterEnabled=true`)
- [x] `P12-12.2` Safe gain staging limiter protection + `AudioEngine::clippingDetected` flag added & visually verified on `AudioMixerDialog.qml` (`qa4_mixer.png`)
- [x] `P12-12.3` FFmpeg filter chains added & unit tested in `AudioEngine::buildFfmpegAudioFilters()`
- [~] `P12-12.4` Accurate audio seeking, waveform display, fade envelope, mute/solo/track controls (waveform + fade envelope visually verified on `ui_editor_fixed.png`)

---

## P3 — Inspector, Export Parity, CLI Workspace, Stability & Release

### Phase 13 — Inspector & Live Preview
- [x] `P13-13.1` Upgraded `ui/InspectorPanel.qml` to adapt to selected Clip, Video, Audio, Text, Image, Sticker, Mask, Effect instance, or Transition (`ColorRow.palette` -> `swatches` fixed, flat user text preset bug fixed, `ScrollView` right-edge clipping fixed)
- [x] `P13-13.2` Immediate preview feedback + reset, enable/disable, keyframe, and undo/redo controls wired & visually verified across Basics, Video, Audio, FX, and Transition Inspector tabs

### Phase 14 — Export & Render Parity
- [x] `P14-14.1` Pairwise `xfade` transitions (`setsar=1`) + dip/color fades wired & verified in parity export (`wipe_left` frame inspected)
- [x] `P14-14.2` SVG sticker rasterization via `SubtitleCodec::rasterizeStickerPng()` wired & verified in parity export
- [x] `P14-14.3` High-DPI styled text PNG overlay rendering wired & verified in parity export
- [x] `P14-14.4` Mask PNG + `alphamerge` (with aspect-ratio transparent pad fix), crop, fit/fill/stretch, and border wired & verified in parity export
- [x] `P14-14.5` Upgraded `ui/ExportDialog.qml` with dark header/footer, typography, and saturated blue `Export Video` CTA; visually verified on `qa2_export.png` & exported MP4s verified via `ffprobe` + frame grabs

### Phase 15 — CLI / Agent Workspace
- [x] `P15-15.1` Inspected installed CLIs (`opencode v2.5.1`, `claude 2.1.357`, `codex 0.172.0`) and documented Windows `.ps1` ExecutionPolicy behavior
- [x] `P15-15.2` Fixed `.cmd`/`.exe` executable resolution + version probing in `AgentTerminalManager.cpp` (no ExecutionPolicy bypass)
- [~] `P15-15.3` Implemented `opencode run`, `claude -p`, `codex exec`, project working directory sync, and Win32 `CreateProcessW` `launchInteractiveConsole()` launcher (built; pending manual interactive click test)
- [x] `P15-15.4` Implemented loopback-only token-authenticated HTTP/JSON bridge (`GET /state`, `GET /actions`, `POST /execute`) with TCP `Content-Length` buffering & unit tested (`401`/`200`/destructive block)
- [x] `P15-15.5` Upgraded `ui/AgentTerminalDialog.qml` with dark header/footer, wrapped version badges, `Launch Interactive Window` button, live loopback bridge status, and destructive toggle; visually verified on `qa2_agent.png`

### Phase 16 — Autosave, Recovery & Stability
- [x] `P16-16.1` Verified atomic autosave, `.bak`, `preserveRecoveryOnExit`, `recoverProject`, `discardRecovery`, missing media `relinkMedia`, undo/redo invariants, and clean `closeProject` (`testRecoveryAndRelink` passing in `or_foundation_tests.exe`)

### Phase 17 — QA & Release
- [x] `P17-17.1` Build cleanly (0 errors, 0 warnings), full `or_foundation_tests.exe` passed **20/20** (0 failed, 0 skipped) with real `sample-media/` + isolated `ORSTUDIO_TEST_DATA_DIR`
- [x] `P17-17.2` Visual QA screenshots captured & inspected for Welcome, Main Editor/Timeline, Transition/Video/FX/Audio Inspector tabs, `ExportDialog`, `AgentTerminalDialog`, `SettingsDialog`, and `AudioMixerDialog` (0 QML runtime warnings)
- [x] `P17-17.3` Verified real exported parity MP4 via `ffprobe` + frame grabs (`parity_frame_1_1s.png`, `parity_frame_transition.png`) showing `wipe_left` transition, `star` mask, `SUBSCRIBE` SVG sticker, and gradient title
- [x] `P17-17.4` Updated `ADDFEATUREFIX.md`, `HANDOFF.md`, and `ROADMAP.md`
- [x] `P17-17.5` Staged portable bundle (`dist/ORStudioPro-portable/`), built Inno Setup installer (`dist/ORStudioPro-Setup-1.0.0-x64.exe`), packaged `ORStudioPro-1.0.0-win64-portable.zip` + `ORStudioPro-1.0.0-win64-full-bundle.zip` (both portable + setup EXE), wrote `dist/SHA256SUMS.txt`, and verified stripped-PATH portable launch (`ExitCode: 0`)
- [x] `P17-17.6` Commit verified milestones cleanly on `main` (preserving history)
