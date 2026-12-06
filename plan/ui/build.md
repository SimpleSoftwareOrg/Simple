# Simple UI: the build-system plan (revision 3)

*2026-12-06. Revision 3 answers review-2 where it touches the build: N-M10 (phase A, the branch, `pipetab`), minors 3
(the kfs and lock imports), 4 (Chrome replay determinism), 5 (only the web root imports), 6 (`lib/io` limits), 13
(task numbers follow `ui.md`), the BI2 clock readers (N-M7) and D9 for the browser (N-M6). It adds the Latin + Cyrillic
font atlas. Final edits after review-3: the 295-glyph atlas (re-probed), task ids as in `ui.md` §5, branch names
`ui-plan` and `ui`, and the merge order. Revision 2 is superseded; revision 1 is kept as `build-rev1.md`.

**Tags.** **[F]** fact, with the command, log or file:line behind it. **[P]** proposal. **[U]** not verified.
Every probe is under `/data/simple-ui/plan/probes/` and can be re-run. Nothing was written in `/data/simple-wt/W5`
(read at the `wave5` tip `adfba535`). No Buck2 command was run.*

## 1. Short answer

1. **Phase A is Vulkan-free pure C and needs no gate change.** U1 and U2 of `ui.md` (`lib/ui`: node, build, layout,
   hit, check, text, emit, the display-list fold, the CPU bin twin, raster, font) use only `c_library`, `c_test`,
   `c_fuzz`, `c_perf` and `c_embed`, which all exist at the Simple gate pin `225280d` (`gate/rules/c.bzl:154-444`). [F]
2. **`pipetab` moves to `lib/io/vkdev/pipetab`, phase B** (N-M10). It exposes Vulkan types, so it lives where only
   drivers can see it: `lib/io` is in `driver_may_use`, not in `module_may_use` or `view_may_use`. It waits for the
   pin that carries Vulkan-Headers. [P]
3. **Phase A merges into the integration branch `ui` off `wave5`** (§10.1; the plan branch is `ui-plan`). The UI lead merges lanes into it and merges
   `wave5` into it; the scope lines for `lib/ui` are written there and accepted by the wave-5 lead at merge-back. [P]
4. **Each later phase names its gate items** (§10.2). Every item lands on gate main first. Today gate main
   (`eb59ec7a`) is 294 commits ahead of the pin and has **none** of them. Only the wave-5 lead moves the pin (BR1). [F/P]
5. **Toolchains follow the gate's model.** Fetched by sha256 or built from pinned sources by a Buck2 action. New steps
   are gate macros (`c_shader`, `c_font`, `c_pipelines`, `web_bundle`). Every Vulkan tool is built from Khronos sources
   (UR3), naga by an offline cargo from a pinned Rust and 67 locked crates. [P]
6. **Native Vulkan is linked** (`-lvulkan`), so N2 is the existing `symbols` mechanism (M5, probe §7.1). [F]
7. **One bounds policy, `ReadZeroSkipWrite`**, for every SPIR-V entry point; the web clamps in source. [F/P]
8. **Shipped WGSL is bin + raster only**; layout, emit, hit and check WGSL are test-only. [P, lead design]
9. **Wasm: one `c_wasm` module; only the web root declares imports**, 14 synchronous `simple_port` functions that
   mirror `ports.h` exactly (§6.0). The gate gains `--expect-import` and a source rule (phase D). [P]
10. **The browser is a test and demo target (D9)**: no routed `till.sale_closed`, refused as a till until links and
    server acks exist. [P, owner decision pending]
11. **Font:** DejaVu Sans Mono, 9 × 18 cells, 4-bit coverage. U+0020–007E, U+00A0–00FF, U+0400–045F, plus
    „ “ – — … € № and U+FFFD (`simple-fit.md` §4.3): **295 glyphs, 23,896 B**, none missing (§4.1). [F]

## 2. Facts that constrain the plan

| Fact | Source |
|---|---|
| Simple's gate pin: `225280d0e661`; gate `origin/main`: `eb59ec7a`, **294 commits ahead** | `git submodule status`, `git rev-list --count` |
| At the pin: `c_library`, `c_catalog`, `c_embed` (max 1 MiB), `c_binary`, `c_test`, `c_perf`, `c_fuzz`, `c_mutants`, `c_wasm` | `gate/rules/c.bzl:154-444` |
| `_SYSTEM_LIBS` at the pin: `pthread`, `X11`; on gate main: `pthread`, `X11`, `android`, `log` | `c.bzl:126` (pin), `rules/c.bzl:251` (main) |
| Not on gate main: `vulkan` in system libs, `--expect-import`, `import_module` checks, `c_shader`, naga | `git grep` on `eb59ec7a` |
| Buck2 by sha256; LLVM 19.1.7 by sha256 + manifest; sysroot Chromium bullseye (glibc 2.31) | `gate/docs/toolchain.md:11-50`, `toolchains/BUCK:66-206` |
| The sysroot archive also holds (not members yet): `vulkan/*.h` 1.3.224, `libvulkan.so.1.3.224` (58 KB), wayland-client, xcb, xkbcommon, `libdl.so` | extraction at `/data/cache/fuzz-trial/sysroot`; its `libX11` sha matches `sysroot.manifest` |
| `allow_mutable_data` is per module, used for the composition root's one static block | `product-checks.md:178-186`; `annas-c/policy.toml:414` |
| `c_wasm`: freestanding clang-19, 9 string functions, `lld -flavor wasm`, no `--allow-undefined`, fixed memory | `gate/rules/wasm.bzl`, `toolchain.md:82-161,285-303` |
| `evscopes.toml`: `lib/io` is limits-**exempt**; `lib/ui` is in no list; the longer path decides; a new C file in neither list is a finding | `tools/evscopes.toml:17-24,38-45` |
| No Rust in Simple; the gate is being ported to C (rigor-c), so each new macro needs a twin there | `find` over W5; memory |

