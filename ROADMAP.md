# ROADMAP.md — OR Studio Pro Product Roadmap

Statuses: `Pending` | `In Progress` | `Blocked` | `Done`

## Phase 0 — Project Initialization
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P0-01 | Inspect repo, git, sample-media, UI refs | Verify git remote/branch, `.gitignore`, probe all sample media, visually inspect `upper-ui.png` & `lower-ui-timeline-design.png` | — | Repo clean, media probed, both refs analyzed | Done |
| P0-02 | Environment & dependency audit | Verify OS, HW, Qt, GCC/MSVC, CMake, Ninja, FFmpeg, Win32/D3D11 headers, AI CLIs | P0-01 | Active toolchain decided & recorded | Done |
| P0-03 | Author master docs | Create `AGENT.md`, `ROADMAP.md`, `HANDOFF.md` | P0-02 | All 3 root docs accurate and complete | Done |

## Phase 1 — Foundation
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P1-01 | CMake project & modular layout | Root `CMakeLists.txt`, targets (`or_core`, `or_render`), `ORStudioPro.exe` metadata/version resource & `.ico` | P0-03 | CMake configures cleanly with Ninja + Qt 6.8.3 MinGW | Done |
| P1-02 | Core services & logging | `AppInfo`, `Logger` (rotating file + console), `Settings`, `HardwareInfo` probe (CPU/RAM/GPUs/FFmpeg/AI CLIs), `CommandStack` undo/redo | P1-01 | Logs written to `%LOCALAPPDATA%\ORStudioPro\logs`, HW info accurate | Done |
| P1-03 | D3D11 render backend | `IRenderBackend` abstraction + `D3D11Backend` (DXGI adapter enum, device/context, FL 11_0/11_1, HLSL SM 5.0 SRV→UAV compute, WARP fallback) | P1-01 | Initializes GT 730 & WARP, compute test PASS | Done |
| P1-04 | App entry & QML boot | `app/main.cpp`, QML resources, dark theme boot, high-DPI, `--smoke-test` & `--screenshot` flags | P1-02, P1-03 | `ORStudioPro.exe` builds, launches cleanly, exits 0 | Done |
| P1-05 | Foundation tests & M1 push | Focused QtTest for `RationalTime`, `CommandStack`, `Logger`, `HardwareInfo`, D3D11 HW+WARP; commit & push M1 | P1-04 | 6/6 tests pass, pushed to `origin/main` | Done |

## Phase 2 — UI Shell & Project System
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P2-01 | Project schema & persistence | `.orsp` versioned JSON, atomic writes + `.bak`, `RecentProjects`, autosave timer, crash recovery detection | P1-02 | Create/save/reopen/corrupt-guard tests pass | In Progress |
| P2-02 | SQLite storage cache | `StorageDb` (`qsqlite`) for media index, cache metadata, recovery markers | P2-01 | DB created cleanly, CRUD unit tested | Pending |
| P2-03 | Welcome screen | New Project (name/loc/res/fps/aspect/color/audio), Open, Recent, Search, Remove Recent, Recovery, Templates | P2-01 | Fully working Welcome → Editor transition | Pending |
| P2-04 | Main shell matching `upper-ui.png` | Top bar, left rail, collapsible/resizable Media panel, central Program Monitor, right Inspector (`Basics`/`Video`/`Color`/`Audio`/`Keys`/`FX`), workspaces | P1-04, P2-03 | Layout/density/original OR Studio Pro branding match ref | Pending |
| P2-05 | Timeline UI shell matching `lower-ui-timeline-design.png` | Toolbar, ruler, playhead, track headers (text/video/audio + Cover slot), clip styling, transition blocks, waveform rendering, zoom/scroll | P2-04 | Visual structure closely matches lower ref, English labels only | Pending |
| P2-06 | Screenshot visual QA & M2 push | Capture running UI screenshots, compare against both refs, fix layout/spacing/contrast issues; commit & push | P2-05 | Screenshots verified against both refs, pushed to `origin/main` | Pending |

