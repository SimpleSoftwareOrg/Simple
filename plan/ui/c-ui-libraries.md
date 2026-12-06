# C/C++ UI libraries for a high-reliability, replayable Simple

*2026-12-06 · web research plus source reading. It extends
`~/sw_projects/lang-bench/docs/c-ui-frameworks.md` and `agent-ui-loop.md`, which looked at
HTML/CSS-like renderers. This survey covers safety-grade and static-memory libraries.*

**Ranking criteria, in order:**

1. Reliability and predictability: static memory, bounded execution, MISRA, and certification.
2. Performance.
3. Can the library be driven entirely from outside, so that a session replays bit-exactly?

**How claims are marked:**

- **[V]**: verified, with a source number from the list at the end.
- **[V-code]**: verified by reading a shallow clone in `/data/simple-ui/cache/src/`, taken
  2026-12-05.
- **[U]**: unverified, from vendor marketing or memory only.

## Short answer

1. **Clay (zlib), forked into Simple's C subset, as a pure module.**
   - It already has the shape Simple needs:
     - all memory sits in one arena that the caller supplies [V-code];
     - input comes in through `Clay_SetPointerState` and `Clay_UpdateScrollContainers`;
     - time is a `deltaTime` argument to `Clay_EndLayout`, since Clay now has transitions
       [V-code];
     - the output is a flat render-command array, which is a display list.
   - No threads and no clock. `uiloop/` already runs on it.
   - **What it needs:**
     - a MISRA-subset audit or rewrite of about 5k lines;
     - floats replaced by fixed-point, or pinned compiler flags;
     - Simple's own rasterizer as an I/O driver.
   - microui (about 1.5k lines, no clock at all, only a frame counter) and Nuklear (`nk_init_fixed`)
     are fallbacks for widget logic.
   - None of the three has any MISRA claim or certification. The evidence for them would be
     Simple's own (CBMC, gate).
2. **Eclipse ThreadX GUIX (MIT), wrapped as a driver.** It is the only open-source GUI with real
   safety-certification history:
   - SGS-TÜV Saar certified GUIX 6.1.7 to IEC 61508 SIL 4, ISO 26262 ASIL D, IEC 62304 Class C and
     EN 50128 [V2].
   - Its generic RTOS binding lets the host supply the event queue, the clock and the timer
     [V-code], and core widgets use caller-owned control blocks.
   - **Caveats:**
     - The certificate covers an old version (6.1.7) and is being moved from Microsoft to Eclipse.
       ThreadX 6.4.1 certification is "on track" for 2026, and nothing is said about GUIX [V3].
     - The code base is about 231k lines and retained-mode.
     - Its MISRA stance is "followed as closely as practical", not a compliance claim [V-code].
3. **If certification evidence is ever a deliverable: ANSYS SCADE Display (KCG)** or **Qt Safe
   Renderer**, as a separate safety channel.
   - SCADE Display's KCG code generator is qualified to DO-178C/DO-330 TQL-1, IEC 61508 SIL 3,
     EN 50128 SIL 3/4 and ISO 26262 ASIL D, and generates C for OpenGL SC [V26].
   - Qt Safe Renderer 2.1 is TÜV NORD-certified to ASIL D, SIL 3 and EN 50128 SIL 4, with no
     dynamic allocation [V20, V21].
   - Both are expensive, closed and tool-locked. Use them only for a few critical indicators on a
     top display layer, never as Simple's main UI.

**Not recommended:** LVGL is capable, has a static pool and an injectable tick, but makes no MISRA
or safety claim and has about 438k lines. Everything that owns threads, a GC or a heap is out:
uGFX, Embedded Wizard, Crank Storyboard, Qt for MCUs, Kanzi, RmlUi and mainstream Slint.

## Comparison table

How to read it:

- **Mem:** how memory is provided. "Pool" means a heap allocator running inside a fixed buffer, so
  it is static in size but can fragment.
