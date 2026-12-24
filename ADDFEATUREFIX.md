# ADDFEATUREFIX.md — OR Studio Pro Master Upgrade Specification

**Project:** `C:\Users\hayde\OneDrive\Desktop\or-studio-pro`  
**Developer:** hayder ali  
**Test Media:** `C:\Users\hayde\OneDrive\Desktop\or-studio-pro\sample-media`  
**UI Reference:** `C:\Users\hayde\OneDrive\Desktop\or-studio-pro\ref-ui-sample\lower-ui-timeline-design.png` (mandatory)  
**Active Toolchain:** CMake 4.4.4 + Ninja 1.13.2 + MinGW-w64 GCC 13.1.0 (C++20) + Qt 6.8.3 `mingw_64` + D3D11 + WASAPI + FFmpeg 9.0.2 CLI + Inno Setup 6.7.3  
**Updated:** 2026-12-24

Statuses: `[ ]` Pending | `[~]` Code Written (Pending Build/QA) | `[x]` Verified Done

> **Final Clean Release v1.0.0 Built & Verified (2026-12-24 23:44 +06:00):** **20/20** prior `[~]` tasks verified `[x]` (**0** `[~]` remaining). Fresh clean Release build (`build/` wiped & rebuilt, 73/73 targets, 0 errors/warnings), `or_foundation_tests.exe` **20/20** pass (`18231ms`), fresh `dist/` packages staged/zipped/installed/verified (`ORStudioPro-portable/`, `ORStudioPro-1.0.0-win64-portable.zip`, `ORStudioPro-Setup-1.0.0-x64.exe`, `ORStudioPro-1.0.0-win64-full-bundle.zip`, `SHA256SUMS.txt`). See `HANDOFF.md`.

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
- [x] `P1-1.2` Fix Recent Projects refresh (`exists` check on load/focus) and ensure clicking valid recent entries always opens reliably (plus double-click/Enter support) (fixed `WelcomeScreen.qml` `filteredRecent` binding to `projectModel.recentProjects` so `X` remove updates UI immediately, added `Enter`/`double-click` support, and wrapped `ProgramMonitor` `9:16` empty-state text; verified `(missing)` amber flag, red error banner, Search, `Open` button, `X` remove, & `Shorts / Reels`; see `p1_2_*.png`)
- [x] `P1-1.3` Add save directory/path input + `Browse...` (`FolderDialog`) to New Project dialog in `WelcomeScreen.qml` (added dark header/footer/ComboBoxes + dark popup, explicit height preventing footer overlap, and `sanitizedProjectFileName()` matching `ProjectModel`; verified `Demo:Test*<1>` → `Demo_Test__1_.orsp` created `3563 B`, opened in Editor, & added to Recent; see `p1_3_dark_popup.png`, `p1_3_ready_to_create.png`, `p1_3_created_editor.png`)
- [x] `P1-1.4` Persist & restore last working project option and recent project history via `Settings` (verified live: relaunch auto-opened `ManualQA_Proj` directly in Editor, `mqa1_relaunch.png`)
- [x] `P1-1.5` Implement atomic periodic autosave, crash recovery banner/restore, and safe project state preservation on `onClosing` (added `activeRecoveryEntry` & amber Editor recovery banner in `ui/Main.qml` so `restoreLastProject` auto-open surfaces `Recover`/`Discard` immediately without hiding behind Welcome; rebuilt cleanly & live-verified periodic 15s autosave, `onClosing` exit autosave leaving original `.orsp` intact, `Recover` → `recovered (unsaved)` + keeping autosave until save, `Ctrl+S` → commits marker + creates `.bak` + deletes autosave, and `Discard` → deletes autosave & persists across relaunch; multi-entry fallback preserved unrelated `ManualQA_Proj` entry; see `p1_5_step2_autoopen_banner.png`, `p1_5_final_after_recover.png`, `p1_5_final_after_save.png`, `p1_5_final_after_discard.png`, `p1_5_final_relaunch_clean.png`)
- [x] `P1-1.6` Verify resource shutdown cleanly on exit (all 7 subsystem destructors stop timers/workers/QProcess/SQLite/D3D11; `main.cpp` shuts down DB, D3D11, logger cleanly with `Exited with code 0`)