## Phase 3 — Media System
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P3-01 | FFprobe metadata & import | Single/multi file + folder import, duplicate detection (hash/size/path), bins/favorites/search/filters, relink missing | P2-02 | Imports all `sample-media/` files accurately (H.264, AV1 10-bit, MP3, JPG, AVIF, SRT/VTT) | Pending |
| P3-02 | Async thumbnail & filmstrip generator | Background FFmpeg thumbnail + tiled filmstrip cache keyed by media hash | P3-01 | Video/image thumbnails & clip filmstrips display without UI stall | Pending |
| P3-03 | Async waveform peak generator | Background FFmpeg PCM decode → min/max peak arrays cached for timeline clips | P3-01 | Real waveforms render on MP3 & video audio tracks | Pending |
| P3-04 | Proxy media generator | Optional lower-res H.264 proxy for AV1 10-bit/heavy footage + toggle | P3-01 | Proxy created & switchable without mutating originals | Pending |
| P3-05 | Media browser UX & M3 push | Drag-and-drop import, grid/list toggle, drag from browser to timeline, tests, commit & push | P3-02, P3-03 | All real sample-media imports tested, pushed | Pending |

## Phase 4 — Timeline & Editing Engine
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P4-01 | Core timeline model & timebase | Rational ticks (`1/60000`s), tracks (Video/Audio/Text/Image/Adjustment/Effects/Subtitle), clips, transitions, markers | P2-01 | Unit tests cover overlap, gap, split, ripple, move, trim | Pending |
| P4-02 | Interactive timeline tools | Selection, Track Select, Razor split, Trim/Ripple/Roll, Slip/Slide/Rate Stretch, Delete/Ripple Delete, Hand, Zoom, Snapping, Sync Lock | P2-05, P4-01 | Tools work live with undo/redo | Pending |
| P4-03 | Multi-select, group, link/unlink & A/V detach | Group/ungroup, link/unlink, Extract/Detach audio into timeline audio track, Cover selection, markers/range I/O | P4-02 | Detach audio from `video-1.mp4` syncs cleanly | Pending |
| P4-04 | Clip properties & keyframe engine | Inspector two-way binding, Linear/EaseIn/EaseOut/EaseInOut/Hold/Bezier keyframes, copy/paste, curve UI | P4-02 | Properties persist across save/close/reopen | Pending |
| P4-05 | Timeline integration tests & M4 push | Test real sample-media editing, save/reopen, nested/compound basics; commit & push | P4-03, P4-04 | Save/reopen round-trip exact, pushed | Pending |

## Phase 5 — Playback & Rendering Pipeline
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P5-01 | Preview playback engine | `PlaybackController`, QtMultimedia/FFmpeg decode, play/pause/step/shuttle/loop/speed, Full/1/2/1/4 preview res | P3-01, P4-01 | Real playback of `video-1.mp4`, `video-2.mp4`, `video-3.mp4` | Pending |
| P5-02 | Frame cache & timeline compositor | Multi-track frame scheduler, image/video/text/caption overlay compositing on Program monitor + transform handles | P5-01 | Accurate scrubbing & layered compositing | Pending |
| P5-03 | D3D11 GPU shader pass integration | HLSL SM 5.0 pass execution (scale/transform/blend/opacity/crop) with CPU fallback | P1-03, P5-02 | GPU pass verified on hardware + fallback works | Pending |
| P5-04 | A/V sync & M5 push | Sync video/audio tracks, mute/solo/volume during playback, tests, commit & push | P5-02 | Smooth playback on Ryzen 5600G/16GB, pushed | Pending |

## Phase 6 — Effects, Transitions, Motion Graphics & Color
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P6-01 | Effects system | Registry, stack reorder/enable/reset/presets/keyframes; blur, sharpen, glow, vignette, film grain, distortion, chroma/luma key, denoise, transform | P5-03 | Effects preview & apply to export pipeline | Pending |
| P6-02 | Transitions | Dissolve, dip black/white, zoom, slide, push, wipe, blur, glitch, film burn, light leak; duration/direction/easing | P5-03 | Transition block spans cut, previews & exports | Pending |
| P6-03 | Text, subtitles & motion graphics | Rich/vertical text, SRT/VTT import/export, typography/fill/stroke/shadow/glow, templates, shapes, stickers/SVG/WebP/GIF assets | P5-02 | `sample-captions.srt`/`.vtt` render properly with Unicode | Pending |
| P6-04 | Color grading & scopes | Exposure/contrast/highlights/shadows/whites/blacks/temp/tint/sat/vib, lift-gamma-gain wheels, RGB curves, `.cube` 3D LUT import/export, Histogram/Waveform/RGB Parade/Vectorscope, before/after split | P5-03 | Real-time grading & scopes respond to frame | Pending |
| P6-05 | Speed controls & compositing | Speed/reverse/freeze frame/ramp, blend modes, masks, adjustment layers, nested sequences; commit & push M6 | P6-01, P6-04 | Freeze/speed/reverse/LUT verified, pushed | Pending |

