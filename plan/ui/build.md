# Simple UI: the build-system plan (revision 2)

*2026-12-06. Revision 2 answers review-1 (M5, M6, M7, M12, m3, m4, m8, m9, m12) and the lead's design change:
- emit runs in C, in a pure module;
- the display list (fixed primitive slots) is state folded from `ui.prims` delta events;
- the display driver only uploads changed slot bytes, runs the fixed GPU program (bin + raster) and presents.

**Tags.** **[F]** fact, with the command, log or file:line behind it. **[P]** proposal. **[U]** not verified.
Every probe is under `/data/simple-ui/plan/probes/` and can be re-run. Nothing was written in
`/data/simple-wt/W5`: it was read at `838159d6`. No Buck2 command was run.*

## 1. Short answer

1. **Toolchains follow the gate's model.** Each tool is fetched by sha256 or built by a Buck2 action from pinned
   sources. New steps are gate macros: `c_shader`, `c_pipelines`, `web_bundle`. Product BUCK files stay
   literal-only. [P]
2. **Every Vulkan tool is built from Khronos sources** (lead ruling UR3): headers, loader, validation layers (sync +
   GPU-AV), SPIRV-Tools, the SC stack and `json_gen`. There is no SDK download. naga is built offline by cargo
   from a pinned Rust and the 67 locked crates. [P]
3. **Native Vulkan is linked, not `dlopen`ed** (M5). The pinned sysroot already contains `libvulkan.so.1.3.224`;
   it only needs a `system_libs = ["vulkan"]` entry, like X11 (T117).
   - Every `vk*` call is then a link-level import, so N2's per-module allow lists see it.
   - A probe linked and ran with the pinned clang-19 and lld. [F]
4. **One bounds policy: `ReadZeroSkipWrite`** for every SPIR-V entry point (m3, UR1). WebGPU cannot take naga's
   policy, and Tint clamps instead. Source-level clamps make out-of-range indices unreachable, so the native
   tests are the reference. [F/P]
5. **Shipped WGSL is bin + raster only** (3 pipelines). layout, emit, hit and check WGSL are test-only: bulk
   sweeps and C = GPU equality. [P, lead design]
6. **Wasm: one module from the existing `c_wasm`, with a fixed synchronous import table** (M7).
   - Imports are the ports only, module `simple_port`.
   - Exports are the turn and buffer entry points.
   - Storage is OPFS `FileSystemSyncAccessHandle` in one dedicated Worker.
   - JS reaches the GPU only to upload dirty display-list slots and run bin + raster.
7. **What stops `lib/rt` in wasm today is narrow** (M6).
   - Of 183 `lib/{rt,base,drv,ds}` sources, 179 compile freestanding with the sealed flags.
   - Failing: 2 `evinbox` lines (64→32-bit `size_t`, `-Wshorten-64-to-32`) and the POSIX `lib/drv/root`
     (`errno.h`, `signal.h`).
   - mbedTLS fails in every file on `<stdlib.h>`.
   - `sha256.c` alone builds with 4 empty private stub headers.
   - Fix: a gate-owned `mbedtls:sha256` target, which `evcat` switches to.
8. **The wasm link uses the gate's pinned lld** (m8). It runs on RE workers. On this host it needs the worker
   image's `libxml2.so.2` via `LD_LIBRARY_PATH`.
   - Result: 7,264 bytes, reproducible sha256 `a4f2c719…8c4b`.
   - The output is still byte-identical to native (`28bc254c…a3ac`). [F]
9. **JS drivers are tested for real** (M12).
   - In node, against fakes, from recorded scripts.
   - In headless Chromium with real WebGPU (SwiftShader) and real OPFS: one input log must give the same OPFS
     log, display-list and frame digests as native.
   - Any uncaptured GPU error, exception or rejection fails the test.
   - JS is capped at 1,200 lines in total. [P]

## 2. Facts that constrain the plan

| Fact | Source |
|---|---|
| Buck2 pinned by sha256 `400f5fde…fa94`; prelude bundled | `gate/docs/toolchain.md:11-12` |
| LLVM 19.1.7 release (sha256 `4a5ec539…f679`), unpacked on RE by `fetched_tree`, verified against `llvm.manifest` | `gate/toolchains/BUCK:66-108`, `fetch.bzl`, `toolchain.md:17-50` |
| Sysroot: Chromium bullseye (glibc 2.31). Members today: libc, X11 headers, libX11/libxcb (T117) | `gate/toolchains/BUCK:110-206` |
| **The same sysroot archive also holds** (not yet members): `vulkan/*.h` (header 1.3.224), `libvulkan.so.1.3.224`, `wayland-client*.h`, `libwayland-client.so.0`, `xcb/`, `xkbcommon/`, `libxkbcommon.so.0`, `libdl.so`. Same archive: `libX11.so.6.4.0` sha256 `592c5c17…` matches `sysroot.manifest` | full extraction at `/data/cache/fuzz-trial/sysroot` |
| `system_libs` allow-list: `pthread`, `X11` | `gate/docs/product-checks.md:105-128` |
| Mutable static data: `allow_mutable_data` per module (gate policy); used for "the one static memory block of the composition root" | `product-checks.md:178-186`; `gate/products/annas-c/policy.toml:414` |
| wasm32: `c_wasm`, freestanding clang-19, 9 string functions, `lld -flavor wasm`, no `--allow-undefined`; allowed in product BUCK | `gate/rules/wasm.bzl`, `toolchain.md:82-161`, `gate/gate/rigor_lib/buckfiles.py:24` |
| RE tools load the worker image's glibc/libstdc++/libxml2 | `toolchain.md:166` |
| No Rust in Simple | `find` over W5 |
| The gate is being ported to C (rigor-c); new macros need a twin there | memory `gate-owner-decisions-2026-11` |