### Phase 2 — UI & UX
- [x] `P2-2.1` Add centralized typography scale tokens in `Theme.qml` increasing existing small UI text sizes by ~4px while preserving layout hierarchy and preventing clipping/overflow (all QML panels/dialogs updated & built cleanly)
- [x] `P2-2.2` Upgrade readability across all panels & dialogs (visually verified on Welcome, Editor, `ExportDialog`, `AgentTerminalDialog`, `SettingsDialog`, `AudioMixerDialog`, and `InspectorPanel` tabs; 0 QML warnings)
- [x] `P2-2.3` Make `Export` button a clearly visible saturated blue button (`#2563EB` / `#3B82F6` hover) with crisp white readable text (`TopBar` visually verified + `ExportDialog` updated)
- [x] `P2-2.4` Apply light-blue selection border (`#7DD3FC`) around selected timeline clips, transitions, and effect bars with immediate drag/resize feedback (visually verified on `ui_editor_fixed.png`)

### Phase 3 — Media Import & Timeline Interaction
- [x] `P3-3.1` Implement reliable drag-and-drop (fixed `preventStealing: true` + `onCanceled` on all 5 catalog `MouseArea`s in `ui/LeftBrowserPanel.qml`; live-verified Effects, Text, Transitions, Media, and Stickers drag/drop with clean ghost tracking & release)
- [x] `P3-3.2` Ensure dropped objects and `+` button clicks insert at the current playhead position (fixed `HoverHandler` & Media `z: 2` + `ScrollView` `contentWidth: availableWidth` in `ui/LeftBrowserPanel.qml`; live-verified `+` clicks and drags insert at exact playhead across Media, Text, Effects, Stickers, and Transitions: `v_p3_2_text_plus.png`, `p3_2b_media_plus.png`, `p3_2b_tr_plus.png`, `p3_2c_fx_plus.png`, `p3_2_stk_plus.png`)
- [x] `P3-3.3` Add hover-visible `+` quick-insert button on Media, Text, Effects, Transitions, and Sticker items (visually verified across all 5 catalogs: `p3_3_media_hover_plus.png`, `p10_1_stickers_grid.png`, `mqa2_fx_browser.png`, `mqa3_text_browser.png`, `mqa3_trans_browser.png`)
- [x] `P3-3.4` Support individual selection, smooth live movement preview, edge trimming, deletion, duplication, replacement (`Replace Clip`), and cross-track dragging with undo/redo for all operations (live-verified trim/cross-track/dup/del/undo/redo/Favorites + `Replace Selected Clip` `video-1.mp4`→`video-2.mp4` + `Ctrl+Z` revert: `p3_4_v1_selected.png`, `p3_4_v1_replaced_by_v2.png`, `p3_4_replace_undone.png`)
- [x] `P3-3.5` Display applied clip effects as individually selectable chips/bars on timeline clips and transitions as individually selectable/movable/resizable/removable/replaceable timeline objects (live-verified: `w_p6_4_fx_pill.png`, `q_tr_sel.png`, `w_p3_5_tr_move.png`, `w_p3_5_tr_resize.png`, `p3_5_tr_removed.png`, `p3_1_trans_on_v1.png`, `p3_2b_tr_plus.png`)

---

## P1 — Dynamic Multitrack, Playback Performance, Effects/Transitions & Export Parity