- **Drive:** can the host inject every input and the clock?
- **Fit:** fit for Simple, from 1 to 5.

| Library | Lang / licence / price | Mem | MISRA | Certification | Render | Drive (input + clock) | Mode | Size | Latest | Fit |
|---|---|---|---|---|---|---|---|---|---|---|
| **Clay** | C99 single header, zlib, free [V-code] | Caller-supplied arena; `Clay_MinMemorySize`; no malloc in the library [V-code] | None [V-code] | None | Emits a render-command array; you rasterize | Yes: pointer, scroll and `deltaTime` are arguments; no clock and no threads [V-code] | Immediate API, persistent arena state | ~5.1k lines [V-code] | v0.14, 2025-06-06; main 2026-05-20 [V-code] | **5**: already a pure display-list function. Must be brought to Simple's subset |
| **microui** | ANSI C, MIT, free | Compile-time fixed arrays (`MU_COMMANDLIST_SIZE` etc.), no malloc; uses `sprintf`, `strtod`, `qsort` [V-code] | None | None | Command list (rect, text, icon, clip) | Yes: `mu_input_*`; no time at all, only `ctx->frame` [V-code] | Immediate | ~1.5k lines | No releases; last commit 2024-08-13 [V-code] | **4**: smallest and fully driven; unmaintained, so fork it |
| **Nuklear** | C89 single header, MIT / public domain | `nk_init_fixed(ctx, mem, size)`; allocator only with `NK_INCLUDE_DEFAULT_ALLOCATOR` [V-code] | None | None | Command queue, or optional vertex buffers | Yes: `nk_input_begin`…`end`; no time field [V-code] | Immediate | ~31.8k lines | v4.13.4, 2026-10-31 [V-code] | **4**: fixed memory and a rich widget set; big header to audit |
| **raygui** | C single header, zlib | Static globals; `RAYGUI_MALLOC` only when loading styles and icons [V-code] | None | None | raylib draw calls (replaceable) | Pulls input through `IsMouseButtonDown` etc.; with `RAYGUI_STANDALONE` the host supplies them [V-code] | Immediate | ~6.5k lines | 5.0, 2026-07-20 [V-code] | 3: drivable, but global state and raylib-shaped |
| **Dear ImGui** (contrast) | C++11, MIT | Heap through `SetAllocatorFunctions`; growing vectors [V-code] | None | None | Vertex and index lists | Yes: `io.DeltaTime`, `io.Add*Event` queue [V-code] | Immediate | ~55k lines | v1.93.1, 2026-11-26 [V-code] | 2: deterministic and testable (test engine), but heap-based C++ |
| **LVGL** | C99, MIT | `LV_STDLIB_BUILTIN`: TLSF heap in a static `LV_MEM_SIZE` array, or a custom allocator [V-code] | No claim found in the repo [V-code]; ASIL question unanswered on the forum [U] | None | SW renderer plus many GPU and 2D-accelerator units (VG-Lite, NemaGFX, DMA2D, OpenGL ES, NanoVG) [V-code] | Yes: `lv_tick_set_cb`, `LV_INDEV_MODE_EVENT` with `lv_indev_read`, `LV_OS_NONE` default (no threads) [V-code] | Retained | ~438k lines of `.c` [V-code] | v9.6.0, 2026-09-16 [V-code] | 3: drivable, but large, pool heap, no assurance |
| **GUIX** (Eclipse ThreadX) | C, MIT, free; ThreadX Alliance membership for certification artifacts [V2, V4] | Caller-owned widget control blocks; optional `gx_system_memory_allocator_set` used by about 40 feature files (image decode, rotate/resize, bidi, clipboard, binres); `malloc` only on the Win32 target [V-code] | "Followed as closely as practical", MISRA C 2004/2012/2023, deviations named in comments (CONTRIBUTING); not a compliance claim [V-code] | 6.1.7: IEC 61508 SIL 4, ISO 26262 ASIL D, IEC 62304 C, EN 50128 SIL 4 by SGS-TÜV Saar [V2, V5]; 6.4+/6.5: none yet [V3] | 225 software display drivers (canvas per colour format) [V-code] | Yes, through `GX_DISABLE_THREADX_BINDING`: host implements `event_pop`, `event_post`, `time_get`, `timer_start` [V-code] | Retained | ~231k lines [V-code] | v6.5.2.202603, 2026-10-02 [V-code] | **4**: best open evidence; drive it as a driver |
| **uGFX** | C, GFX License 1.3 (commercial use needs a paid licence) [V-code] | `gfxAlloc` from an OS or own heap (`GFX_OS_HEAP_SIZE`) [V-code] | None | None | SW plus board drivers | GTIMER **creates its own thread**; mouse input polled by a timer [V-code] | Retained | ~34k lines | Tag 2.9 (date [U]); last commit 2026-06-13 [V-code] | 1: owns threads and timers |
| **Pico Graphics** | C++, MIT | Caller-supplied framebuffer [V-code] | None | None | CPU drawing primitives only | n/a (no input or widgets) | n/a | ~1.7k lines | v1.29.0-2, 2026-08-31 [V-code] | 2: a raster backend at most |
| **GuiLite** | C++ header-only, Apache-2.0 [V37] | [U] | None | None | CPU | [U] | Retained | "4 KLOC" [V37] | Last push 2025-10-22 [V37] | 2: small, but not checked |
| **RmlUi** | C++17, MIT | Heap everywhere (STL) [V-code] | None | None | GL3/Vulkan backends | Time through `SystemInterface::GetElapsedTime` (host); input injected [V-code] | Retained (HTML/CSS) | ~54k lines | 6.3, 2026-08-22 [V-code] | 1 |
| **Slint / Slint SC** | Rust core with a C++ API; GPL/royalty-free/commercial [U] | Mainstream: heap [U]. Slint SC: `no_std`, no `alloc`, no dependencies [V13] | n/a (Rust) | Slint SC targets ISO 26262 ASIL B as a SEooC; TÜV Nord named as assessor; IEC 61508 dropped [V13]. Not certified yet | SC: software renderer for rects and images only [V13] | Mainstream owns its event loop [U]. SC: no C API found [V13] | Declarative/retained | — | v1.19.1, 2026-11-24; SC phase 1 closed 2026-09-15 [V13] | 2: watch Slint SC; it is Rust |
| **TouchGFX** (ST) | C++, free on STM32 [U] | "Only uses static memory allocation"; screens placement-constructed in a fixed FrontendHeap [V16] | None found; ST forum MISRA question unanswered [V40] | None | CPU plus Chrom-ART on STM32 | Ticks from VSYNC through the HAL [U] | Retained | — | 4.26, 2025-09 [U] | 2: static, but STM32-locked |
| **SEGGER emWin** (and the free STemWin, NXP and other vendor builds) | C, commercial; vendor builds free as object code [U] | Own allocator in one block given by `GUI_ALLOC_AssignMemory`, usually a static array [V17] | None found (only embOS is stated MISRA-compliant) [V39] | None found (only embOS-Safe is certified) [V39] | CPU plus drivers | `GUI_X_GetTime` and `GUI_PID_StoreState` are host hooks [U] | Retained | — | [U] | 2: pool heap, closed source in the free variants |
| **Embedded Wizard** | Chora → ANSI C codegen, per-developer licence [V19] | Own heap in fixed pools (`EwInitHeap`, `EW_MEMORY_POOL_SIZE`) **plus a garbage collector** (`EwReclaimMemory`) [V18] | None found | None found | CPU plus 90+ platform packages | `EwProcess` loop owns timers; input through `DriveCursorHitting` and `DriveKeyboardHitting` [V18] | Retained | — | v16 docs [V18] | 1: GC and internal timers |
| **Crank Storyboard** | C engine plus Lua, commercial | Lua heap with GC (a `gc=1` option exists) [V28] | None found | None found (runs on certified RTOSes only) [V28] | CPU/GPU | Engine-owned [U] | Retained | — | [U] | 1 |
| **Qt for MCUs** (Quick Ultralite) | C++, commercial | Heap (~20 KB) through a platform allocator interface; 2.12 added allocation choices for "safety-critical" resources [V25] | None found | None (paired with Qt Safe Renderer) | CPU plus 2D accelerators | Platform port supplies time and input [U] | Retained (QML) | — | 2.12 [V25] | 2 |
| **Qt Safe Renderer** | C++, commercial (Device Creation Enterprise) [V23] | "Does not use dynamic memory allocation"; memory allocated at startup [V21] | "Follows MISRA C++ and MISRA C" (version not stated) [V21] | 2.1: TÜV NORD, ISO 26262:2018 ASIL D, IEC 61508 SIL 3, EN 50128 SIL 4, IEC 62304 C [V20]; certificate SEBS-A.113256/17 V3.0 valid to 2028-02-01 [V24] | Raw bitmaps on a separate top HW plane, plus CRC output verification [V22] | Separate process; state through messages [U] | Retained, fixed screens | — | 2.2.0 docs [V23] | 3: safety-overlay channel only |
| **ANSYS SCADE Display / UA** (Synopsys) | Model → C (KCG), commercial | [U] (SCADE's synchronous code generally needs no dynamic memory) | Not stated [V26] | KCG: DO-178B Level A, DO-178C/DO-330 **TQL-1**, IEC 61508 **SIL 3**, EN 50128 SIL 3/4, ISO 26262 **ASIL D** [V26] | OpenGL SC 1/2 and ES 1/2 [V26]; ARINC 661 (UA) [V26] | Cyclic: inputs passed into the generated step function [U] | Retained model, cyclic execution | — | [U] | 3: best certified evidence, but heavy tool lock-in |
| **Altia DeepScreen** | Model → C, commercial | Footprint claims only; static-memory settings mentioned [U] | Altia "develops to MISRA" (its process, not a claim about generated code) [V27] | Altia Safety Monitor: ISO 26262 **ASIL B** SEooC, no assessor named [V27] | CPU/GPU, no-OS capable [U] | [U] | Retained | — | [U] | 2 |
| **Rightware Kanzi** | C++, commercial | [U] | None found | None found on the product page [V38] | OpenGL ES/Vulkan [U] | [U] | Retained 3D | — | [U] | 1 |
| **CGI Studio** (Candera) | C++, commercial | [U] | [U] | Optional "Safe Rendering" up to ASIL A/B, a capability claim, not a certificate [V29] | 2D/3D GPU | [U] | Retained | — | [U] | 1–2 |
| **PEG Pro** (Swell) | C++, commercial | [U] | [U] | No evidence found (only a 2007 static-analysis press item) [V41] | CPU | [U] | Retained | — | [U] | 1: likely dormant |
| **CoreAVI VkCore SC / VkCoreGL SC** | Driver, commercial | Vulkan SC model | — | Offered with DO-178C DAL A, ISO 26262 ASIL D and IEC 61508 SIL 3 certification evidence [V36] | Vulkan SC; GL SC 1/2 layered on Vulkan | n/a | n/a | — | CoreSuite 2.0, ~2025-02 [V36] | n/a (rendering path, see below) |

**"egui-like C ports":** none found. A GitHub search returned nothing. Clay, microui and Nuklear
fill that role in C.

## Event-driven fit

Simple wants `ui_step(state, input_events, dt) → (state', display_list)`, with every input logged
and the output a deterministic function of the log. The libraries fall into four groups.

**A. Pure-function shape. The state lives in caller memory, and time and input are arguments.**

- **microui** is the purest: there is no notion of time at all, only an integer frame counter.
  - Its state is a single `mu_Context` struct, compile-time sized, with no pointers into a heap.
  - Hover, focus and scroll are derived from the inputs and the frame count.
  - The output is a command list. Bit-exact replay needs only the same binary [V-code].
- **Clay:**
  - Persistent state (element hash map, scroll and transition data) lives in the caller's arena.
  - Time is the `deltaTime` argument, and input is `Clay_SetPointerState` plus the scroll deltas.
  - The output is `Clay_RenderCommandArray` [V-code].
  - **Snapshot caveat:** Clay's internal arrays hold raw `internalArray` pointers into the arena
    [V-code], so a byte snapshot restores only at the same base address. Replaying the log from the
    start, or from a snapshot reloaded at a fixed static address, is fine.
  - It needs a text-measurement callback, which must itself be pure (fixed fonts and metrics).
- **Nuklear:** `nk_init_fixed` memory, input between `nk_input_begin` and `nk_input_end`, no clock,
  and a command queue as output [V-code].
- **raygui:** immediate mode, but its state lives in file-scope statics such as `guiState` and
  `textBoxCursorIndex`, and it pulls input through functions [V-code]. In `RAYGUI_STANDALONE`
  mode those functions are the host's, so they can read from the logged event. It works, but it
  isn't re-entrant.
- **Dear ImGui:** `io.DeltaTime` plus queued `io.Add*Event` calls make it fully drivable, and
  imgui_test_engine proves it. Its heap growth rules it out for priority (1).

**Floats.** Clay, microui (`mu_Real`), Nuklear and ImGui all use `float`. Same binary, same flags
(no `-ffast-math`, FMA contraction fixed) gives identical results on one ISA. Across ISAs and
compilers it does not. Simple's "replay exactly" rule therefore needs one of:

- a pinned toolchain and flags, recorded in the log header; or
- a fork that uses fixed-point (Q16.16) layout. This is easy in Clay's and microui's arithmetic,
  and it also helps MISRA Directive 1.1 / Rule 10.x analysis.

**B. Retained toolkits whose clock and input the host can still drive.** These keep a widget tree,
timers and animations inside. Everything runs off a host-supplied tick, so they are deterministic
if the host logs the tick and calls the handler at logged points.

- **LVGL:**
  - the clock comes from `lv_tick_set_cb(host_now)`;
  - the host calls `lv_timer_handler()` explicitly;
  - input in `LV_INDEV_MODE_EVENT` is pushed with `lv_indev_read()`;
  - `LV_OS_NONE` (the default) means no threads [V-code].
- **GUIX with the generic binding.** The host implements:
  - `gx_generic_event_pop` (from Simple's log);
  - `gx_generic_system_time_get`;
  - `gx_generic_timer_start/stop`, called when the logged tick advances [V-code].

  Events can also be pushed with `gx_system_event_send`. GUIX's own tests compare golden images
  [V-code], so its output is already treated as deterministic.
- **emWin:** `GUI_X_GetTime`, `GUI_Exec` and `GUI_PID_StoreState` follow the same pattern [U].
- **TouchGFX:** its tick comes from VSYNC through the HAL, which the host can fake [U].

For Simple, a library in this group is a **driver**: the widget tree is opaque state that is not
folded from events. It is correct only because the same event sequence reproduces it. Replay means
re-running the driver from the start, or snapshotting its static RAM.

**C. Libraries that own a runtime: GC, threads, an engine loop or a heap.**

- uGFX (GTIMER thread) [V-code];
- Embedded Wizard (GC in `EwProcess`) [V18];
- Crank (Lua GC) [V28];
- Qt for MCUs (heap) [V25];
- RmlUi and Dear ImGui (heap);
- mainstream Slint [U];
- Kanzi [U].

Replay would mean controlling hidden scheduling. **Reject.**

**D. Generated code from a certified model tool.**

- **SCADE Display** produces a cyclic step function: inputs in, OpenGL SC calls out. Synchronous
  SCADE semantics are deterministic by design, which suits Simple well, but the model lives in a
  proprietary tool [U for the Display-specific runtime details].
- **Qt Safe Renderer** is a separate process fed by messages. It replays only if its messages are
  logged [U].

## Certified rendering paths, and what they mean for a shader-only UI

**Vulkan SC 1.0** is Khronos's safety API, based on Vulkan 1.2 [V30]. Its rules:

- **Pipelines are compiled offline only.**
  - There is no `vkCreateShaderModule` [V31].
  - The vendor's pipeline cache compiler (PCC) takes SPIR-V plus a JSON description of each
    pipeline [V31], and is shipped with each driver [web search, NVIDIA DriveOS].
  - At runtime, pipelines are created only from that cache.
- **Static object reservation.** `VkDeviceObjectReservationCreateInfo` fixes, at device creation:
  - the maximum count of every object type;
  - pipeline pool sizes;
  - pipeline caches [V32].
- **No freeing.** `vkFreeMemory` and the `vkDestroy*Pool` calls are removed. Command-pool memory is
  reserved up front, and command-buffer memory use is "a deterministic function" of the commands
  [V31].
- **Faults** are reported through `vkGetFaultData` and a callback [V31].
- **Certification targets:** DO-178C Level A, ISO 26262 ASIL D, IEC 61508 and IEC 62304 [V30].

**Conformant implementations:**

- CoreAVI VkCore SC and NVIDIA DRIVE/Jetson are conformant [V30]. CoreAVI sells DAL A, ASIL D and
  SIL 3 evidence packages [V36].
- The Khronos Vulkan SC Emulation layer is **non-conformant**, for development only [V30].
- There is no open-source conformant driver.

**OpenGL SC 2.0.1** is a subset of OpenGL ES 2.0 (spec dated 2019-07-24) [V35].

- `glsc2.h` has `glProgramBinary` and **no** `glShaderSource`, `glCompileShader` or `glDelete*`
  [V34, checked in the header]. Programs are therefore loaded only as vendor binaries, and objects
  are never freed.
- Khronos itself notes the API "is not MISRA-C compliant" [V33].
- Khronos describes the API as built for determinism: "same output from a given initial state"
  [V33].

**What this means for a LUI-style shader UI (one uber-shader: SDF boxes, MSDF text, analytic
shadows):**

1. **The architecture fits.**
   - A single fixed pipeline, or a handful, is exactly what Vulkan SC's offline pipeline cache
     wants.
   - Per-frame data is a bounded instance buffer, sized statically to Simple's limits.
   - The rest is a fixed descriptor layout, with no runtime shader generation and no
     per-widget pipelines.
2. **The build chain is per GPU.**
   - WGSL → SPIR-V (naga) at build time, then the vendor's PCC for each target GPU and driver.
   - So the "shader" artifact is a per-board binary, and it must be logged and hashed like any
     other catalog entry.
   - Whether naga's SPIR-V stays within Vulkan SC's allowed capabilities has not been checked [U].
3. **Determinism stops at the display list.**
   - GPU float results, `fwidth` and texture filtering differ between vendors.
   - Bit-exact replay must be defined on the display list. Pixels are compared with a tolerance,
     or bit-exact only against one pinned driver. This matches `agent-ui-loop.md`'s ladder (L5).
4. **The safety-renderer pattern.**
   - Qt Safe Renderer [V22], CGI Studio Safe Rendering [V29] and the Altia Safety Monitor [V27] all
     do the same thing:
     - a small certified CPU renderer draws a few critical items onto a top hardware plane;
     - CRC output verification checks them;
     - the rich UI stays uncertified.
   - For Simple, the safety path is a **small fixed-point CPU rasterizer** with bounded work per
     command and golden-exact output (provable with CBMC under static memory).
   - The GPU shader path is the "rich" channel, never the evidence.
   - If a certified GPU path is ever needed, buy it: CoreAVI or NVIDIA DriveOS plus Vulkan SC.
     Writing one is not realistic.
5. **Practical today.** Develop against the Vulkan SC emulation layer on desktop Vulkan. There is no
   WebGL or WebGPU equivalent of an SC profile, so the web target can never be on the certified
   path.

## What Simple should do next (proposal)

1. **Fork Clay** (zlib) into `ui/layout`:
   - fixed-point arithmetic;
   - offsets instead of pointers in the arena, so snapshots relocate;
   - compile-time capacities;
   - no SIMD includes;
   - run it through the C gate.

   Keep microui's widget-state model (hover/focus/active IDs from inputs plus a frame counter) as
   the reference for interaction logic.
2. **Rasterize the display list in a pure CPU module** (as `uiloop` does). The window/GPU
   presentation is an I/O driver.
3. **Read GUIX's widget and event code** (MIT) for patterns that already passed SIL 4 assessment,
   such as event folding, dirty-region lists and canvas drivers. Do this before writing Simple's own.
   Take ideas, not the code base.
4. **Revisit SCADE Display or Qt Safe Renderer** only if a customer contract requires certified
   display evidence.

## Sources

Code clones are in `/data/simple-ui/cache/src/`, taken 2026-12-05. Release data comes from
`gh api repos/<r>/releases/latest`.

**Open source:**

- V1 GUIX: https://github.com/eclipse-threadx/guix (commit ba57191, 2026-10-15)
- V2 Eclipse ThreadX certification status, 2024-03/04 (GUIX 6.1.7, SGS-TÜV Saar, standard list):
  https://www.eclipse.org/lists/threadx-dev/msg00019.html
- V3 F. Desbiens, 2026-04-15, "on track to certify v6.4.1 this year":
  https://www.eclipse.org/lists/threadx/msg00150.html
- V4 Eclipse ThreadX 2025 plans (Alliance, 6.4.1 certification intent):
  https://blogs.eclipse.org/post/fr%C3%A9d%C3%A9ric-desbiens/eclipse-threadx-charting-our-course-2025
- V5 GUIX SIL 4 / ASIL D / Class C press release (Express Logic era):
  https://sdtimes.com/express-logics-guix-graphical-user-interface-run-time-solutions-achieves-sil-4-asil-d-and-medical-class-c-safety-certifications/
- V-code repositories:
  - LVGL: https://github.com/lvgl/lvgl
  - Clay: https://github.com/nicbarker/clay
  - microui: https://github.com/rxi/microui
  - Nuklear: https://github.com/Immediate-Mode-UI/Nuklear
  - raygui: https://github.com/raysan5/raygui
  - Dear ImGui: https://github.com/ocornut/imgui
  - RmlUi: https://github.com/mikke89/RmlUi
  - uGFX: https://git.ugfx.io/uGFX/uGFX
  - Pico Graphics: https://github.com/pimoroni/pimoroni-pico
- V13 Slint SC:
  - https://github.com/slint-ui/slint/issues/13338
  - https://github.com/slint-ui/slint/pull/13608
  - https://github.com/slint-ui/slint/issues/7045
- V37 GuiLite: https://github.com/idea4good/GuiLite

**Commercial:**

- V16 TouchGFX memory usage: https://support.touchgfx.com/docs/basic-concepts/memory-usage
- V17 emWin getting started: https://kb.segger.com/Getting_started_with_emWin
- V18 Embedded Wizard main loop: https://doc.embedded-wizard.de/main-loop
- V19 Embedded Wizard: https://en.wikipedia.org/wiki/Embedded_Wizard
- V20 Qt Safe Renderer 2.1 certification: https://qt.io/blog/qsr-2.1-certified
- V21 Qt Safe Renderer functional safety page: https://doc.qt.io/QtSafeRenderer/qtsr-fsafety-qsr.html
- V22 Qt Safe Renderer components: https://doc.qt.io/QtSafeRenderer/qtsr-components.html
- V23 Qt Safe Renderer documentation index: https://doc.qt.io/QtSafeRenderer/index.html
- V24 Qt Safe Renderer certificate: https://doc.qt.io/QtSafeRenderer/Qt_SafeRenderer_certificate.pdf
  (PDF text not extracted; the number and dates come from the search-engine extract)
- V25 Qt for MCUs:
  - https://doc.qt.io/QtForMCU/qtul-overview.html
  - https://doc.qt.io/QtForMCUs/platforminterface-memoryallocator-h.html
  - https://doc.qt.io/QtForMCUs/qtul-changes.html
- V26 SCADE Display: https://ansys.synopsys.com/products/embedded-software/ansys-scade-display
- V27 Altia functional safety: https://altia.com/functional-safety
- V28 Crank memory considerations:
  https://support.cranksoftware.com/hc/en-us/articles/4409505733012-Memory-Considerations-for-Resource-Constrained-Hardware
- V29 Candera CGI Studio:
  https://renesas.com/en/products/microcontrollers-microprocessors/rz-mpus/rz-partner-solutions/candera-cgistudio
- V36 CoreAVI:
  - https://www.directindustry.com/prod/core-avionics-industrial-inc/product-245417-2503195.html
  - https://lynx.com/hubfs/CoreSuite2-0_20250221.pdf
- V38 Kanzi: https://www.rightware.com/kanzi
- V39 SEGGER:
  - https://www.segger.com/embos-safe
  - https://kb.segger.com/MISRA-C:2012_compliance
- V40 ST community MISRA question:
  https://community.st.com/t5/stm32-mcus-touchgfx-and-gui/graphics-library-misra-compliance/m-p/771459
- V41 Swell Software: https://www.automation.com/article/swell-software-uses-green-hills-doublecheck

**Rendering APIs:**

- V30 Vulkan SC: https://www.khronos.org/vulkansc/
- V31 Vulkan SC overview (2022-03-01): https://www.khronos.org/blog/vulkan-sc-overview
- V32 VkDeviceObjectReservationCreateInfo:
  https://registry.khronos.org/VulkanSC/specs/1.0-extensions/man/html/VkDeviceObjectReservationCreateInfo.html
- V33 OpenGL SC: https://www.khronos.org/opengles/sc/
- V34 OpenGL SC 2 header: https://registry.khronos.org/OpenGL/api/GLSC2/glsc2.h
- V35 OpenGL SC registry: https://registry.khronos.org/OpenGL/index_sc.php

## Not verified

- **Prices:** none are public. SCADE, Qt Safe Renderer, Altia, Kanzi, CGI Studio, Storyboard,
  Embedded Wizard and emWin are all quote-only.
- **Memory models:** the exact memory models of SCADE Display generated code, Altia DeepScreen,
  Kanzi, CGI Studio, Storyboard and Qt Safe Renderer's message interface.
- **Certificate extent and transfer:** whether the GUIX 6.1.7 certificate extends to any 6.5.x code,
  and the state of its transfer to Eclipse. The SGS-TÜV Saar database was not checked.
- **Qt Safe Renderer certificate PDF:** its text could not be extracted (no `pdftotext` on this
  machine). The certificate number and validity come from a search extract.
- **Version and release dates:** the TouchGFX version and date; the uGFX 2.9 release date; the
  Slint licence terms; the emWin and TouchGFX input/tick APIs; whether naga's SPIR-V output meets
  Vulkan SC's capability limits.
- **MISRA:** no candidate publishes a full MISRA compliance report with a deviation list that I
  could read. Qt Safe Renderer's claim names no MISRA edition, and GUIX's is a coding policy.