## 3. Toolchains as Buck2 targets

| Tool | Source and version | Licence | Pin | Build | Size | Target | Phase |
|---|---|---|---|---|---|---|---|
| C native + wasm32 | LLVM 19.1.7 + bullseye sysroot (exists) | Apache-2.0 WITH LLVM-exc. | sha256 + manifest [F] | ~120 s unpack, once | 1.65 GB | `toolchains//:cxx_linux`, `c_wasm` | A |
| Vulkan link | sysroot `libvulkan.so.1.3.224` + symlinks as members; headers from Vulkan-Headers 1.4.341 (1.3.224 lacks `VK_EXT_device_fault`, `VK_KHR_pipeline_binary`) | Apache-2.0 | 3 manifest lines; `vulkan` in `_SYSTEM_LIBS` + `facts_data` + a canary like T117 | 0 | 58 KB [F] | `-lvulkan` | B |
| naga | naga-cli 31.0.1 (`17ba9a16…f508`) | MIT OR Apache-2.0 | Rust 1.99.1 (rustc `2ff05ff9…`, cargo `53f35219…`, std `109b0742…`); 67 crates by `Cargo.lock` | 22 s at -j 8 [F] | 7.0 MB | `toolchains//:naga` | B |
| Khronos bundle (UR3) | the 13 SC repos + Vulkan-Headers, Loader, ValidationLayers at `vulkan-sdk-1.4.341.0` + `json_gen` | Apache-2.0 (+MIT, BSD, BSL) | first a packed install tree by sha256 + file manifest; later a gate `cmake_tree` on RE | SC 3–4 min [F]; VVL with GPU-AV 5–10 min at -j 4 [U] | 114 MB [F] + ~150 MB [U] | `toolchains//:vk_bundle` (`:spirv-val`, `:pcconvk`, `:vvl`, `:vvl_sc`, `:loader_sc`, `:json_gen`) | B |
| lavapipe | Mesa 26.2.4, distro [F] | MIT | recorded per report; later in the worker image | – | – | ICD path in test env | B |
| Font atlas | `gen_atlas.c` + stb_truetype + DejaVu Sans Mono by sha256 | MIT/PD; Bitstream Vera licence | phase A: atlas checked in with its sha256; phase B: `c_font` regenerates and must equal | < 1 s [F] | 23,896 B [F] | `c_embed` (A), `c_font` (B) | A/B |
| node | 22.23.1 [F] | MIT | `fetched_tree` by sha256 | – | ~30 MB [U] | `toolchains//:node` | D |
| Headless Chromium | Chrome for Testing 153.0.8010.12 headless shell [F] | BSD-3 + others | `fetched_tree` by sha256; ~150-line CDP driver, no Playwright | – | ~110 MB [U] | `toolchains//:chrome_headless` in `bwrap`, no `/dev/dri` | D |

- **Memory.** Every source build is on `/data` at `-j 4`, under 8 GB per command, under the tree lock. The VVL `-j`
  is set by measurement on its first build.
- **The pinned lld** needs `libxml2.so.2`; this host has only `.so.16`. On RE the worker image supplies it; locally
  `LD_LIBRARY_PATH=/data/cache/rigor-c-generate/worker-lib` (`probes/wasm/link_pinned.sh`, `probes/m5/`). [F]

## 4. Shaders: one WGSL source, two outputs, one bounds policy (phase B)

```
common.wgsl + bin.wgsl | raster.wgsl          --assemble--> shipped WGSL
common.wgsl + layout|emit|hit|check.wgsl      --assemble--> test-only WGSL (C = GPU sweeps, never shipped)
<pass>.wgsl --naga --entry-point E --spirv-version 1.0 --index-bounds-check-policy ReadZeroSkipWrite
            --> E.spv --spirv-val vulkan1.2 --> lint: Shader capability only --> c_embed
E.spv + JSON --pcconvk--> SC cache --c_embed--> SC build
shipped WGSL --as is--> web bundle (Tint compiles at startup; checked in CI by headless Chromium)
```

- **`ReadZeroSkipWrite` passes on every shipped entry point** [F `probes/naga/rzsw_*.spv`]: `bin_tiles` 24,104 B,
  `summarise_bins` 23,012 B, `fullscreen_vertex` 50,552 B, `shade_pixel` 55,556 B; `spirv-val` clean, only
  `OpCapability Shader`, 2–3% larger than `Restrict`. `hello_sc` built this way passes the SC emulation on lavapipe
  with 0 validation errors (`probes/gpu/hello_lvp_naga_rzsw.log`).