### Phase 4 — Dynamic Multitrack System
- [x] `P4-4.1` Enforce dynamic tracks with a hard maximum of **20 tracks** per project (`TimelineModel::kMaxTracks = 20`) — unit tested (21st rejected)
- [x] `P4-4.2` Update `+` Add Track menu with: `Video`, `Text`, `Image`, `Audio`, `Caption` (verified live on `mqa2_add_track_menu.png`; note white Basic menu chrome)
- [x] `P4-4.3` Upgrade per-track context menu (`...` and right-click): `Add Layer Above`, `Add Layer Below`, `Rename`, `Mute` / `Visibility`, `Lock`, `Solo`, `Sync Lock`, `Delete` (verified live on `mqa3_track_menu.png` + unit tested; note white Basic menu chrome)
- [x] `P4-4.4` Enforce track ordering rules: overlays (Text/Caption/Image/Sticker/extra Video) above Main Video; Audio tracks below Main Video (live-verified `p4_4_tracks_ordered.png`: `Caption 1`, `Text 1`, `Overlay`, `Video 2` above `Main Video`, `Audio` below)
- [x] `P4-4.5` Implement smart track placement (`findOrCreateCompatibleTrack`): reuse compatible track if playhead region is free / after last clip; if overlapping an occupied clip, pick another free compatible track or create one (up to 20) — fixed `addTrack("image")` ordering & `sticker` matching so stickers create `Image 2` above `Overlay` instead of hiding on `Video 2`; live-verified `p4_5_text_reused_track.png`, `p4_5_text_new_track.png`, `p4_5_sticker_new_image2.png`
- [x] `P4-4.6` Keep horizontal timeline scrollbar always visible (`ScrollBar.AlwaysOn`) and taller (`14px`), provide working vertical scrollbar (`ScrollBar.AlwaysOn`), smooth zoom (Ctrl+Wheel + slider), snapping indicator line, and playhead navigation — added cyan `snapGuideLine` in `ui/TimelinePanel.qml`; live-verified H/V scrollbar drag, zoom slider, `Ctrl+Wheel`, and cyan snap line at `00:00:05:00` (`p4_6_zoom_slider.png`, `p4_6_hscroll_drag.png`, `p4_6_vscroll_drag.png`, `p4_6_snap_at_5s.png`, `p4_7_overlay_hidden_with_sticker.png`)
- [x] `P4-4.7` Preserve `lower-ui-timeline-design.png` design language and proper compositing/audio routing order (live-verified `p4_7_overlay_hidden_real.png` + `p4_6_vscroll_drag.png`: hiding `Overlay` reveals `video-1.mp4` underneath `Image 2` `SUBSCRIBE` sticker and `Text 1` title; timeline headers, Cover slot, terracotta/purple/teal/navy clips, hatched transitions, waveforms & fade envelopes match reference)

### Phase 5 — Playback & Preview Performance
- [x] `P5-5.1` Replace rounded `0.1s` scrub key with exact frame-index keying (`round(srcSec * fps)`) so scrubbing/playhead NEVER displays an adjacent clip's or wrong timestamp frame (verified live with `Overlay` hidden: `00:00:02:00` → `02:01` → `02:02` → `02:01` diffs `11.044`/`11.766`/`13.931`/`0.000`, `02:01` matches direct `ffmpeg -ss 2.033`, cut `06:19`/`06:25` clean; see `p5_1_step_f*.png`, `ref_v1_2033.png`)
- [x] `P5-5.2` Add bounded in-memory LRU frame cache + fast JPEG/raw RGB FFmpeg decode (off UI thread, latest-request wins) + cancel stale decodes on rapid scrub (verified live: `v2 -> v1 -> v2 -> v1` rapid scrub clears stale `video-2` frame immediately at `t+150ms` and settles on exact `video-1` `00:00:01:28`, `video-2` `00:00:07:28`, and `video-1` `00:00:02:29` with paired `raw_*.jpg`/`prv_*.jpg` cache; see `p5_2_*.png`)
- [x] `P5-5.3` Clear stale preview frame immediately when playhead enters an empty gap or switches clips (verified live: `video-1` -> `video-2` cleared stale frame in `mqa3_scrub_v2_quarter.png`, empty gap showed `"No clip under playhead"` in `mqa3_scrub_gap.png`)
- [x] `P5-5.4` Implement real `Full` / `1/2` / `1/4` preview resolution scaling (`1280px` / `640px` / `320px` + fast decoder flags) and proxy integration (verified live: generated `960x540` `h264` proxy for `video-1.mp4`, fixed missing `ProjectModel::mediaChanged` → `PlaybackController::refreshLayers` connection so `Switch to Proxy Media` refreshes immediately without stepping, and verified `1280x720` / `640x360` / `320x180` proxy preview JPGs + `Switch to Original Media`; see `p5_4_verify_*.png`)
- [x] `P5-5.5` Optimize `ProgramMonitor` live playback sync (verified live: `Space` played smoothly at `63.0 fps`, playhead advanced `00:00:00` → `00:01:10`, `mqa3_playing.png`)
- [x] `P5-5.6` Keep GPU acceleration (`D3D11Backend`) strictly where verified (`GT 730 FL 11_0` / `Vega 7` / WARP fallback) and document honestly (live-verified `p5_6_settings_gpu.png` + log: `Direct3D 11 | NVIDIA GeForce GT 730 | 4031 MB | FL 11_0 | HLSL: ok`, WARP fallback path verified in `D3D11Backend.cpp`, `h264_nvenc`/`hevc_nvenc` honestly skipped on Fermi GT 730)