## Phase 7 — Audio Studio
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P7-01 | Audio engine & WASAPI probe | Device enumeration, real-time level metering, bus routing model, master channel | P1-02, P5-04 | Audio devices detected, live meters move during playback | Pending |
| P7-02 | Mixer & track FX | Per-track volume/pan/mute/solo, fade in/out, gain, normalize, EQ, compressor, limiter, gate, reverb/delay, denoise filter mappings | P7-01 | Audio FX preview & apply on export | Pending |
| P7-03 | Voiceover & audio workflows | Mic recording (QtMultimedia/WASAPI), extract/detach/replace/relink audio, waveform sync; commit & push M7 | P4-03, P7-02 | Extracted audio placed & synced on timeline, pushed | Pending |

## Phase 8 — AI Editing & Agent Terminal Workspace
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P8-01 | AI analysis tools | Real FFmpeg-based scene detection, silence detection, audio cleanup presets; honest capability detection for Whisper/auto-captions & unavailable models | P3-01, P4-01 | Scene/silence cuts populate markers/clips from real sample video | Pending |
| P8-02 | Application Control API | Structured JSON command dispatcher covering project/media/timeline/tracks/clips/effects/text/audio/color/preview/export, validation, undo/redo, safety confirmation | P4-02, P6-01 | API commands execute safely & sync UI live | Pending |
| P8-03 | Floating/dockable AI CLI Terminal | Runtime detection (OpenCode, Claude, Gemini, Codex, AGY), multi-tab sessions, history, resize/dock/undock, cancel/status, live API bridge | P8-02 | Launches detected local CLIs using user's own auth | Pending |
| P8-04 | AI & Agent verification & M8 push | Safety tests, command validation, destructive-op confirmation, commit & push | P8-03 | Verified safely, pushed | Pending |

## Phase 9 — Export & Rendering Studio
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P9-01 | Encoder capability probe | Detect H.264/HEVC/AV1/ProRes/DNxHR, AMF/NVENC/MF/SW encoders, pixel formats, audio codecs | P1-02 | Probe reports actual supported encoders on host | Pending |
| P9-02 | Render graph → FFmpeg export pipeline | Full timeline compilation (video, overlays, transitions, effects, LUT/color, text/subtitles, speed/reverse, audio mix/FX/fades) → encode/mux | P6-05, P7-02 | Exported MP4 matches edited timeline | Pending |
| P9-03 | Export Studio UI, queue & presets | Format/res/FPS/codec/bitrate/profile/color/audio controls, presets, selected range, batch render queue, cancel/retry/resume, CPU/RAM/FPS/ETA monitor | P9-02 | Multi-job queue runs off UI thread with live stats | Pending |
| P9-04 | Real export verification & M9 push | Export real edited project from `sample-media/`, reopen in app & verify via `ffprobe`; commit & push | P9-03 | Export verified playable & spec-accurate, pushed | Pending |

## Phase 10 — Optimization, Packaging & Production Release
| ID | Task | Scope | Deps | Acceptance Criteria | Status |
|---|---|---|---|---|---|
| P10-01 | End-to-end QA & bug fixing | Full real-media workflow tests (import, filmstrip, waveforms, multitrack edit, detach audio, FX, transitions, save/reopen, export) | P9-04 | Zero critical bugs, clean logs | Pending |
| P10-02 | Performance & memory tuning | Profile on Ryzen 5 5600G / 16 GB / Vega 7 + GT 730; tune caches, threading, startup time | P10-01 | Responsive UI & bounded RAM | Pending |
| P10-03 | Licensing audit & notices | `THIRD_PARTY_NOTICES.md`, Qt LGPL compliance, FFmpeg GPL/LGPL packaging note | P10-01 | Clear licensing documentation | Pending |
| P10-04 | Portable bundle & installer | `windeployqt` staging in `dist/ORStudioPro-portable/`, app `.ico`, metadata, Start-menu/file-assoc WiX script (installer build if WiX available) | P10-03 | Standalone `ORStudioPro.exe` runs outside dev env | Pending |
| P10-05 | Final release verification & push | Test packaged exe on sample media + export, update docs, final commit & verified push | P10-04 | Production build verified, pushed to `origin/main` | Pending |
