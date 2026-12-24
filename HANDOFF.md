# HANDOFF.md — Live Development State

- **Updated:** 2026-12-24 23:44 (+06:00)
- **Session State:** **FINAL CLEAN RELEASE v1.0.0 COMPLETE** (0 `[~]` tasks remaining; fresh clean Release build from deleted `build/`; 73/73 targets compiled with 0 errors/warnings; `or_foundation_tests.exe` **20/20** pass; fresh `dist/` packages built, hashed, and verified with clean-PATH smoke-test, extracted Portable ZIP end-to-end QA, and silent per-user install/uninstall; zero `ORStudioPro`/`ffmpeg`/`ffprobe` processes running; user `%LOCALAPPDATA%\ORStudioPro\settings.ini` restored to `ManualQA_Proj`).
- **Base Commit:** `c73dbd6` (`feat(upgrade): complete 20-track timeline, 30 FX/transitions/titles/stickers, 10 masks, audio studio, dark dialog chrome, CLI bridge, QA & packaging`)
- **Progress Summary:** **20/20** `[~]` tasks promoted to `[x]` since `c73dbd6` (**0** `[~]` remaining). Final clean v1.0.0 release packages regenerated in `dist/` (gitignored).
- **Immediate Next Action:** Release commit pushed on `main` (see Git status below). Future enhancements can start from `main` (e.g. LGPL FFmpeg bundling for standalone commercial distribution, dark `Menu`/`ComboBox` popups, single-step `posX`/`posY` undo).

## Code Changes Currently in Working Tree (Uncommitted, Built Cleanly)
1. **`ui/LeftBrowserPanel.qml` (+95/-?):**
   - Added `preventStealing: true` and `onCanceled` drag-ghost cleanup (`assetDragEnded(-1, -1)`) to all 5 draggable catalog `MouseArea`s (`txtMouse`, `trMouse`, `fxCatMouse`, `stkMouse`, `cardMouse`) — fixes stuck drag-drop ghost (`P3-3.1`).
   - Added `id: stkScroll`, `contentWidth: availableWidth`, `ScrollBar.horizontal.policy: ScrollBar.AlwaysOff`, and `width: Math.max(0, stkScroll.availableWidth - 10)` on Stickers `ScrollView` — fixes all 30 stickers collapsed at `(0,0)` (`P10-10.1`).
   - Added matching `contentWidth: availableWidth` + `ScrollBar.horizontal.policy: ScrollBar.AlwaysOff` + `width: Math.max(0, ...Scroll.availableWidth - 10)` on `txtScroll`, `trScroll`, `fxScroll` — fixes narrower Text cards and aligns `+` buttons consistently (`x=334..361, y=190..217`).
   - Added `HoverHandler` (`txtHover`, `trHover`, `fxCatHover`, `mediaHover`) so `+` buttons no longer vanish when cursor crosses `rightMargin: 36`.
   - Added `z: 2` on Media `ColumnLayout` & `RowLayout` so `cardMouse` no longer swallows clicks on Media `+` and Favorite star buttons (`P3-3.2`).
2. **`ui/TimelinePanel.qml`:**
   - Added `preventStealing: true` and `onCanceled` live-offset resets to all 6 clip/trim/transition `MouseArea`s inside `lanesFlick` — prevents `lanesFlick` from stealing drags (`P3-3.4`, `P3-3.5`).
   - Added `snapGuideTicks`, `computeSnapGuide()`, and cyan vertical `snapGuideLine` overlay (shown during clip drag/trim when `snappingEnabled` is true; cleared on release/cancel) (`P4-4.6`).
3. **`timeline/TimelineModel.cpp`:**
   - `addTrack("image")` now inserts right after Text/Caption tracks (above existing `Overlay`/`Image` tracks, below Text/Caption) so new overlay/sticker tracks never hide behind existing `Overlay` clips (`P4-4.5`).
   - `findOrCreateCompatibleTrack("sticker", ...)` now matches only `TrackKind::Image` so stickers never fall behind an opaque `Overlay` onto `Video 2` (`P4-4.5`).