### Phase 6 — Clip-Based Effects & Transitions
- [x] `P6-6.1` Selection model for `selectedEffectInstanceId` and `selectedTransitionId` in `TimelineModel` + UI wiring in `InspectorPanel.qml` (built, Transition Inspector visually verified)
- [x] `P6-6.2` Effect stack backend actions: select, add, remove, reorder, enable/disable, edit parameters, reset, copy/paste effect settings, and `fx:<id>:<param>` keyframe evaluation (unit tested)
- [x] `P6-6.3` Transition actions: select, move along track, resize duration with clamping, remove, replace transition type, toggle enabled (unit tested + UI wired)
- [x] `P6-6.4` Display applied effects on clip body as clickable badges/pills (highlighting selected effect with light-blue border) (live-verified `w_p6_4_fx_pill.png`: clicking `Gaussian Blur` pill highlights `#7DD3FC` on pill & Inspector FX card)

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
- [x] `P10-10.1` All 30 original colorful vector SVG stickers generated in `SubtitleCodec::generateStickerSvg()` with procedural animation metadata (fixed `stkScroll` `contentWidth: availableWidth` + `width: Math.max(0, stkScroll.availableWidth - 10)` in `ui/LeftBrowserPanel.qml`; live-verified 2-column grid in `p10_1_stickers_grid.png`)
- [x] `P10-10.2` Original artwork only (no copyrighted third-party brand logos)
- [x] `P10-10.3` Drag-drop, `+` insert, live animation preview, and PNG rasterization (`rasterizeStickerPng`) wired & verified in parity export MP4

### Phase 11 — Image & Overlay Controls + Masks
- [x] `P11-11.1` Mask & overlay properties added to `ClipItem` (`rect`, `rounded_rect`, `circle`, `ellipse`, `triangle`, `diamond`, `hexagon`, `star`, `heart`, `custom` + crop/fit/border/shadow/anchor) & unit tested
- [x] `P11-11.2` `renderMaskAlphaPng()` wired & verified in `ExportEngine.cpp` (`alphamerge` frame-size fix verified); `MaskPreviewOverlay` `Canvas` matching `buildMaskPath` added in `ProgramMonitor.qml` for live 10-shape matte cutout preview (export uses true alpha compositing)
- [x] `P11-11.3` Direct mouse drag reposition + interactive corner resize handles added in `ProgramMonitor.qml` (verified live on `images-1.jpg`: detected BR handle `(1072,448)`, dragged inward to shrink cleanly revealing `video-1.mp4`, dragged canvas to reposition up-right, `Ctrl+Z` x2 reverted `posY`+`posX` — minor note: `posX`/`posY` push 2 undo steps; see `p11_3_*.png`)