## 3. Toolchains as Buck2 targets

| Tool | Source and version | Licence | Pin | Build time | Size | Buck2 target | Cached |
|---|---|---|---|---|---|---|---|
| C, native | LLVM 19.1.7 + bullseye sysroot (exists) | Apache-2.0 WITH LLVM-exception | sha256 + manifest [F] | ~120 s unpack, once | 1.65 GB / ~0.9 GB | `toolchains//:cxx_linux` | action cache, verified |
| C, wasm32 | the same clang-19 + `lld -flavor wasm` (exists) | same | same | 0 | 0 | `cxx_wasm`, `c_wasm` | yes |
| Vulkan link (native) | sysroot `libvulkan.so.1.3.224` + its symlinks as new members; headers from Vulkan-Headers v1.4.341 (row below), because the 1.3.224 headers lack `VK_EXT_device_fault` and `VK_KHR_pipeline_binary` | Apache-2.0 | sysroot manifest gains 3 lines; `system_libs` gains `vulkan` (gate) [P] | 0 | 58 KB [F] | `-lvulkan` via `system_libs` | yes |
| naga | naga-cli **31.0.1** (`naga` crate sha256 `17ba9a16…f508`) | MIT OR Apache-2.0 [F] | Rust 1.99.1, manifest 2026-10-15: rustc `2ff05ff9…`, cargo `53f35219…`, rust-std `109b0742…` [F]; 67 crates by `Cargo.lock` checksum (`probes/naga/naga-cli-31.0.1.Cargo.lock`) | 22 s at -j 8 [F `cache/naga-install.log`] | 7.0 MB [F] | `toolchains//:naga`: three `fetched_tree`s + one `download_file` per crate + one action `cargo build --release --offline --locked -j 4`, linked by clang-19 + sysroot [P] | yes |
| **Khronos Vulkan bundle** (lead UR3) | the 13 SC repos of `vksc/README.md` plus Vulkan-Headers, Vulkan-Loader and Vulkan-ValidationLayers at tag `vulkan-sdk-1.4.341.0`, and the `json_gen` layer of VulkanSC-pcutil (it needs the non-SC headers and loader) | Apache-2.0 (+MIT, BSD, BSL-1.0) | **Phase 1:** `build_stack.sh` extended and its install tree packed as one tarball, sha256 + file manifest. **Phase 2:** a gate `cmake_tree` rule on RE (needs libstdc++ headers as sysroot members, pinned cmake + ninja) [P] | SC stack 3–4 min [F]; plain VVL with GPU-AV is bigger, est. 5–10 min at `-j 4` to stay below the 8 GB cap [U] | SC 114 MB [F]; plain about +150 MB [U] | `toolchains//:vk_bundle`, sub-targets `:spirv-val`, `:pcconvk`, `:vvl`, `:vvl_sc`, `:loader_sc`, `:json_gen` | yes; nightly rebuild-and-diff |
| lavapipe | Mesa 26.2.4, distro [F] | MIT | phase 1: version recorded in each report; phase 2: in the digest-pinned worker image [P] | – | – | ICD path in the test env | – |
| node | 22.23.1 [F] | MIT | `fetched_tree` by sha256 [P] | – | ~30 MB [U] | `toolchains//:node` | yes |
| Headless Chromium | Chrome for Testing 153.0.8010.12 headless shell [F] | BSD-3 + others | `fetched_tree` by sha256; a ~150-line CDP driver in node, no Playwright [P] | – | ~110 MB [U] | `toolchains//:chrome_headless`, run in `bwrap --dev /dev` (no `/dev/dri`) | yes |
| Font atlas | `gen_font.c` (stb_truetype) + a TTF by sha256; Latin + Cyrillic (review M11) | MIT/PD; font licence | [P] | < 1 s | – | `c_binary` exec dep of `c_shader` | yes |