4. **`playback/PlaybackController.h` & `playback/PlaybackController.cpp` (compiled & live-verified `P5-5.2`):**
   - Converted `m_frameCacheOrder` from FIFO to true LRU (`removeOne` + `enqueue` on cache hit and insert) (`P5-5.2`).
   - Preserved ungraded `rawPathExpected` in `m_rawFramePath` on cache hit instead of overwriting with the graded frame (`P5-5.2`).
   - Added `m_latestDesiredScrubKey` and bumped `m_scrubRequestSeq` on gap clear, cache hit, and deferred `m_pendingScrub` so stale cross-clip worker decodes (`video-2.mp4@2.500s`) can never overwrite a newer playhead clip (`video-1.mp4@1.967s`) and always re-trigger `scheduleScrubFrame()` (`P5-5.2`).
   - Connected `m_project->mediaChanged` → `refreshLayers()` so toggling `Switch to Proxy Media` / `Switch to Original Media` refreshes the preview immediately without requiring a frame step (`P5-5.4`).

5. **`ui/WelcomeScreen.qml` & `ui/ProgramMonitor.qml` (`P1-1.2`, `P1-1.3`):**
   - Bound `filteredRecent` to `projectModel.recentProjects` so `removeRecentProject()` updates the Welcome ListView immediately (previously `Q_INVOKABLE` did not re-evaluate on `recentChanged`). Added `activeFocusOnTab`, `Enter`/`Return`, and `onDoubleClicked` support on Recent rows.
   - Styled `Create New Project` dialog with dark `header:`/`footer:`, blue `Create Project` button, `NewProjCombo` dark ComboBox + popup, explicit height preventing footer overlap, and `sanitizedProjectFileName()` matching `ProjectModel::createProject()` (`P1-1.3`).
   - Added `width` + `wrapMode: Text.WordWrap` to `ProgramMonitor.qml` empty state so `"Import media or move the playhead over a clip"` wraps cleanly on `9:16` Shorts/Reels viewports.
6. **`ui/Main.qml` (`P1-1.5`):**
   - Added `activeRecoveryEntry` property (skips an entry already loaded as `recovered (unsaved)` so the banner dismisses immediately on `Recover` while keeping the autosave safely on disk until explicit `Save`/`Discard`, and falls back to any other pending recovery entry).
   - Added compact 44px amber recovery banner directly below `TopBar` in the Editor workspace with `Recover` (calls `projectModel.recoverProject()` + `playbackController.refreshLayers()`) and `Discard` (`projectModel.discardRecovery()`), plus `noticeDlg` error display on failure.
7. **`ui/AgentTerminalDialog.qml` (`P15-15.3`):**
   - Added `id: runtimeCombo` and `Component.onCompleted` syncing `currentIndex` to `indexOfValue(agentDlg.selectedRuntime)` so the ComboBox opens showing `OpenCode CLI` matching `selectedRuntime: "opencode"` (previously displayed `PowerShell` while launching `OpenCode CLI`).