### Phase 12 — Audio Workspace
- [x] `P12-12.1` Advanced clip-level audio properties added (`eqMidFreq`, `highPassHz`, `lowPassHz`, `voiceEnhance`, `duckingAmount`, `pitchSemitones`, `crossfadeSec`, `monoDownmix`, `limiterEnabled=true`)
- [x] `P12-12.2` Safe gain staging limiter protection + `AudioEngine::clippingDetected` flag added & visually verified on `AudioMixerDialog.qml` (`qa4_mixer.png`)
- [x] `P12-12.3` FFmpeg filter chains added & unit tested in `AudioEngine::buildFfmpegAudioFilters()`
- [x] `P12-12.4` Accurate audio seeking, waveform display, fade envelope, mute/solo/track controls (real MP3 waveform + fade envelopes verified on `mqa2_real_media.png`; mute toggle verified on `mqa3_audio_muted.png`)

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
- [x] `P15-15.3` Implemented `opencode run`, `claude -p`, `codex exec`, project working directory sync, and Win32 `CreateProcessW` `launchInteractiveConsole()` launcher (fixed `AgentTerminalDialog.qml` ComboBox default `currentIndex` mismatch where `PowerShell` showed while `selectedRuntime` was `"opencode"`; rebuilt cleanly & live-verified `launchInteractiveConsole()` for `opencode`→`opencode.exe` with project dir arg, `claude`→`claude.exe`, `codex`→`codex.exe` all `ok=1`; verified ComboBox/`+ New Session` match, tab switching, live `ORSTUDIO_API_URL`/`ORSTUDIO_API_TOKEN`/`CWD` inside embedded PowerShell returning `OK=True`, and `Run API` + Audit Log; see `p15_3_retest_initial.png`, `p15_3_retest_new_session.png`, `p15_3_live_ps_bridge.png`, `p15_3_live_run_api.png`, `p15_3_live_tabs_switch.png`)
- [x] `P15-15.4` Implemented loopback-only token-authenticated HTTP/JSON bridge (`GET /state`, `GET /actions`, `POST /execute`) with TCP `Content-Length` buffering & unit tested (`401`/`200`/destructive block)
- [x] `P15-15.5` Upgraded `ui/AgentTerminalDialog.qml` with dark header/footer, wrapped version badges, `Launch Interactive Window` button, live loopback bridge status, and destructive toggle; visually verified on `qa2_agent.png`

### Phase 16 — Autosave, Recovery & Stability
- [x] `P16-16.1` Verified atomic autosave, `.bak`, `preserveRecoveryOnExit`, `recoverProject`, `discardRecovery`, missing media `relinkMedia`, undo/redo invariants, and clean `closeProject` (`testRecoveryAndRelink` passing in `or_foundation_tests.exe`)

### Phase 17 — QA & Release
- [x] `P17-17.1` Build cleanly (0 errors, 0 warnings), full `or_foundation_tests.exe` passed **20/20** (0 failed, 0 skipped) with real `sample-media/` + isolated `ORSTUDIO_TEST_DATA_DIR`
- [x] `P17-17.2` Visual QA screenshots captured & inspected for Welcome, Main Editor/Timeline, Transition/Video/FX/Audio Inspector tabs, `ExportDialog`, `AgentTerminalDialog`, `SettingsDialog`, and `AudioMixerDialog` (0 QML runtime warnings)
- [x] `P17-17.3` Verified real exported parity MP4 via `ffprobe` + frame grabs (`parity_frame_1_1s.png`, `parity_frame_transition.png`) showing `wipe_left` transition, `star` mask, `SUBSCRIBE` SVG sticker, and gradient title
- [x] `P17-17.4` Updated `ADDFEATUREFIX.md`, `HANDOFF.md`, and `ROADMAP.md`
- [x] `P17-17.5` Staged fresh portable bundle (`dist/ORStudioPro-portable/`, 1,369 files, 113.90 MB), built fresh Inno Setup installer (`dist/ORStudioPro-Setup-1.0.0-x64.exe`, 31.57 MB), packaged `ORStudioPro-1.0.0-win64-portable.zip` (45.29 MB) + `ORStudioPro-1.0.0-win64-full-bundle.zip` (76.44 MB), wrote `dist/SHA256SUMS.txt`, and verified clean-PATH smoke-test, extracted portable ZIP launch/create/open/import/preview/timeline/export (`1280x720` H.264/AAC MP4 `12.0s`), and silent per-user install + uninstall
- [x] `P17-17.6` Commit verified milestones cleanly on `main` (preserving history)