**Memory (m12).**
- Every source build is on `/data` and capped at `-j 4`, so it stays below 8 GB per command, under the tree lock.
- The naga build peaked well below this cap [U, not measured].
- The VVL `-j` value is set by measurement on its first build.

**The wasm and native link with the pinned lld (m8).**
- `bin/lld` of LLVM 19.1.7 needs `libxml2.so.2`. This host has only `.so.16`.
- On RE that is fine: the worker image supplies it.
- Locally, `LD_LIBRARY_PATH=/data/cache/rigor-c-generate/worker-lib` (that image's copy, kept by the rigor-c capture)
  makes it run. `probes/wasm/link_pinned.sh` and `probes/m5/` do this. [F]
- Buck2 builds keep linking on RE, so nothing changes in the gate.

## 4. Shaders: one WGSL source, two outputs, one bounds policy

```
common.wgsl + bin.wgsl                      --assemble--> bin.wgsl      (shipped)
common.wgsl + raster.wgsl (atlas is a buffer) --assemble--> raster.wgsl (shipped)
common.wgsl + layout|emit|hit|check.wgsl    --assemble--> test-only WGSL (C = GPU sweeps, never shipped)
<pass>.wgsl --naga validate--> ok
<pass>.wgsl --naga --entry-point E --spirv-version 1.0 --index-bounds-check-policy ReadZeroSkipWrite
            [--keep-coordinate-space for vertex]--> E.spv --spirv-val vulkan1.2--> --lint: Shader cap only--> ok
E.spv --c_embed--> C arrays (plain Vulkan) ; E.spv + JSON --pcconvk--> cache --c_embed--> SC build
bin.wgsl, raster.wgsl --as is--> web bundle (Tint compiles at startup; validated in CI by headless Chromium)
```

**`ReadZeroSkipWrite` works on every shipped entry point (m3)** [F `probes/naga/rzsw_*.spv`]:
- `bin_tiles` (24,104 B), `summarise_bins` (23,012 B), `fullscreen_vertex` (50,552 B) and `shade_pixel`
  (55,556 B) all pass `spirv-val --target-env vulkan1.2`.
- Each uses only `OpCapability Shader`. They are 2–3% larger than with `Restrict`.
- Through the SC emulation, `hello_sc` built with this policy passes on lavapipe with 0 validation errors
  (`probes/gpu/hello_lvp_naga_rzsw.log`; compute pool entry 752 B).

**WebGPU differs only out of range.**
- naga's WGSL backend applies no bounds policy, and Chrome's Tint applies its own robustness, which clamps.
- So an out-of-range access reads zero on Vulkan but a clamped element on the web.
- Every index is clamped in the WGSL source first, so the policy is a second line that tests never reach.
- The C twin and native runs are the reference. [P]

**Facts kept from revision 1:**
- naga SPIR-V output is byte-reproducible.
- naga's WGSL → WGSL rewrite changes the text, so the browser gets the assembled source.
- All 6 assembled files compiled in headless Chromium WebGPU, 9 pipelines, also at the default limit of 8 storage
  buffers (`probes/webgpu/`).
- Shipping only bin + raster lowers the per-stage storage-buffer need further [P].

**`c_shader(name, wgsl, entries, ship = True|False)`** [P]: a gate macro. For each entry it runs naga, spirv-val
and the lint, then embeds the SPIR-V. `ship = False` modules feed only tests and are refused as a dependency of a
`c_binary` or `web_bundle`.

**Font** [P]: one atlas binary through `c_embed` feeds the CPU raster, the Vulkan upload and the web upload. In WGSL
it is a storage buffer, so there is no generated WGSL `const` that could drift from the C copy.

## 5. One table → C create-infos and pipeline JSON

Shipped pipelines: `bin_tiles`, `summarise_bins` (compute) and `raster` (`fullscreen_vertex` + `shade_pixel`).
Test-only pipelines live in a second table that only test binaries link. [P]

```c
typedef struct {
    uint16_t id;                 /* enum ui_pipeline */
    uint8_t kind;                /* compute | graphics */
    uint8_t blend;               /* none | premultiplied */
    uint32_t bindings;           /* bit n = binding n used */
    const char *entries[2];
    const uint32_t *spirv[2];
    uint32_t spirv_words[2];
} ui_pipe_row;
```

1. **`lib/ui/pipetab`**, a pure module over caller storage. `pipetab_expand(row, storage)` fills the whole
   create-info graph: set layout, pipeline layout, render pass, `Vk*PipelineCreateInfo` and, for SC,
   `VkPipelineOfflineCreateInfo`.
2. **`pipetab_json(expanded, out, capacity)`** serialises those **same structs** to the pcconvk JSON, with
   deterministic key order. The UUID is the first 16 bytes of SHA-256(canonical JSON with the UUID zeroed ‖ SPIR-V).
3. **`c_pipelines(name, table, shaders)`**, a gate macro, runs the steps in order:
   - builds `pipejson` (table + pipetab + `main`) for the exec platform and runs it;
   - runs `pcconvk`;
   - turns the cache into C with `c_embed`.
4. **CI cross-check.** The plain-Vulkan build runs under Khronos `VK_LAYER_KHRONOS_json_gen`, now from the
   Khronos bundle, and that JSON is diffed against ours.
5. **Startup check.** The SC build checks each row's UUID and `pipelineMemorySize` against the embedded cache
   header.

The JSON is a serialisation of the bytes the runtime passes, made by the same C code, so the two cannot drift.

## 6. Wasm and the browser

### 6.0 The port model (the single statement; simple-fit.md follows it)

- **One `c_wasm` module.** It holds the host core (evhost, the plan, the system's modules), `lib/ui` (view
  selectors, layout, hit, check, emit, the display-list fold, the CPU raster) and a **web root** composition. The
  web root replaces `lib/drv/root`'s POSIX parts.
- **Exports (JS → C):**
  - `web_open()`, `web_push(bytes)` (input and network bytes framed as events), `web_turn(now_wait)`;
  - buffer accessors: input area, display-list slot table + dirty-range list, text arena, CPU framebuffer.
- **Imports (C → JS): one fixed module `simple_port`, synchronous, ports only.**
  - kfs: `read_at`, `size`, `truncate`, `append_sync`, `replace`, `remove`, `list`, `free_bytes`;
  - clock: `wall_ns`, `monotonic_ns`;
  - `random_fill`.
  - Nothing else. C trampolines fill `ports_kfs_ops_t` and the other port tables with them.
  - No import is ever async, and no import touches the GPU, the DOM or the network.
- **The import table is checked.** A function declared with
  `__attribute__((import_module("simple_port"), import_name(...)))` links as an import with the gate's existing
  `c_wasm` flags. An undeclared undefined symbol still fails the link (`lld: error: undeclared.o: undefined symbol:
  helper_not_defined`) [F `probes/wasm/imports/`].
  - The gate's export reader gains `--expect-import`, so the import section must equal the table. [P, gate]
  - Pure modules still import nothing: the counter probe has `imports=[]` [F].
- **Async work happens only in JS, between turns:**
  - opening the file handles, `navigator.locks`, quota estimate, `persist()`;
  - the real `removeEntry`, and network I/O.

### 6.1 Probe: a pure module, native vs wasm, with the gate's lld [F `probes/wasm/`]

`counts.counter` and its closure: 12 files copied unchanged, plus a 94-line shim. Compiled with clang-19 and the
sealed flags.
- Linked with the pinned `lld -flavor wasm`: **7,264 B**, imports `[]`, sha256 `a4f2c7195eb6…8c4b`, the same on a
  second link.
- (`wasm-ld-22` gave 7,266 B.)
- 14 events in, 1,392 B out, under node 22.23.1 in 3.8 ms.
- sha256 `28bc254c1328b52b48dd6461547e23247261cd16805908c111a8a23102c6a3ac` for native, wasm-ld-22 and
  pinned-lld builds alike.

### 6.2 Probe: what stops `lib/rt` and the host from building freestanding (M6) [F `probes/m6/`]

`compile.sh` compiled every non-test source of `lib/rt`, `lib/base`, `lib/drv` and `lib/ds` (183 files) with
clang-19 for wasm32, the gate's flags and `string.h`. **179 pass.** The 4 failures:

```
lib/drv/root/src/root_flock.c:1:10: fatal error: 'errno.h' file not found
lib/drv/root/src/root_main.c:1:10: fatal error: 'signal.h' file not found
lib/rt/evinbox/src/evinbox_fifo.c:108:44: error: implicit conversion loses integer precision: 'uint64_t' (aka 'unsigned long long') to 'size_t' (aka 'unsigned long') [-Werror,-Wshorten-64-to-32]
lib/rt/evinbox/src/evinbox_push.c:45:38: error: implicit conversion loses integer precision: 'uint64_t' (aka 'unsigned long long') to 'size_t' (aka 'unsigned long') [-Werror,-Wshorten-64-to-32]
```

**`evcat` itself compiles** (13 files), but its dependency does not:
- The gate's mbedTLS 3.6.7 target fails in **every** library file:
  `library/alignment.h:16:10: fatal error: 'stdlib.h' file not found`.
- `gate_platform.c:3:10: fatal error: 'errno.h' file not found` (and `sys/random.h` after it).
- With `MBEDTLS_SHA256_C` alone, `sha256.c` next needs `stdio.h` (`mbedtls/platform.h:58`), then `time.h` and
  `assert.h`.
- With 4 empty private stubs it **compiles**. Its undefined symbols are only `memcpy`, `memset` and
  `mbedtls_platform_zeroize`.
- `platform_util.c` then fails: `call to undeclared function 'free'`.

**The smallest fix, and who owns each part [P]:**

| Change | Owner |
|---|---|
| `gate//third_party/mbedtls:sha256`: `sha256.c` from the same pinned tarball, a minimal config, 4 empty stub headers private to this target (never on a product's include path), a gate-owned 5-line `mbedtls_platform_zeroize` (volatile byte loop). One build for native and wasm32; a gate self-test checks its digests against the full mbedTLS | gate |
| `lib/rt/evcat` BUCK dep `mbedtls:mbedtls` → `mbedtls:sha256`; the code is unchanged (it calls only the sha256 API) | Simple lead (lib/rt) |
| `evinbox` two lines: an explicit checked narrowing to `size_t` (both values are bounded by the inbox capacity) | Simple lead |
| a web root composition in place of `root_flock.c`/`root_main.c` (flock → the exclusive OPFS handle; signals → none) | Simple (UI lane) |
| `--expect-import` in the wasm reader; `c_wasm` probe of evhost + loop in phase A | gate; Simple |

### 6.3 Probe: OPFS as the kfs port (M7) [F `probes/opfs/result.json`]

The probe ran in a dedicated Worker in headless Chromium 153, inside `bwrap` with no `/dev/dri`, with its profile
on `/data`.

| Question | Result |
|---|---|
| Sync API in a Worker | `read`, `write`, `flush`, `getSize`, `truncate` and `close` are synchronous (`getSize` returns a number) |
| Exclusive | a second `createSyncAccessHandle` on the same file is refused: `NoModificationAllowedError`. This is the lock port |
| Append + flush, 200 × 104 B | write median ~0 ms. **flush median 3.9–4.6 ms, max 9.9–11.9 ms.** `fdatasync` on /data: median 4.74 ms, max 14.78 ms. So flush behaves like a real sync [F timing; the Chromium source was not read, U] |
| Read back, truncate | correct (`readBack true`, size 20,800 → 10,400) |
| Directory listing | async (`entries()`), 0.3–0.5 ms |
| `removeEntry` | async; refused while a sync handle is open (`NoModificationAllowedError`); 0.2–0.3 ms once closed |
| rename | `FileSystemFileHandle.move` exists, async |
| `persist()` | **absent in Workers** (`typeof` is `undefined`); in the window it returned **false** (headless, no engagement); `persisted()` false |
| `estimate()` | quota 10,738,466,976 B, usage 1,048,736 B (async) |

**How each kfs call maps, given that `lib/rt` uses `free_bytes` every run, `append_sync` and `truncate` every
commit, `read_all` and `read_at` at open and cut, and `replace` and `remove` only for create, the poison mark and
blobs** (grep of the call sites, [F]):

- **`read_at`, `size`, `truncate`, `append_sync`:** direct sync handle calls. `append_sync` = `write` at
  `getSize()` + `flush()`.
- **Fixed name set, pre-opened.** Before `web_open`, JS opens every name the web root can use: `raw.log`,
  `raw.cut`, the poison mark, and the two slots of each `replace` name. `list` answers from JS's own table of
  these (the Worker is the only writer).
- **`replace`** = two slots (`name.0`/`name.1`). Each has a header (generation, length, CRC). The new content goes
  to the older slot and is flushed; a read takes the valid newest slot. That is atomic on reopen without rename.
- **`remove`** = truncate to 0 + a tombstone in the table. The real `removeEntry` runs between turns.
- **`free_bytes`** = `quota - usage` from the last `estimate()`, refreshed between turns. This is approximate
  (documented); `LOW_SPACE` uses a margin.
- **Blobs** (content-addressed names, created at run time) are **out of the first browser target**, because new
  names need async creation. Later they can use a fixed pool of pre-opened slots. [P]

**Durability, eviction, "clear site data".**
- `flush()` behaves like fsync, so "stored before any reply" holds for the tab's own crash.
- Eviction under storage pressure and the user's "clear site data" delete OPFS regardless.
- `persist()` cannot be relied on: it was denied here, and it exists only in the window.
- **Decision [P]:** the browser log is a **copy that counts once the server has it** (architecture §8.1).
  - A browser system is never the only holder of a fact.
  - `persisted()` is shown in the UI.
  - A browser build that must work standalone is out of scope until the owner rules otherwise.

### 6.4 The browser display path: one path (m9)

There is **one path, the same as native.**
1. The display list is wasm state, folded from `ui.prims` deltas into fixed slots.
2. After each turn, JS reads the dirty slot ranges and calls `queue.writeBuffer` for exactly those bytes, plus the
   text arena ranges.
3. It runs the fixed pass encoder (bin, summarise, raster) and presents on the `OffscreenCanvas`.

- There is no readback and no GPU logic in production; `mapAsync` is used only in tests.
- If `requestAdapter()` fails, the CPU raster in wasm writes the framebuffer and JS calls `putImageData`.
- On native, the prims buffer is mapped once (two copies, for two frames in flight), and the driver copies the
  dirty slots after the fence. The command buffers stay recorded once. [P]

### 6.5 What is wasm and what is JS

| Part | Native | Browser |
|---|---|---|
| Host core, modules, view selectors, layout, hit, check, emit, display-list fold, CPU raster | C | the same C in one `c_wasm` |
| Display driver | C, linked Vulkan: upload dirty slots, bin + raster, present | **JS** (≤ 350 lines): dirty `writeBuffer`, the 3 pipelines, present |
| Storage, lock, clock, random | POSIX ports | **JS** behind `simple_port` (≤ 300 lines): OPFS sync handles, exclusive handle, `performance`/`Date`, `crypto.getRandomValues` |
| Input | X11 (phase 1) | **JS** (≤ 150 lines): DOM events → `postMessage` → `web_push` |
| Scheduler | the loop driver blocks | **JS** (≤ 150 lines): calls `web_turn` on each message, timer or `requestAnimationFrame`, then `setTimeout(wait)` |

- **No threads and no SharedArrayBuffer.** Everything runs in one Worker that owns the `OffscreenCanvas`; the main
  thread only forwards events (≤ 100 lines).
- **Comparison (unchanged).** emscripten would add libc, malloc and a C WebGPU API that native does not use; WASI
  has no browser runtime. **Freestanding clang + hand JS is the recommendation.**

### 6.6 Testing the JS drivers, and the size cap (M12)

1. **In node, with fakes** (every change, < 1 s).
   - A fake `GPUDevice`/queue records every call. Fake sync handles hold `Uint8Array`s. A fake clock is used.
   - Recorded scripts check: the exact `writeBuffer` ranges for a dirty-slot list; the pass order; the call order
     around `web_turn`; replace/remove/tombstone semantics; tab-crash recovery (truncate the fake log mid-group,
     then reopen).
2. **In headless Chromium with assertions** (every change that touches JS or WGSL, ~5–10 s).
   - The page loads the real bundle and replays one recorded input log through the real Worker, OPFS and WebGPU
     on SwiftShader. Then it asserts:
     - the OPFS `raw.log` sha256 equals the native run's;
     - the display-list digest at every `ui.presented` equals native's;
     - two runs give identical canvas pixels (determinism on one rasteriser);
     - no `uncapturederror`, error-scope error, `error`/`unhandledrejection` event, `console.error` or
       `device.lost`.
   - Fault scripts force a lost device, then a missing adapter, and the CPU path must take over as events.
   - The probe pattern exists: `probes/webgpu`, `probes/opfs`.
3. **Static checks.** `node --check`. A lint that bans `eval`, `Function`, `innerHTML`, `import()`, `fetch` outside
   the network driver, and timers outside the scheduler. No npm.
4. **The cap.** `web_bundle` fails if hand-written JS exceeds **1,200 lines in total, or 400 lines in a file**.
   - It also fails on any file not in its list.
   - The budget above is 1,050 lines. A raise is a reviewed gate-policy line, like `allow_mutable_data`.

## 7. Native Vulkan, the window, and the real GPU

### 7.1 How N2 is enforced: link the loader (M5) [F `probes/m5/`]

- **Probe.** `frame_calls.c` was built with the pinned clang-19 `--sysroot=<bullseye> -fuse-ld=lld -lvulkan`
  (pinned lld, worker libxml2).
  - `llvm-nm -u` shows `U vkEnumerateInstanceVersion`, and `NEEDED libvulkan.so.1`.
  - It ran against the host loader: `vkEnumerateInstanceVersion=0 version=1.4.341`.
- **So N2 is the existing `symbols` mechanism.** Each module's policy `allow` lists exactly its `vk*` imports:
  - the startup module: `vkCreate*`, `vkAllocate*`, `vkBind*`, recording;
  - the frame module: the six frame calls;
  - shutdown: `vkDestroy*`/`vkFree*`.
  - A `vk*` in any other module is a `denied-symbol`. `dlopen` and the `-ldl` question are gone.
- **Extension functions** (`vkGetDeviceFaultInfoEXT`, calibrated timestamps) come only from
  `vkGetDeviceProcAddr`, which only the startup module may import. It fills **one struct type per phase**: the
  frame-phase struct has only frame members, so the frame module cannot name a create function. [P]
- **Fault injection (N13).** A test binary links a testkit `c_library` that defines the frame calls. Symbols from
  objects take precedence over the shared loader at link time, so the fake wins with no production table. [P;
  measure in phase A]
- **SC CI build.** It links `libvulkansc.so` from the Khronos bundle, exposed by the gate as a test-only linkable.
  The signatures are identical. [P]
- **Gate changes:** sysroot members `libvulkan.so*` (3 lines), `vulkan` in `_SYSTEM_LIBS` and `facts_data`, and a
  canary like T117's; the Vulkan-Headers 1.4.341 tree; the bundle target. [P]

**Large structs vs `-Wframe-larger-than=512`.**
- [F] `sizeof(VkPhysicalDeviceProperties) == 824`. A local `VkPhysicalDeviceProperties2` gives
  `error: stack frame size (872) exceeds limit (512) in 'probe_properties'`.
- [P] All Vulkan structs live in **caller storage**. A `vkdrv` struct (instance, device, properties, the
  expanded create-info graphs, swapchain images) is a field of the system's one static block in the composition
  root. Only the root has `allow_mutable_data = true`, as in annas-c.
- Driver functions take `vkdrv *` and keep no static state, so the driver module needs no mutable-data allowance.

### 7.2 Window (m4 is the lead's; facts here)

- COSMIC on Wayland with Xwayland [F].
- Phase 1 is X11 via the sysroot (T117) with a **fixed-size window** (min = max size hints), so there is no
  swapchain re-creation after the seal.
- The sysroot also holds `wayland-client` and `xkbcommon` headers and libraries for a later native Wayland driver
  (new members, no download) [F]. COSMIC server-side decorations: [U].
- Owner apt packages are needed only for prototypes outside Buck2: `libvulkan-dev libx11-dev libxcb1-dev
  libwayland-dev wayland-protocols libxkbcommon-dev` (no `vulkan-validationlayers`: the layers come from the
  Khronos bundle).

### 7.3 Real-GPU probes (unchanged from revision 1, logs in `probes/gpu/`)

- **`vulkaninfo` on RADV** (read-only): RX 6700 XT, Mesa 26.2.4, API 1.4.354.
  - Present: robustBufferAccess(2), pipelineRobustness, 64-bit timestamps (10 ns), `VK_KHR_pipeline_binary`,
    `VK_EXT_device_fault`.
  - Present modes: Wayland FIFO/MAILBOX; Xwayland adds IMMEDIATE/FIFO_RELAXED.
  - lavapipe lacks pipeline_binary and device_fault, so both are optional.
- **`hello_sc` on radeon, once**, through the SC emulation with a 2 s fence timeout: PASS, 0 validation errors,
  0 faults, run 0.096 s.
  - The image sha256 `7196c563…ca57` is identical to lavapipe's.
- No further GPU run was made in revision 2.

## 8. CI matrix

| Job | When | Where | Fails on | Time |
|---|---|---|---|---|
| C build + tests, release/san/fuzz (existing) | every change | RE | gate rules | unchanged |
| Shader gates: naga, spirv-val, lint (`ReadZeroSkipWrite`) for shipped and test WGSL | every change, cached | RE | any error, any capability but `Shader` | < 1 s [F] |
| Pipeline table → JSON → pcconvk | every change | RE | pcconvk error, UUID mismatch | < 1 s [F] |
| Native on lavapipe, linked loader: VVL sync + GPU-AV; C = GPU for layout/emit/bin/check/hit (test WGSL); dirty-slot upload ≡ full upload | every change | lavapipe (local until the worker image has Mesa) | any validation message, any byte diff | ~15–30 s [U] |
| SC emulation on lavapipe: SC VVL, reservations, faults | every change | same | any message | ~1–3 s [F] |
| CPU raster goldens | every change | RE | pixel hash | seconds [U] |
| wasm: build, export **and import** table check, node replay ≡ native | every change | RE (node fetched) | table or byte diff | < 1 s per module [F] |
| JS in node with fakes (§6.6.1) | every change | RE | any assertion | < 1 s [U] |
| Headless Chromium: WGSL compile + 3 shipped pipelines; full replay (§6.6.2) | JS or WGSL change | local, `bwrap`, no `/dev/dri` | digest diff, any GPU or JS error | ~5–10 s [F 1.0–1.2 s compile only] |
| Width sweep + 1,000-scene fuzz on test WGSL | nightly | lavapipe | mismatch | ~1 min [F] |
| json_gen diff, bundle rebuild-and-diff, uncached toolchain verify | nightly | RE | diff | ~10 min [U] |
| Real GPU: self-test, per-pass timestamps, present smoke | **per run, with the owner's go** (D7) | this desktop | hash, fault, perf > 20% | < 30 s [U] |

### Diagram (b): the CI matrix

```mermaid
flowchart TB
    change([change]) --> every
    subgraph every[Every change]
      c[C build + tests<br/>release / san / fuzz]
      sh[WGSL gates<br/>naga · spirv-val · lint<br/>ReadZeroSkipWrite]
      pt[pipeline table → JSON → pcconvk]
      vk[lavapipe, linked loader<br/>VVL sync + GPU-AV<br/>C = GPU on test WGSL]
      sc[SC emulation on lavapipe]
      cpu[CPU raster goldens]
      wasm[c_wasm: exports + imports table<br/>node replay ≡ native]
      jsn[JS drivers in node<br/>fakes, recorded scripts]
      web[headless Chromium, no /dev/dri<br/>real OPFS + WebGPU replay<br/>digests ≡ native, no errors]
    end
    sh --> pt --> sc
    sh --> vk
    sh --> web
    c --> wasm --> web
    c --> cpu
    jsn --> web
    every --> nightly
    subgraph nightly[Nightly]
      sweep[width sweep + fuzz, test WGSL]
      jg[json_gen diff]
      rb[Khronos bundle rebuild-and-diff<br/>uncached toolchain verify]
    end
    nightly -. owner go per run .-> gpu
    subgraph gpu[Real GPU]
      st[self-test vs golden hashes]
      perf[per-pass timestamps]
      pr[present smoke, fixed-size X11]
    end
```

## 9. Diagram (a): the build graph

```mermaid
flowchart LR
    subgraph src[Sources]
      csrc[C: host core, modules,<br/>lib/ui view·layout·hit·check·emit,<br/>display-list fold, CPU raster]
      ship[WGSL shipped<br/>common + bin + raster]
      testw[WGSL test-only<br/>layout · emit · hit · check]
      table[pipeline rows C]
      ttf[TTF Latin+Cyrillic]
      js[JS drivers ≤ 1,200 lines]
    end
    subgraph tools[Pinned toolchains]
      llvm[LLVM 19.1.7 + sysroot<br/>+ libvulkan link stub]
      naga[naga 31.0.1<br/>cargo offline]
      kb[Khronos bundle<br/>headers·loader·VVL·SC·pcconvk·spirv-val·json_gen]
      node[node 22]
      cft[Chrome for Testing 153]
    end
    ship --> naga
    testw --> naga
    naga -->|ReadZeroSkipWrite + spirv-val + lint| spv[SPIR-V]
    ttf -->|gen_font| atlas[atlas.bin]
    table --> pj[pipejson<br/>pipetab_expand → JSON]
    spv --> pcc[pcconvk]
    pj --> pcc --> cache[pipeline cache]
    spv -->|c_embed| e1[C arrays]
    cache -->|c_embed| e2[cache array]
    atlas -->|c_embed| e3[atlas array]
    csrc --> llvm
    e1 --> llvm
    e2 --> llvm
    e3 --> llvm
    llvm --> native[native binary<br/>-lvulkan, X11, CPU raster]
    csrc -->|c_wasm, pinned lld| wasmmod[app.wasm<br/>imports = simple_port only]
    wasmmod --> bundle[web bundle<br/>wasm · js · bin.wgsl · raster.wgsl · atlas · manifest]
    js --> bundle
    ship -->|assembled, as is| bundle
    atlas --> bundle
    native --> rn[reports: lavapipe · SC · goldens · C = GPU]
    kb --> rn
    bundle --> rw[reports: node fakes · node replay · Chromium replay]
    node --> rw
    cft --> rw
```

## 10. Order of work and owners [P]

1. **Gate:**
   - `mbedtls:sha256`;
   - `vulkan` in `system_libs` with sysroot members;
   - `--expect-import`;
   - `toolchains//:naga`, then `toolchains//:vk_bundle` (phase-1 tarball);
   - then `c_shader`, `c_pipelines`, `web_bundle`, each with a rigor-c twin. These need the gate pin moved (lead).
2. **Simple lead:** `evcat` dep switch; `evinbox` narrowing. Then a phase-A `c_wasm` probe of evhost + the loop
   with a stub web root.
3. **UI lane:**
   - `lib/ui/pipetab` and its JSON, checked against `vksc/hello/pipelines/*.json`;
   - the emit module and the display-list fold;
   - the linked-loader renderer with per-phase tables and the fake-loader test;
   - the web root, then the JS drivers with both test layers.
4. **Owner go, per run:** the naga `hello_sc` on radeon, then the renderer self-test.

## 11. Probe files

| Path | What |
|---|---|
| `probes/wasm/` (`build.sh`, `link_pinned.sh`, `src/`, `shim/`, `rt/`, `gen_events.py`, `run_node.mjs`, `imports/`) | native vs wasm32; pinned lld; declared imports |
| `probes/m6/compile.sh`, `out/rt_errors.txt`, `out/errors.txt`, `stub/` | what blocks `lib/rt` + mbedTLS freestanding |
| `probes/opfs/` (`run.sh`, `worker.js`, `page.html`, `probe.mjs`, `result.json`) | OPFS sync handles in a Worker |
| `probes/m5/frame_calls.c`, `big_struct.c` | linked loader, frame-size limit |
| `probes/webgpu/` | WGSL in Chromium WebGPU, no GPU |
| `probes/naga/` (`rzsw_*.spv`, lock file) | SPIR-V reproducibility, `ReadZeroSkipWrite` |
| `probes/gpu/` (`vulkaninfo_*`, `hello_*.log`, `run_hello.sh`) | real GPU and lavapipe |