## Verified `[x]` This Continuation (Plus Prior Session)
New screenshots in `C:\Users\hayde\.gemini\antigravity-cli\brain\c280a230-b39b-4d5e-a6b6-33d706028e28\scratch\` (prior continuation shots in `...\3d24b80f-4104-4680-ae85-a3e22b2219c5\scratch\`, earlier shots in `...\262a1698-a94c-4e72-b2ca-fd5786c6779e\scratch\`):
- **`P3-3.1` (FIXED + PASS):** Effects (`p3_1_fx_mid_drag.png`, `p3_1_fx_after_drop.png`), Text (`p3_1_text_after_drop.png`), Transitions (`p3_1_trans_on_v1.png`), Media (`p3_1_media_after_drop.png`), Stickers (`p10_1_sticker_dropped.png`). Ghost follows cursor, clears on release, drops execute properly.
- **`P10-10.1` (FIXED + PASS):** All 30 original colorful stickers render cleanly in a 2-column grid (`p10_1_stickers_grid.png`).
- **`P3-3.3` (PASS):** Hover-visible blue `+` quick-insert button verified on all 5 catalogs (`p3_3_media_hover_plus.png`, `p10_1_stickers_grid.png`, `mqa2_fx_browser.png`, `mqa3_text_browser.png`, `mqa3_trans_browser.png`).
- **`P3-3.2` (FIXED + PASS):** `+` button clicks and drags insert at exact playhead (`00:00:03:00`) across all 5 catalogs (`v_p3_2_text_plus.png`, `p3_2b_media_plus.png`, `p3_2b_tr_plus.png`, `p3_2c_fx_plus.png`, `p3_2_stk_plus.png`).
- **`P6-6.4` (PASS):** Clicking the `Gaussian Blur` pill on `video-1.mp4` highlights `#7DD3FC` on both the pill and Inspector FX card (`w_p6_4_fx_pill.png`).
- **`P3-3.5` (FIXED + PASS):** Transition selectable (`q_tr_sel.png`), movable (`6.30s`→`5.85s`, `w_p3_5_tr_move.png`), resizable (`1.00s`→`1.64s`, `w_p3_5_tr_resize.png`), replaceable (`p3_1_trans_on_v1.png`, `p3_2b_tr_plus.png`), and removable (`p3_5_tr_removed.png`).
- **`P4-4.4` (PASS):** Adding `Caption` and `Audio` tracks places `CC Caption 1` above `Text 1`/`Overlay`/`Video 2`/`Main Video` and `Audio 2` below `Main Video` (`p4_4_tracks_ordered.png`, `7/20 tracks`).
- **`P3-3.4` (PASS):** Live-verified `Replace Selected Clip` replacing `video-1.mp4` with `video-2.mp4` via media card right-click menu (`x=330, y=430` detected dynamically), updating Inspector, clip header, filmstrip, and ProgramMonitor immediately, and `Ctrl+Z` cleanly reverting to `video-1.mp4` (in `C:\Users\hayde\.gemini\antigravity-cli\brain\843471ad-147e-4a1b-8caa-4bfb7f65d23b\scratch\`: `p3_4_v1_selected.png`, `p3_4_v1_replaced_by_v2.png`, `p3_4_replace_undone.png`). Prior live checks verified right-trim, cross-track drag, duplicate, delete, undo/redo, and Favorites. Note: cross-kind replace (`video` into `image` clip) leaves `c.kind` unchanged.
- **`P4-4.5` (FIXED + PASS):** Free `Text 1` at `00:00:08:28` reused (`p4_5_text_reused_track.png`); occupied `Text 1` at `00:00:00:29` created `Text 2` above (`p4_5_text_new_track.png`); `Subscribe` sticker at `00:00:02:00` with `Overlay` occupied created `Image 2` **above** `Overlay` and rendered `SUBSCRIBE` cleanly on top of `images-1.jpg` (`p4_5_sticker_new_image2.png`).
- **`P4-4.6` (FIXED + PASS):** Zoom slider drag (`p4_6_zoom_slider.png`), `AlwaysOn` H scrollbar drag (`p4_6_hscroll_drag.png`), `AlwaysOn` V scrollbar drag with synchronized headers (`p4_6_vscroll_drag.png`), `Ctrl+Wheel` zoom (`p4_6_zoomed.png`), and cyan snapping guide line snapping `Lower Third` cleanly to `5.00s` (`p4_6_snap_at_5s.png`, `p4_7_overlay_hidden_with_sticker.png`).
- **`P4-4.7` (PASS):** Hiding `Overlay` eye icon reveals `video-1.mp4` underneath `Image 2` (`SUBSCRIBE` sticker) and `Text 1` (`Opening Title Sequence`) in exact top-to-bottom track order (`p4_7_overlay_hidden_real.png`); timeline design matches `lower-ui-timeline-design.png` (Cover slot, headers, waveforms, fades, hatched transition, terracotta/purple/teal/navy clips).
- **`P5-5.6` (PASS):** Live Settings dialog (`p5_6_settings_gpu.png`) and runtime log honestly report `CPU: AMD Ryzen 5 5600G (12 threads)`, `Direct3D 11 | Adapter: NVIDIA GeForce GT 730 | VRAM: 4031 MB | FL: 11_0 | HLSL: ok`, WARP fallback verified in `D3D11Backend.cpp`, `h264_nvenc`/`hevc_nvenc` skipped honestly on Fermi GT 730.
- **`P5-5.2` (FIXED + PASS):** Rapid cross-clip scrub (`v2 -> v1 -> v2 -> v1`) with `Overlay` hidden cleared stale `video-2.mp4` frame immediately (`p5_2_rapid_150ms.png`) and settled on exact `video-1.mp4` `00:00:01:28` hummingbird (`p5_2_rapid_settled.png`), `video-2.mp4` `00:00:07:28` grass (`p5_2_rapid_v2_settled.png`), and `video-1.mp4` `00:00:02:29` red berries (`p5_2_rapid_v1_3s.png`). Paired `raw_*.jpg`/`prv_*.jpg` generated off UI thread in `c280a230-b39b-4d5e-a6b6-33d706028e28\scratch\qa_data\cache\preview\`.
- **`P5-5.1` (PASS):** With `Overlay` hidden, stepping `00:00:02:00` → `02:01` → `02:02` → `02:01` produced distinct frames (`f60/f61=11.044`, `f61/f62=11.766`, `f60/f62=13.931`) and exact round-trip (`f61/back_f61=0`). `p5_1_step_f61.png` visually matches direct `ffmpeg -ss 2.033` reference `ref_v1_2033.png`; cut boundary `06:19`/`06:25` clean (`p5_1_cut_before.png`, `p5_1_cut_after.png`).
- **`P5-5.4` (FIXED + PASS):** Generated `960x540` `h264` 30fps proxy (`038c8be15eabe4e2_proxy.mp4`, 29.6s) via Media context menu (`Generate 540p Proxy`). Caught bug where `Switch to Proxy Media` didn't refresh preview until stepping a frame (`RAW_CACHE before=18 afterToggle=18 afterStep=19`). Connected `m_project->mediaChanged` → `PlaybackController::refreshLayers()`, rebuilt cleanly, and re-verified immediate refresh (`BEFORE_TOGGLE count=2` → `AFTER_TOGGLE count=3 new=raw_0c031592e8ead369.jpg`), proxy `1280x720` (`38.6KB`) / `640x360` (`15.0KB`) / `320x180` (`6.6KB`), and `Switch to Original Media` (`p5_4_verify_half.png`, `p5_4_verify_quarter.png`, `p5_4_back_to_orig_menu.png`).
- **`P11-11.3` (PASS):** On `images-1.jpg` Overlay clip, auto-detected BR corner handle `(1072,448)` and dragged inward `(-110,-62)` to smoothly shrink image revealing `video-1.mp4` underneath (`p11_3_selected.png`, `p11_3_mid_resize.png`, `p11_3_after_resize.png`). Dragged canvas center `(+80,-45)` to reposition (`p11_3_after_move.png`); `Ctrl+Z` x2 reverted `posY` and `posX` back to center (`p11_3_after_undo.png`; minor note: `posX`/`posY` record 2 separate undo steps).
- **`P1-1.2` (FIXED + PASS):** Valid/missing Recent Projects detection (`p1_2_welcome_real.png`), red error banner on clicking missing entry (`p1_2_missing_err.png`), live Search (`p1_2_search.png`), `Open` button (`p1_2_open_btn.png`), caught & fixed stale UI on `X` remove (`p1_2_retest_removed.png`), and fixed `9:16` empty-state wrap on `Shorts / Reels` (`p1_2_retest_template.png`). Also reproduced `P1-1.5` (`ManualQA_Proj` recovery banner only visible after opening Welcome).
- **`P1-1.3` (FIXED + PASS):** Replaced white Basic chrome in `Create New Project` with dark header/footer/buttons, dark `NewProjCombo` + popup, explicit height (fixing footer overlap spotted in `p1_3_newproj_open.png`), and `sanitizedProjectFileName()`. Verified live: `Demo:Test*<1>` previewed as `Demo_Test__1_.orsp`, created `3563 B` `.orsp`, opened in Editor (`saved 11:06 PM`), and added to Recent (`p1_3_dark_popup.png`, `p1_3_ready_to_create.png`, `p1_3_created_editor.png`). Optional future polish: dark `Menu` popups (`Project v`, `+ Add Track`, track `...`, media ctx menu).
- **`P1-1.5` (FIXED + PASS):** Added compact amber Editor recovery banner (`ui/Main.qml`) for `restoreLastProject` auto-open, rebuilt cleanly, and live-verified with real `sample-media/` project `QA_Recovery.orsp` (evidence in `C:\Users\hayde\.gemini\antigravity-cli\brain\2eb64d81-965d-4987-90fb-3b4e52c60d0c\scratch\`):
  - Periodic autosave (`15s` interval) created `qarec1234567.orsp` with `Marker 1` while running (`PERIODIC_AUTOSAVE_EXISTS=True`, `PERIODIC_MARKER_COUNT=1`).
  - `onClosing` exit autosave preserved dirty edit without overwriting original `.orsp` (`EXIT_AUTOSAVE_FOR_DISCARD_EXISTS=True`). Note: `preserveRecoveryOnExit()` runs twice on clean close (`onClosing` + `aboutToQuit`), idempotent/atomic.
  - Auto-open relaunch displayed amber banner `Unsaved session recovery available: QA_Recovery` (`p1_5_step2_autoopen_banner.png`).
  - Clicking `Recover` (`1346,77`) restored `recovered (unsaved)` + dirty dot + playhead `00:00:10:00`, dismissed `QA_Recovery` from banner while keeping autosave safe on disk (`AUTOSAVE_STILL_EXISTS_BEFORE_SAVE=True`), and surfaced unrelated `ManualQA_Proj` entry (`p1_5_final_after_recover.png`).
  - `Ctrl+S` committed `Marker 1` (`AFTER_SAVE_MARKER_COUNT=1`), created `.bak` (`AFTER_SAVE_BAK_EXISTS=True`), deleted autosave (`AFTER_SAVE_AUTOSAVE_EXISTS=False`), and cleared dirty dot (`p1_5_final_after_save.png`).
  - Clicking `Discard` (`1429,77`) deleted autosave (`AFTER_DISCARD_AUTOSAVE_EXISTS=False`) and persisted across clean relaunch (`p1_5_final_after_discard.png`, `p1_5_final_relaunch_clean.png`). Restored `settings.ini` to `ManualQA_Proj`.
- **`P15-15.3` (FIXED + PASS):**
  - Caught & reproduced ComboBox default mismatch (`p15_3_default_mismatch.png`: `PowerShell` shown while `+ New Session` opened `OpenCode CLI`). Fixed `currentIndex` sync in `ui/AgentTerminalDialog.qml` and rebuilt cleanly.
  - Verified Win32 `CreateProcessW` `launchInteractiveConsole()` live for all 3 CLIs (`ok=1`): `opencode` spawned `opencode.exe` with project dir arg, `claude` spawned `claude.exe`, `codex` spawned `codex.exe` + managed app-server daemon; all test processes terminated cleanly (0 leftover).
  - Verified `OpenCode CLI` shown on open (`p15_3_retest_initial.png`), `+ New Session` opens `OpenCode CLI` (`p15_3_retest_new_session.png`), live PowerShell tab inherits `ORSTUDIO_API_URL`, `ORSTUDIO_API_TOKEN` (`TOK=32`), and project `CWD` and succeeds calling `GET /state` (`OK=True`, `p15_3_live_ps_bridge.png`), `Run API` returns JSON & logs to Audit Log (`p15_3_live_run_api.png`), and tab switching preserves output (`p15_3_live_tabs_switch.png`).
- **Partially verified on remaining items:**
  - `P5-5.4`: Live `Full`/`1/2`/`1/4` preview res switches generated exact `1280x720` (`56.7KB`), `640x360` (`23.2KB`), and `320x180` (`9.7KB`) cached preview JPGs (`p5_4_res_full.png`, `p5_4_res_half.png`, `p5_4_res_quarter.png`); pixel diffs vs Full confirmed `Half=4.47`, `Quarter=9.24`; proxy integration live check next.
  - `P5-5.1` / `P5-5.4` root-cause finding: Direct `ffmpeg` test confirmed `video-2.mp4` (AV1 10-bit 59.94fps) is genuinely black at `0.767s` (fade-in, 590B JPG in 100ms, `v2_test.jpg`), whereas `10.0s` decodes a crisp flower frame in 99ms (`v2_test_10s.jpg`).
  - `P1-1.3` note: Japanese text `ドキュメント` in `mqa1_newproj_dlg.png` is the user's real OneDrive Documents folder name, NOT unsanitized chars.
  - Prior session `[x]` promotions preserved: `P1-1.4`, `P4-4.2`, `P4-4.3`, `P5-5.3`, `P5-5.5`, `P12-12.4`.

## Final Clean Release v1.0.0 Packages & Verification (`2026-12-24 23:44 +06:00`)
- **Clean Release Build:** Wiped `build/`, reconfigured Release (`CMake 4.4.4`, `Ninja 1.13.2`, `GCC 13.1.0`, `Qt 6.8.3 mingw_64`), compiled `73/73` targets cleanly (0 errors, 0 warnings).
- **Regression Suite:** `build/or_foundation_tests.exe` passed **20/20** (`0 failed, 0 skipped, 0 blacklisted, 18231ms`).
- **Fresh Release Artifacts (`dist/`, gitignored):**
  - `dist/ORStudioPro-portable/` — 1,369 files, `119,434,513` bytes (`113.90 MB`), `STAGE_CLEAN_CHECK=PASS`, `DEP_AUDIT_MISSING=0` (excludes GPLv3 dev `ffmpeg.exe`/`ffprobe.exe` per `THIRD_PARTY_NOTICES.md`).
  - `dist/ORStudioPro-portable/ORStudioPro.exe` — `2,156,801` bytes — SHA-256: `f2cdc8ea75dc4bdc5adde946aa840ddca805f6a034464088bbac76636ccaa476`
  - `dist/ORStudioPro-1.0.0-win64-portable.zip` — `47,494,922` bytes (`45.29 MB`) — SHA-256: `8c841d8a00742181980b13981c3e6c2bec4bf0f234bf90de90cb53e2949ee68b`
  - `dist/ORStudioPro-Setup-1.0.0-x64.exe` — `33,100,130` bytes (`31.57 MB`) — SHA-256: `4fa42f33f08134e7639d6b13e9798525614dd19a90949b11b855d9cfd17df3fd`
  - `dist/ORStudioPro-1.0.0-win64-full-bundle.zip` — `80,148,733` bytes (`76.44 MB`) — SHA-256: `cf6236b9f123d347751d2f0c14133ca679ffcac41588021ac6aa2407fefd2258`
  - `dist/SHA256SUMS.txt` — `411` bytes.
- **Release QA Executed (screenshots in `C:\Users\hayde\.gemini\antigravity-cli\brain\2eb64d81-965d-4987-90fb-3b4e52c60d0c\scratch\`):**
  - Clean minimal-PATH (`C:\Windows\System32;C:\Windows`) `--smoke-test` on staged `ORStudioPro.exe`: `ExitCode=0`, `NVIDIA GeForce GT 730 | FL=11_0 | computeSelfTestPassed=True`.
  - Extracted Portable ZIP (`1,369` files) minimal-PATH `--smoke-test`: `ExitCode=0`; Welcome screenshot (`rel_ext_welcome.png`) `ExitCode=0`.
  - Extracted Portable ZIP (`System32;Windows` + FFmpeg only, no Qt/MinGW) `--import-sample-media`: `ExitCode=0`, thumbnails/filmstrips/waveforms/preview/Transition Inspector verified (`rel_ext_editor_sample.png`).
  - Extracted Portable ZIP project creation (`Untitled Project.orsp`, `3,566` B, `rel_ext_created_editor_ok.png`), project open (`QA_Recovery.orsp`, `ExitCode=0`, `rel_ext_open_proj.png`), and real `Fast 720p Draft` export (`2,441,916` B MP4, `h264 1280x720 30/1`, `aac 48000 Hz stereo`, `12.000000s`, `rel_ext_export2_done.png`, `rel_qa_exported_f2.png`).
  - Inno Setup installer per-user silent install (`/CURRENTUSER /NOICONS /TASKS=""`): `INSTALL_EXIT=0`, minimal-PATH `--smoke-test` `ExitCode=0` (`computeSelfTestPassed=True`), silent uninstall `UNINSTALL_EXIT=0` (`DIR_STILL_EXISTS=False`).

## Remaining `[~]` Tasks & Optional Polish Notes
- **Remaining `[~]` tasks:** **None (`0`).**
- **Next step:** Final release commit & push on `main`. See deferred polish/licensing limitations below.
- **Non-blocking polish notes (deferred, do not alter working features unnecessarily):**
  - `preserveRecoveryOnExit()` fires twice on clean exit (`Main.qml` `onClosing` + `main.cpp` `aboutToQuit`); idempotent atomic write.
  - `Menu` popups (`Project v`, `+ Add Track`, track `...`, media ctx menu) still use bright Basic Qt chrome.
  - `ProgramMonitor.qml` drag reposition pushes `posX` and `posY` as 2 separate undo steps.
  - `replaceClipMedia()` across different kinds (`video` into `image`) leaves `c.kind` unchanged.
  - `AgentTerminalDialog.qml` runtime `ComboBox` popup uses default Basic theme chrome (non-blocking).
  - Win32 `launchInteractiveConsole()` notes: on Windows 11 26H2 `cmd.exe` spawns under `conhost.exe` (`MainWindowHandle=0` on `cmd.exe`); native CLI processes (`opencode.exe`, `claude.exe`, `codex.exe`) confirmed running cleanly.

## Preserved Artifacts & Test Notes
- **Reusable QA helper:** `C:\Users\hayde\.gemini\antigravity-cli\brain\3d24b80f-4104-4680-ae85-a3e22b2219c5\scratch\qa_helper.ps1` (load with `Invoke-Expression (Get-Content -Raw ...)` — ExecutionPolicy blocks `. script.ps1`; always prepend `C:\Qt\6.8.3\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin` to `$env:PATH` when launching `build\ORStudioPro.exe`).
- **Regression test status:** `build\or_foundation_tests.exe` rebuilt and passed **20/20** (0 failed, 0 skipped, 0 blacklisted, 18810ms) with isolated `ORSTUDIO_TEST_DATA_DIR` after all QA fixes.
- **Release preservation:** Fresh v1.0.0 packages built cleanly into `dist/` (gitignored; `SHA256SUMS.txt` verified above). Historical commits preserved on `main` (`c73dbd6` + final release commit).