- **The web differs only out of range.** Tint clamps; Vulkan reads zero. Every index is clamped in the WGSL source,
  so the policy is a second line no test reaches; the C twin and native runs are the reference. [P]
- naga's SPIR-V is byte-reproducible; all 6 assembled files compiled in headless Chromium WebGPU, 9 pipelines, also
  at the default 8 storage buffers (`probes/webgpu/`). [F]
- **`c_shader(name, wgsl, entries, ship = True|False)`** [P, gate]: naga, spirv-val and the lint per entry, then
  `c_embed`. A `ship = False` target is refused as a dependency of a `c_binary` or `web_bundle`.

### 4.1 The font atlas (phase A data, phase B generator) [F `probes/font/`]

- **Font:** DejaVu Sans Mono, sha256 `a54dca07c76d6289e717e75e0a58c0128f6d7269ef3faf76417c9d7d3bba37ab`.
- **Cells:** 9 × 18 px, advance of 'M' scaled to 9, baseline 14, 4-bit coverage (15 levels), 8 pixels per `u32`.
- **Ranges** (the set of `simple-fit.md` §4.3): U+0020–007E (95), U+00A0–00FF (96), U+0400–045F (96, with Ѝ/ѝ),
  then – U+2013, — U+2014, “ U+201C, „ U+201E, … U+2026 (truncation), € U+20AC, № U+2116, and U+FFFD (the
  decoder's replacement): 10 range rows, 8 single glyphs.
- **Result** [F `probes/font/report_295.txt`]: **295 glyphs, 0 missing**, every advance 9, no top or bottom
  clipping, baseline 14; **5,974 words = 23,896 B**, sha256
  `92226763a28f70cd295a404da6829e9c0e673e9aeefacf333f85fb9b28ee5e00` (`atlas_295.bin`), identical on a second run.
  - Earlier sets, for reference: 287 glyphs, 23,248 B (`atlas.bin`); 289 with € and №, 23,412 B (`atlas_euro.bin`).
    The first 287 glyphs are bit-identical in all three.
  - U+00A0–00FF costs 96 glyphs, 7,776 B. I keep it (names, °, ±, ×, «»); the owner may drop it.
- **Three glyphs overhang 1 px left** (`x0 = -1`): Ђ U+0402, Љ U+0409, Ћ U+040B. They are Serbian, not used in
  Bulgarian; the atlas clips them to the cell, and a golden records it.
- **The ASCII prefix equals the prototype.** The first 1,923 words equal the prototype `font.wgsl` atlas. So the
  phase-A exit check "C = Rust reference = GPU prototype" runs on **ASCII scenes only** (N-M10); Latin-1, Cyrillic,
  and the punctuation get **their own CPU raster goldens** (one scene per range, a truncated line with "…", an
  invalid byte drawn as U+FFFD, and a mixed till line).
- **Codepoint → glyph** is a 10-row range table in `lib/ui/font`; anything else maps to the U+FFFD glyph.
- **Phase A:** the atlas binary, its sha256 and the font's sha256 are checked in under `lib/ui/font`, embedded with
  `c_embed`, and a `c_test` checks the digest. The generator stays in `/data/simple-ui` beside the Rust reference.
- **Phase B:** gate `c_font(ttf, ranges, cell)` with stb_truetype as a gate third-party target and the TTF fetched by
  sha256; CI regenerates and requires byte equality with the checked-in atlas. The atlas is a storage buffer in WGSL,
  so no generated WGSL constant can drift from the C copy.

## 5. One table → C create-infos and pipeline JSON (phase B, `lib/io/vkdev`)

Shipped pipelines: `bin_tiles`, `summarise_bins` (compute) and `raster` (`fullscreen_vertex` + `shade_pixel`).
Test-only pipelines live in a second table that only test binaries link. [P]

```c
typedef struct {
    uint16_t id;
    uint8_t kind;
    uint8_t blend;
    uint32_t bindings;
    const char *entries[2];
    const uint32_t *spirv[2];
    uint32_t spirv_words[2];
} vkdev_pipe_row;
```

1. **`lib/io/vkdev/pipetab`**, pure over caller storage: `pipetab_expand(row, storage)` fills the create-info graph
   (set layout, pipeline layout, render pass, `Vk*PipelineCreateInfo`, and for SC `VkPipelineOfflineCreateInfo`).
   It includes `<vulkan/vulkan_core.h>` from the pinned Vulkan-Headers, so it cannot build before the phase-B pin.
2. **`pipetab_json(expanded, out, capacity)`** serialises the **same structs** to pcconvk JSON, deterministic key
   order; the UUID is the first 16 bytes of SHA-256(canonical JSON with the UUID zeroed ‖ SPIR-V).
3. **`c_pipelines(name, table, shaders)`** [gate]: builds `pipejson` for the exec platform, runs it, runs `pcconvk`,
   embeds the cache with `c_embed`.
4. **CI cross-check:** the plain-Vulkan build under `VK_LAYER_KHRONOS_json_gen`; that JSON is diffed against ours,
   and against `vksc/hello/pipelines/*.json` for the first rows.
5. **Startup check:** the SC build checks each row's UUID and `pipelineMemorySize` against the embedded cache header.

**Visibility.** `lib/io/vkdev` is reachable from drivers (`lib/drv/display`) only. Modules and views see `lib/ui`,
whose display-list slot layout is plain C with no Vulkan type; the driver maps it to buffers.

## 6. Wasm and the browser (phase D)

### 6.0 The port model (the single statement; `simple-fit.md` follows it)

- **One `c_wasm` module.** The host core (evhost, the plan, the system's modules), `lib/ui`, and **the web root**
  (`lib/drv/web`), which replaces `lib/drv/root`'s POSIX parts.
- **Exports (JS → C):** `web_open()`, `web_push(bytes)`, `web_turn(now_wait)`, and buffer accessors (input area,
  display-list slot table + dirty-range list, text arena, CPU framebuffer).
- **Imports (C → JS): module `simple_port`, 14 functions, synchronous, mirroring `lib/base/ports/ports.h`:**

| Port table | Imports (`simple_port.<port>_<op>`) | Backing in the Worker |
|---|---|---|
| `ports_kfs_ops_t` | `kfs_read_all`, `kfs_read_at`, `kfs_truncate`, `kfs_replace`, `kfs_append_sync`, `kfs_list`, `kfs_remove`, `kfs_free_bytes` | OPFS sync handles (§6.3) |
| `ports_clock_ops_t` | `clock_now_ms` | `performance.now()`; scripted in tests |
| `ports_wall_ops_t` | `wall_now_utc` | `Date.now()`; scripted in tests |
| `ports_random_ops_t` | `random_fill` | `crypto.getRandomValues` |
| `ports_lock_ops_t` | `lock_acquire`, `lock_release`, `lock_held` | the exclusive sync handle on `lock`, taken before `web_open` |

  - Parameters are the `ports.h` ones with pointers as offsets into wasm memory and `core_str_t` as (offset,
    length). No `size` op: the review was right that it is not in `ports_kfs_ops_t`.
  - No import is async, and none touches the GPU, the DOM or the network.
- **Only the web root declares imports** (minor 5). G1 governs module objects, so the host core and the web root
  may reach ports; but in the wasm closure exactly one module, the web root, may carry
  `__attribute__((import_module, import_name))`. Its C trampolines fill the port tables. Every pure module imports
  nothing (the counter probe: `imports=[]` [F]).
- **Gate items (phase D):**
  - `c_wasm` gains two literal attributes, `imports = [...]` and `import_root = "<target>"`;
  - the export reader gains `--expect-import`, so the import section must equal `imports` exactly;
  - a source rule: `import_module`/`import_name` appear only in files of `import_root`.
  An undeclared undefined symbol already fails the link (`lld: error: undeclared.o: undefined symbol:
  helper_not_defined`) [F `probes/wasm/imports/`].
- **Limits.** The kfs trampolines implement `ports.h` signatures of 5–6 parameters, so the web root needs
  `[[limits.allow]]` entries like `rawfile_fixture.c`'s; the wave-5 lead adds them at merge.
- **Async work happens only in JS, between turns:** opening handles, the lock, `estimate()`, the real
  `removeEntry`, network I/O.

### 6.1 Probe: a pure module, native vs wasm, with the gate's lld [F `probes/wasm/`]

`counts.counter` and its closure (12 files unchanged + a 94-line shim), clang-19, sealed flags. Pinned
`lld -flavor wasm`: **7,264 B**, imports `[]`, sha256 `a4f2c719…8c4b`, the same on a second link. 14 events in,
1,392 B out under node 22.23.1 in 3.8 ms; output sha256 `28bc254c…a3ac` for native and both wasm links.

### 6.2 Probe: what stops `lib/rt` from building freestanding (M6) [F `probes/m6/`]

179 of 183 non-test sources of `lib/{rt,base,drv,ds}` compile for wasm32 with the gate's flags. The 4 failures:

```
lib/drv/root/src/root_flock.c:1:10: fatal error: 'errno.h' file not found
lib/drv/root/src/root_main.c:1:10: fatal error: 'signal.h' file not found
lib/rt/evinbox/src/evinbox_fifo.c:108:44: error: implicit conversion loses integer precision: 'uint64_t' (aka 'unsigned long long') to 'size_t' (aka 'unsigned long') [-Werror,-Wshorten-64-to-32]
lib/rt/evinbox/src/evinbox_push.c:45:38: error: implicit conversion loses integer precision: 'uint64_t' (aka 'unsigned long long') to 'size_t' (aka 'unsigned long') [-Werror,-Wshorten-64-to-32]
```

`evcat` compiles, but the gate's mbedTLS 3.6.7 fails in every file (`library/alignment.h:16:10: fatal error:
'stdlib.h' file not found`). `sha256.c` alone compiles with 4 empty private stubs and needs only `memcpy`, `memset`
and `mbedtls_platform_zeroize`.

| Change | Owner | Lands on |
|---|---|---|
| `gate//third_party/mbedtls:sha256` (sha256.c, minimal config, private stubs, 5-line zeroize, digest self-test) | gate | gate main |
| `evcat` dep → `mbedtls:sha256`; `evinbox` two checked narrowings | wave-5 lead (`lib/rt`) | `wave5` |
| the web root (`lib/drv/web`) in place of `root_flock.c`/`root_main.c` | UI lead | `ui` |

### 6.3 OPFS as the kfs port (M7) [F `probes/opfs/result.json`]

Dedicated Worker, headless Chromium 153, `bwrap` without `/dev/dri`:
- `read`, `write`, `flush`, `getSize`, `truncate`, `close` are synchronous; a second `createSyncAccessHandle` is
  refused (`NoModificationAllowedError`), so the handle is the lock.
- Append + flush, 200 × 104 B: **flush median 3.9–4.6 ms**, max 9.9–11.9 ms; `fdatasync` on `/data` median 4.74 ms.
  Flush behaves like a real sync [F timing; Chromium source not read, U].
- Listing and `removeEntry` are async (0.2–0.5 ms); `removeEntry` is refused while a handle is open.
- `persist()` is absent in Workers; in the window it returned **false**. `estimate()` quota 10.7 GB.

**Each op (minor 3):**
- **`read_all`:** `getSize()`, then `read` into the caller's buffer; `cap` too small is the port's existing error.
- **`read_at`, `truncate`:** direct handle calls. **`append_sync`:** `write` at `getSize()` + `flush()`.
- **Fixed name set, pre-opened.** Before `web_open`, JS opens every name the web root can use: `raw.log`, `raw.cut`,
  the poison mark, both slots of each `replace` name, `names.0`/`names.1` and `lock`. `list` answers from that set
  minus tombstones.
- **`replace`:** two slots (`name.0`/`name.1`), each with generation, length and CRC; write the older slot, flush;
  a read takes the valid newest slot. Atomic on reopen without rename.
- **`remove` (durable):** truncate to 0, then add the name to the **tombstone set**, written with the same two-slot
  protocol to `names.0`/`names.1` and flushed before the call returns. At open, JS reads the tombstones, treats
  those names as absent, and runs the real `removeEntry` between turns; a crash in between cannot bring back the
  poison mark.
- **`free_bytes`:** `quota − usage` from the last `estimate()`, refreshed between turns; approximate, so `LOW_SPACE`
  keeps a margin.
- **Lock:** `lock_acquire` succeeds iff JS holds the `lock` handle (taken before `web_open`); `lock_held` reports
  it; `lock_release` marks it for closing between turns.
- **Blobs** (names created at run time) are out of the first browser target.

**Durability (N-M6, D9).** `flush()` covers a crash of the tab; eviction and "clear site data" do not. The browser
build is a **test and demo target**: it never routes `till.sale_closed` and refuses to act as a till until links
and server acks exist. A standalone browser till needs a granted window-context `persist()` and a fallback rule,
which is the owner's decision.

### 6.4 The browser display path: one path

1. The display list is wasm state, folded from `ui.prims` deltas into fixed slots.
2. After each turn JS calls `queue.writeBuffer` for exactly the dirty slot and text-arena ranges.
3. It runs the fixed encoder (bin, summarise, raster) and presents on the `OffscreenCanvas`.

No readback in production (`mapAsync` only in tests). If `requestAdapter()` fails, the wasm CPU raster fills the
framebuffer and JS calls `putImageData`. Native maps the prims buffer once (two copies, two frames in flight).

### 6.5 What is wasm and what is JS

| Part | Native | Browser |
|---|---|---|
| Host core, modules, views, `lib/ui` | C | the same C in one `c_wasm` |
| Display driver | C, linked Vulkan via `lib/io/vkdev` | **JS** ≤ 350 lines: dirty `writeBuffer`, 3 pipelines, present |
| Storage, lock, clocks, random | POSIX ports | **JS** ≤ 300 lines behind `simple_port` |
| Input | X11 (fixed-size window) | **JS** ≤ 150 lines: DOM events → `postMessage` → `web_push` |
| Scheduler | the loop driver blocks | **JS** ≤ 150 lines: `web_turn` on message, timer or refresh |

- One Worker owns the `OffscreenCanvas`; the main thread only forwards events (≤ 100 lines). No threads, no
  SharedArrayBuffer.
- **Clock readers (BI2, N-M7).** JS reads `performance`, `Date`, rAF and DOM event stamps only inside the
  `simple_port` clock functions and the scheduler's refresh source; the lint bans them anywhere else.
- emscripten adds libc, malloc and a C WebGPU API native does not use; WASI has no browser runtime.
  **Freestanding clang + hand JS is the recommendation.**

### 6.6 Testing the JS drivers, and the size cap (M12)

1. **node with fakes** (every change, < 1 s): a fake `GPUDevice` records calls; fake sync handles hold
   `Uint8Array`s. Recorded scripts check the exact `writeBuffer` ranges, pass order, call order around `web_turn`,
   replace/remove/tombstone semantics, and tab-crash recovery (truncate mid-group, crash between tombstone and
   `removeEntry`, reopen).
2. **Headless Chromium replay** (every JS or WGSL change, ~5–10 s), **scripted for determinism (minor 4):**
   - `clock_now_ms` and `wall_now_utc` return the values recorded in the input log (each step's `time_us`); the
     native run reads the same script through its port fakes;
   - refresh points come from the script (the scheduler's refresh source is rAF in production, the script in tests);
   - `ui.timing` gets the scripted values, so no wall-clock measurement enters the log.
   - Asserts: OPFS `raw.log` sha256 = native's; the display-list digest at every `ui.presented` = native's; two runs
     give identical canvas pixels; no `uncapturederror`, error-scope error, `error`/`unhandledrejection`,
     `console.error` or `device.lost`. Fault scripts force a lost device and a missing adapter.
3. **Static:** `node --check`; a lint bans `eval`, `Function`, `innerHTML`, `import()`, `fetch` outside the network
   driver, timers outside the scheduler, clock reads outside `simple_port`. No npm.
4. **The cap:** `web_bundle` fails above **1,200 hand-written JS lines in total or 400 in a file**, or on a file not
   in its list. The budget above is 1,050.

## 7. Native Vulkan, the window, and the real GPU (phase B)

### 7.1 How N2 is enforced: link the loader (M5) [F `probes/m5/`]

- `frame_calls.c` with pinned clang-19 `--sysroot=<bullseye> -fuse-ld=lld -lvulkan`: `U vkEnumerateInstanceVersion`,
  `NEEDED libvulkan.so.1`; it ran: `version=1.4.341`.
- Each module's policy `allow` lists its `vk*` imports (startup: create/allocate/bind/record; frame: the six frame
  calls; shutdown: destroy/free). A `vk*` elsewhere is a `denied-symbol`.
- Extension functions come only from `vkGetDeviceProcAddr`, imported by the startup module, into one struct type
  per phase. [P]
- Fault injection: a testkit `c_library` defines the frame calls; objects win over the shared loader at link
  time. [P; measure in phase B]
- The SC CI build links `libvulkansc.so` from the bundle as a test-only linkable. [P]

**Large structs vs `-Wframe-larger-than=512`.** `sizeof(VkPhysicalDeviceProperties) == 824`; a local
`VkPhysicalDeviceProperties2` gives `error: stack frame size (872) exceeds limit (512) in 'probe_properties'` [F].
So every Vulkan struct lives in caller storage: a `vkdev` struct is a field of the composition root's one static
block (`allow_mutable_data` on the root only); `lib/io/vkdev` keeps no static state. [P]

### 7.2 Window and real GPU (facts)

- COSMIC on Wayland with Xwayland. Phase B uses X11 via the sysroot (T117) with a fixed-size window, so there is
  no swapchain re-creation after the seal. Wayland and xkbcommon are in the sysroot archive for later.
- `vulkaninfo` on RADV (RX 6700 XT, Mesa 26.2.4): robustBufferAccess2, pipelineRobustness, 64-bit timestamps,
  `VK_KHR_pipeline_binary`, `VK_EXT_device_fault`; lavapipe lacks the last two, so both are optional.
- `hello_sc` on radeon, once, through the SC emulation: PASS, 0 validation errors; image sha256 `7196c563…ca57`
  equals lavapipe's. No GPU run was made in revisions 2 or 3.
- **GPU timestamps (N-M7):** a BI2 reader, nightly only, into `ui.timing` as recorded-only, and only if the ruling
  keeps them; the per-change path reads none.
- Owner apt packages, only for prototypes outside Buck2: `libvulkan-dev libx11-dev libxcb1-dev libwayland-dev
  wayland-protocols libxkbcommon-dev`.

## 8. CI matrix

| Job | Phase | When | Where | Fails on |
|---|---|---|---|---|
| C build + tests, release/san/fuzz, `c_perf` baselines | A | every change | RE | gate rules |
| Atlas digest; ASCII prototype equality; Latin-1/Cyrillic/€/№ CPU goldens | A | every change | RE | digest or pixel hash |
| `evlimits` + border check with the `lib/ui` scope lines | A | every merge | RE | any finding |
| Shader gates (naga, spirv-val, lint) for shipped and test WGSL | B | every change | RE | any error, any capability but `Shader` |
| `c_font` regenerate = checked-in atlas | B | every change | RE | byte diff |
| Pipeline table → JSON → pcconvk | B | every change | RE | pcconvk error, UUID mismatch |
| lavapipe, linked loader: VVL sync + GPU-AV; C = GPU on test WGSL; dirty upload ≡ full upload | B | every change | lavapipe (local until the image has Mesa) | any message, any byte diff |
| SC emulation on lavapipe | B | every change | same | any message |
| Replay, step bounds, S1–S6 workloads | C | every change | RE | diff, bound |
| wasm build, export + import table, web-root-only imports, node replay ≡ native | D | every change | RE | table, rule or byte diff |
| JS in node with fakes; headless Chromium scripted replay | D | JS/WGSL change | RE / local `bwrap` | assertion, digest, any GPU/JS error |
| Width sweep + 1,000-scene fuzz; json_gen diff; bundle rebuild-and-diff | B | nightly | lavapipe / RE | mismatch, diff |
| Real GPU: self-test, present smoke; GPU timestamps if BI2 keeps them | B | **per run, with the owner's go** | this desktop | hash, fault, perf > 20% |

### Diagram (b): the CI matrix

```mermaid
flowchart TB
    change([change]) --> A
    subgraph A[Phase A: pure C, pin 225280d]
      c[lib/ui build + tests<br/>release · san · fuzz · perf]
      fa[atlas digest<br/>ASCII = prototype<br/>Latin-1 · Cyrillic goldens]
      sc0[evlimits + border<br/>lib/ui scope lines]
    end
    A --> B
    subgraph B[Phase B: pin with Vulkan items]
      sh[WGSL gates<br/>naga · spirv-val · lint · RZSW]
      cf[c_font = checked-in atlas]
      pt[lib/io/vkdev/pipetab<br/>→ JSON → pcconvk]
      vk[lavapipe, linked loader<br/>VVL sync + GPU-AV]
      scm[SC emulation]
    end
    sh --> pt --> scm
    sh --> vk
    B --> C[Phase C: replay · bounds · S1–S6]
    C --> D
    subgraph D[Phase D: pin with wasm items]
      wasm[c_wasm: exports + 14 imports<br/>web root only]
      jsn[JS in node, fakes]
      web[headless Chromium<br/>scripted clocks + refresh<br/>digests ≡ native]
    end
    wasm --> web
    jsn --> web
    B -.nightly.-> n[sweep + fuzz · json_gen diff<br/>bundle rebuild-and-diff]
    n -. owner go per run .-> gpu[real GPU: self-test · present<br/>timestamps only if BI2 keeps them]
```

## 9. Diagram (a): the build graph

```mermaid
flowchart LR
    subgraph A[Phase A: no gate change]
      ui[lib/ui: node · build · layout · hit · check · text<br/>emit · display-list fold · bin twin · raster · font]
      atl[lib/ui/font atlas.bin<br/>295 glyphs, 23,896 B, sha256 checked in]
      atl -->|c_embed| ui
    end
    subgraph G[Gate main, then the pin moved by the wave-5 lead]
      llvm[LLVM 19.1.7 + sysroot<br/>+ libvulkan member, B]
      hdr[Vulkan-Headers 1.4.341, B]
      naga[naga 31.0.1, B]
      kb[Khronos bundle, B]
      cfont[c_font + stb_truetype + TTF, B]
      wt[mbedtls:sha256 · expect-import ·<br/>web_bundle · node · Chrome, D]
    end
    subgraph B[Phase B]
      vkdev[lib/io/vkdev<br/>pipetab · create-infos]
      wgsl[WGSL shipped: bin + raster<br/>test-only: layout · emit · hit · check]
      disp[lib/drv/display]
    end
    cfont -->|regenerate = checked in| atl
    wgsl --> naga -->|RZSW + spirv-val + lint| spv[SPIR-V] -->|c_embed| vkdev
    hdr --> vkdev
    vkdev -->|pipejson| pcc[pcconvk] --> cache[SC cache]
    kb --> pcc
    ui --> disp
    vkdev --> disp
    disp --> llvm --> native[native binary<br/>-lvulkan · X11]
    subgraph D[Phase D]
      root[lib/drv/web<br/>the only import_root]
      js[JS ≤ 1,200 lines]
    end
    ui -->|c_wasm, pinned lld| wasmmod[app.wasm<br/>14 simple_port imports]
    root --> wasmmod
    wt --> wasmmod
    wasmmod --> bundle[web bundle<br/>wasm · js · bin/raster WGSL · atlas]
    js --> bundle
    native --> rn[reports: lavapipe · SC · goldens · C = GPU]
    bundle --> rw[reports: node fakes · Chromium scripted replay]
```

## 10. Order of work, branch and gate pins [P]

Task numbers are `ui.md`'s U table, the one list (minor 13). This section adds only what the build needs.

### 10.1 Where phase A merges: the `ui` branch

- **Branch names.** The plan lives on `ui-plan`; the integration branch is `ui`. (Git refused `ui` while `ui/plan`
  existed, because refs are paths; the plan branch was renamed.)
- **`ui` is cut from `wave5`.** The UI lead merges lane branches into `ui` after both merge checks pass (below), and merges
  `wave5` into `ui` (a merge, never a rebase: lanes branch from `ui`) at least daily and before every merge-back.
- **The scope lines: one writer.** The UI lead writes the `lib/ui` lines on `ui`; the wave-5 lead accepts them (or
  edits them) when `ui` merges back into `wave5`. Nobody edits them on `wave5` first. Proposed `tools/evscopes.toml` changes:

```toml
module_may_use = [..., "lib/ui"]
view_may_use   = [..., "lib/ui"]
driver_may_use = [..., "lib/ui"]
[limits]
checked = [..., "lib/ui", "lib/io/vkdev", "lib/io/surface"]
```

  - `lib/io/vkdev` and `lib/io/surface` beat the exempt `lib/io` by the longer-path rule, so they get the 20-line and
    4-parameter rules (minor 6). `lib/io` stays out of `module_may_use` and `view_may_use`, so Vulkan types stay
    invisible to modules.
  - `test_may_use` is unchanged if module tests inherit `module_may_use` [U: confirm in the border check]. An
    `[[application]]` for `uidemo` comes with U6.
- **What this means for conflicts.**
  - `lib/ui`, `lib/io/vkdev`, `lib/io/surface`, `lib/drv/display` and `lib/drv/web` are new directories, so merging
    `wave5` into `ui` cannot conflict on them.
  - The **only lead-owned file `ui` edits is `tools/evscopes.toml`**. Its lists are single logical lines, so any
    `wave5` change to the same list conflicts textually; the resolution is mechanical (take `wave5`'s line, re-add
    the `lib/ui` entries). `[[limits.allow]]` entries for the web root are left to the wave-5 lead.
  - `ui` never edits `lib/rt`, `lib/base` or the gate submodule: the `evcat` and `evinbox` fixes and every pin move
    land on `wave5` and reach `ui` by the next merge.
  - The real risk is semantic: a `wave5` change to a `lib/base`, `lib/fmt` or `lib/ds` API that `lib/ui` uses
    breaks the build with no textual conflict. The merge checks run after every `wave5` merge to catch it.
- **Merge order** for every UI merge: first `verify_w5.sh`, unchanged (it builds and tests the whole tree in
  release and san); then `tools/ui-check.sh` on verify's outputs, with the step sets of `enforce-perf.md` §2.6.
  - At merge-back `ui` already contains the `wave5` tip, so the wave-5 lead's merge brings only the UI directories
    and the scope lines.

### 10.2 Gate items per phase, and who moves the pin

| Task (`ui.md` §5) | Gate items it needs (each lands on gate main first) | Simple pin |
|---|---|---|
| **U1, U2** (phase A) | **none**: `c_library`, `c_test`, `c_fuzz`, `c_perf`, `c_embed` exist at `225280d` [F] | stays |
| **U4** `lib/mod/ui` | none (pure modules on `evtest_kit`) | stays |
| **U3** `lib/io/vkdev` with `pipetab`, offscreen harness; then **U5** `lib/drv/display`, **U6** `systems/till` + `apps/uidemo` (phase B) | sysroot members `libvulkan.so*`; `vulkan` in `_SYSTEM_LIBS` + `facts_data` + canary; Vulkan-Headers 1.4.341 fetched tree; `toolchains//:naga`; `toolchains//:vk_bundle`; `c_shader`; `c_font` (+ stb_truetype); `c_pipelines`; rigor-c twins | move 1 |
| **U7** web root + `c_wasm` core, **U8** JS driver (phase D) | `mbedtls:sha256`; `c_wasm` `imports`/`import_root` + `--expect-import` + the source rule; `web_bundle`; `toolchains//:node`, `:chrome_headless`; rigor-c twins | move 2 (one move if D's items are ready with B's) |
| U9, U10 | none beyond the above | – |

- **Who:** gate lanes open PRs on gate branches and the gate owner merges them to gate main. **Only the wave-5 lead
  moves the Simple pin** (BR1), on `wave5`, as its own commit, checked on its own before any UI merge uses it.
- **Cost of a move:** the first move takes all 294 (and growing) gate-main commits, including the `android`/`log`
  system libs and any new rules, which may change grades. Moving early and separately, before U3 needs it, keeps
  that diff apart from UI work.

### 10.3 U3 before the pin, and what its exit check waits for

- **U3 starts outside Buck2** in `/data/simple-ui`: the SC stack is already built in `/data/simple-ui/vksc`. Nothing
  that includes a Vulkan header merges into `ui` before move 1.
- **The plain validation layers are not built yet.** Vulkan-ValidationLayers (sync + GPU-AV) with its Headers and
  Loader at `vulkan-sdk-1.4.341.0` must be built from Khronos source first (UR3; no SDK download), at `-j 4` on
  `/data`, before U3's "validation layers clean" can be checked.
- **U3's exit check waits for U2**, because "C = GPU (bin)" compares against U2's C bin twin, and **for the owner's
  go** for its one real-GPU run (D7).
- The phase-A prototype digests (ASCII scenes) are recorded once from the GPU prototype on lavapipe, so no merge
  check of U1 or U2 runs a GPU.

## 11. Probe files

| Path | What |
|---|---|
| `probes/font/` (`gen_atlas*.c`, `atlas.bin`, `atlas_euro.bin`, `atlas_295.bin`, `report*.txt`) | the atlas: counts, clipping, digests (295 is current) |
| `probes/wasm/` (`build.sh`, `link_pinned.sh`, `src/`, `shim/`, `rt/`, `gen_events.py`, `run_node.mjs`, `imports/`) | native vs wasm32; pinned lld; declared imports |
| `probes/m6/` (`compile.sh`, `out/`, `stub/`) | what blocks `lib/rt` + mbedTLS freestanding |
| `probes/opfs/` | OPFS sync handles in a Worker |
| `probes/m5/` | linked loader, frame-size limit |
| `probes/webgpu/` | WGSL in Chromium WebGPU, no GPU |
| `probes/naga/` | SPIR-V reproducibility, `ReadZeroSkipWrite` |
| `probes/gpu/` | real GPU and lavapipe logs |
