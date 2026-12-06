# Simple UI: the build-system plan

*2026-12-06. Planning analysis for the approved direction in `../REPORT.md`: C on plain Vulkan 1.2 under Vulkan SC
rules, WGSL source compiled offline, a CPU rasteriser fallback, layout/hit/check as pure C modules, and the Vulkan SC
emulation stack in CI. New owner requirements: a **wasm build for the browser (WebGPU)**, and the real AMD GPU may be
used carefully.*

**Tags.** **[F]** fact, with the command, log or file:line that shows it. **[P]** proposal. **[U]** not verified.
Every probe is under `probes/` and can be re-run. Nothing was written in `/data/simple-wt/W5` (sources were read and
copied at commit `838159d6`), and no Buck2 command was run.

## 1. Short answer

1. **Keep the gate's toolchain model and add to it.** Simple already builds every C file with a pinned LLVM 19.1.7
   and a pinned glibc sysroot, on the RE farm, through gate-owned macros. It also already has a freestanding
   **wasm32 toolchain** (`c_wasm`). The UI adds tools in the same style: each one is fetched by sha256 or built
   by a Buck2 action from pinned inputs. The new build steps are gate-owned macros: `c_shader`, `c_pipelines`
   and `web_bundle`. Product `BUCK` files stay literal-only. [P]
2. **naga is built from source by Buck2**, offline. The inputs are a pinned Rust 1.99.1 (three tarballs with
   sha256 from the Rust channel manifest) and the 67 crates of naga-cli 31.0.1's `Cargo.lock`, each fetched by its
   lock checksum. Simple's own code stays Rust-free. [P]
3. **One C pipeline table** drives the runtime create-info structs. The build serialises those same structs into
   the pcconvk JSON, through the same C code, so the C and the JSON cannot drift. [P]
4. **Wasm recommendation: freestanding clang wasm32 (the existing `c_wasm`) plus small hand-written JS drivers.**
   No emscripten, no WASI, no threads, no SharedArrayBuffer. Probes:
   - The real `counts.counter` module plus its catalog closure compiles freestanding with the pinned clang-19
     and the sealed flags. The module is 7,266 bytes with **zero imports**.
   - Under node 22 it gives **byte-identical output** to the native build on a 14-event stream: sha256
     `28bc254c…a3ac` for both.
   - Headless Chromium compiles all 6 assembled WGSL files and creates all 9 pipelines through WebGPU on
     SwiftShader, inside a namespace with no `/dev/dri`, with 0 errors, also at the default limit of 8 storage
     buffers per stage. [F]
5. **Real GPU, once, read-only or tiny:**
   - `vulkaninfo` on RADV: Mesa 26.2.4, device API 1.4.354. `robustBufferAccess`, `robustness2`,
     `pipelineRobustness`, `VK_KHR_pipeline_binary`, `VK_EXT_device_fault` and 64-bit timestamps are all
     present. Present modes: FIFO and MAILBOX on Wayland; also IMMEDIATE and FIFO_RELAXED on XCB.
   - `hello_sc` passed on radeon through the SC emulation with 0 validation errors. Its image is
     **byte-identical** to lavapipe's. Run time 0.096 s. The desktop was unaffected. [F]
6. **Packages:** none are needed for the hermetic plan, because the sysroot already carries libX11/libxcb (T117)
   and every other tool is fetched. For quick local prototypes outside Buck2, the owner would `apt install` the
   list in §8.4. [F/P]

## 2. What Simple has today (facts that constrain the plan)

| Fact | Source |
|---|---|
| Buck2 client pinned by sha256 `400f5fde…fa94`; prelude bundled in that binary | `gate/docs/toolchain.md:11-12`, `gate/tools/buck2.version` |
| LLVM 19.1.7 official release tarball (1,653,440,720 B, sha256 `4a5ec539…f679`), only listed members unpacked on RE by `fetched_tree` | `gate/toolchains/BUCK:66-108`, `fetch.bzl` |
| Sysroot: Chromium Debian bullseye amd64 (glibc 2.31), incl. **X11 headers + libX11/libxcb/libXau/libXdmcp** (T117, opt-in `system_libs = ["X11"]`) | `gate/toolchains/BUCK:110-206`, `gate/docs/product-checks.md:117-128` |
| Every `toolchains/*` tree has a manifest of every file's sha256; `--uncached` grades re-verify it on a worker | `gate/docs/toolchain.md:17-50` |
| Modes = target platforms: `linux_{release,san,cov,fuzz}`; sealed `-std=c17 -Wall … -Werror -Wframe-larger-than=512` | `gate/toolchains/BUCK:20-44`, `toolchain.md:52-80` |
| **wasm32 exists**: `toolchains//:wasm32_release`, `wasm_cc` = `clang-19 --target=wasm32-unknown-unknown -nostdinc -ffreestanding -nostdlib`, gate `<string.h>` with 9 functions + `fsl.c`, `lld -flavor wasm`, fixed memory, explicit exports | `gate/toolchains/BUCK:46-63,266-306`, `gate/rules/wasm.bzl`, `toolchain.md:82-161` |
| Product `BUCK` files may only call `c_library c_binary c_test c_fuzz c_catalog c_embed c_wasm`, literal arguments only | `gate/gate/rigor_lib/buckfiles.py:24`, `product-checks.md:240-250` |
| Generators are gate-owned, one action, output a pure function of inputs (`c_catalog`: po→C, `c_embed`: bin→C) | `gate/rules/catalog.bzl:1-5`, `gate/rules/embed.bzl:1-5` |
| Third-party C is gate-owned, sha256-pinned, exact file list, own flags (mbedTLS, LVGL) | `gate/docs/third-party.md:1-40` |
| Tools on RE dynamically load the **worker image's** glibc/libstdc++/libxml2 | `toolchain.md:166` |
| No Rust anywhere in Simple: no `Cargo.toml` or `*.rs` in W5 | `find` over W5, empty |
| The Python gate is frozen; the gate is being ported to C (rigor-c) | owner decision, memory `gate-owner-decisions-2026-11` |

Consequence [P]: every new macro below needs a twin in the rigor-c port (`buckfiles` allow-list, facts). Plan that
work with the gate lanes, not in Simple.

## 3. Toolchains as Buck2 targets

Times are wall-clock on this host under load. Sizes are compressed download / unpacked members.

| Tool | Source and version | Licence | Pin | Build or fetch time | Size | Buck2 target and invocation | Cached |
|---|---|---|---|---|---|---|---|
| C compiler (native) | LLVM 19.1.7 release + bullseye sysroot (exists) | Apache-2.0 WITH LLVM-exception; sysroot GPL/LGPL libs (link stubs) | sha256 + manifest [F] | ~120 s `tar` once per cold cache [F `toolchain.md:22`] | 1.65 GB / ~0.9 GB | `toolchains//:cxx_linux` | action cache + verified manifest |
| C compiler (wasm32) | the same clang-19 + `lld -flavor wasm` (exists) | same | same [F] | 0 (same tree) | 0 | `toolchains//:cxx_wasm`, `c_wasm` | yes |
| naga (WGSL → SPIR-V, WGSL validation) | naga-cli **31.0.1**, crates.io (`naga` 31.0.1 sha256 `17ba9a16…f508`) | MIT OR Apache-2.0 [F crate `Cargo.toml`] | Rust 1.99.1 from channel manifest 2026-10-15: rustc `2ff05ff9…091f` (84.1 MB), cargo `53f35219…bd8a` (11.0 MB), rust-std `109b0742…d958` (31.6 MB) [F]; 67 crates by `Cargo.lock` checksum (`probes/naga/naga-cli-31.0.1.Cargo.lock`) | 22 s for `cargo install` at -j 8 [F `cache/naga-install.log`]; ~60 s with toolchain unpack [U] | binary 7.0 MB [F] | `toolchains//:naga`: `rust_tree` (fetched_tree ×3) + `crate_vendor` (one `download_file` per lock entry) + one action `cargo build --release --offline --locked`, linker = pinned clang-19 + sysroot [P] | action cache; rebuilt only when a pin changes |
| SPIRV-Tools (`spirv-val`, `spirv-dis`) | KhronosGroup `28f99f74a2a9` (2026-10-27) as in `vksc/` | Apache-2.0 | in the SC bundle (row below) [P] | 84 s of the stack build [F `vksc/README.md`] | spirv-val 2.0 MB [F] | `toolchains//:spirv-val` = member of the SC tree | yes |
| Vulkan SC stack (headers, loader, emulation ICD + `pcconvk`, SC VVL, pcutil, `vulkanscinfo`) | 13 Khronos repos at the commits in `vksc/README.md` | Apache-2.0 (+MIT, BSD-2/3, BSL-1.0) [F] | **Phase 1:** `vksc/build_stack.sh` output packed as one tarball, sha256 + manifest, served from the farm's file host. **Phase 2:** a gate `cmake_tree` rule builds it on RE from Khronos tarballs by sha256 [P] | 3–4 min from source [F] | 114 MB installed, 701 MB with sources and build [F] | `toolchains//:vksc` (fetched_tree), sub-targets `:pcconvk`, `:vksc_loader`, `:vksc_icd`, `:vksc_vvl` [P] | yes; the nightly rebuild-and-diff checks the bundle |
| Vulkan headers (native) | Vulkan-Headers `v1.4.341` (Khronos) | Apache-2.0 / MIT | `fetched_tree` of `include/vulkan`, `include/vk_video` by sha256 [P] | seconds | ~5 MB [U] | `-isystem` on the renderer's `c_library` only [P] | yes |
| Vulkan loader + VVL (sync + GPU-AV) + spirv tools for native CI | **LunarG SDK 1.4.341.0** Linux tarball (`sdk.lunarg.com/.../vulkansdk-linux-x86_64-1.4.341.0.tar.xz`, 288,016,392 B [F HEAD]) | Apache-2.0 components | sha256 + member list (loader `.so`, `libVkLayer_khronos_validation.so` + json, `spirv-val`) [P]. Trusting a vendor release is the same model as the LLVM binary | download once | 288 MB / ~60 MB members [U] | `toolchains//:vk_sdk`; tests get `VK_LAYER_PATH` + `LD_LIBRARY_PATH` to the tree [P] | yes |
| lavapipe (CPU Vulkan) for CI | Mesa 26.2.4 from the distro (this host) [F] | MIT | **not pinned** in phase 1: the test report records `driverInfo`; goldens are keyed to it. Phase 2: put `mesa-vulkan-drivers` in the digest-pinned RE worker image (`rbe.worker_image_digest`) [P] | – | – | ICD path in the test's env | – |
| Node (wasm tests, bundle checks) | node 22.23.1 [F `~/.local/bin/node --version`] | MIT | `fetched_tree` of `node-v22.x-linux-x64.tar.xz` by sha256 [P] | download | ~30 MB [U] | `toolchains//:node` | yes |
| Headless Chromium (WebGPU tests) | Chrome for Testing **153.0.8010.12** headless shell (Playwright 1.61.0 build 1243) [F] | BSD-3 + third-party | `fetched_tree` of the CfT zip by sha256 [P]; no Playwright: a 150-line CDP driver in node, or `--headless --dump-dom` with a test page [P] | download | ~110 MB [U] | `toolchains//:chrome_headless`, run inside `bwrap --dev /dev` (no `/dev/dri`) | yes |
| Font tools | `tools/gen_font.c` (stb_truetype, vendored, MIT/PD) + DejaVu Sans Mono (Bitstream Vera licence) [F `shaders/README.md`] | as stated | font file by sha256; `gen_font` as a `c_binary` exec dep [P] | < 1 s | 1,924 words atlas [F] | `c_font` step inside `c_shader` [P] | yes |

Notes:
- **Why not a vendored naga binary.** Nobody could rebuild a blob and check it. The cargo-offline action can be
  re-run uncached at any time and must give the same digest. naga links only glibc, libm and libgcc_s
  (`ldd`, [F]), so with the bullseye sysroot as linker input it runs on workers and on this host.
- **Why not `cargo` in the main build.** Simple's code never sees cargo: no Rust targets, no `Cargo.toml` in
  products. cargo is a toolchain-internal step, like `tar` in `fetched_tree`. [P]
- **The pinned LLVM's `lld` cannot run on this host.** It needs `libxml2.so.2`, and the host only has `.so.16`
  ([F] `ldd …/fuzz-trial/llvm/bin/lld`). It runs on RE workers (`toolchain.md:166`). The probes therefore link
  with the host's `wasm-ld-22`. Locally, run every link through Buck2/RE.
- **Phase-1 bundle for the SC stack.** It saves a C++/CMake rule in the gate. The C++ build needs libstdc++
  headers, which the sysroot member list does not include yet, plus pinned cmake and ninja. The bundle's manifest
  plays the role of `llvm.manifest`. A nightly job rebuilds from source and diffs the file list and ELF symbols
  (bit-exact reproducibility is not expected). [P]

## 4. Shaders: one WGSL source, two outputs

```
common.wgsl + pass.wgsl (+ font.wgsl)  --assemble (cat, fixed order)-->  <pass>.wgsl  (the exact bytes)
<pass>.wgsl --naga validate--> ok                         # gate 1
<pass>.wgsl --naga --entry-point E --shader-stage S --spirv-version 1.0
            --index-bounds-check-policy Restrict [--keep-coordinate-space for vertex]--> E.spv
E.spv --spirv-val --target-env vulkan1.2--> ok            # gate 2 (pcconvk re-validates)
E.spv --spv lint (only OpCapability Shader; no atomics/subgroup/Int64/Float64/image)--> ok   # gate 3
E.spv --c_embed--> const uint32 array                     # plain-Vulkan runtime (vkCreateShaderModule at startup)
E.spv + pipelines JSON --pcconvk--> pipeline_cache.bin --c_embed--> SC build
<pass>.wgsl --(as is)--> web bundle                       # WebGPU: Tint compiles at startup
<pass>.wgsl --headless Chromium createShaderModule + create*PipelineAsync--> ok   # gate 4 (Tint)
```

- **Facts.** naga emits WGSL → SPIR-V in 0.011 s, and the output is byte-identical to the existing
  `shaders/out/spv/layout_nodes.spv`, so the step is reproducible. `spirv-val --target-env vulkan1.2` passes.
  WGSL → WGSL takes 0.009–0.012 s but changes the text (layout: 23,873 → 32,979 B). **So the browser gets the
  assembled source, not naga's re-emission:** that is the text both naga and Tint validated (`probes/naga/`,
  `probes/webgpu/result*.json`).
- **Bounds.** Vulkan gets naga's `Restrict` policy compiled into the SPIR-V, plus `robustBufferAccess`. WebGPU
  gets the browser's own robustness transform. In both, an out-of-range index can never reach memory. [F/P]
- **`c_shader(name, wgsl = [...], entries = {"layout_nodes": "compute", ...})`** [P]: a gate macro. One action
  per entry point runs naga, spirv-val and the lint, and the result is a `c_library` with one symbol per entry. A
  second output is the assembled `<name>.wgsl` for `web_bundle`, so both targets consume the same assembled file.
  The lint is the stdlib `tools/spv_caps.py` logic, ported to C with the gate.
- **Fonts** [P]: today `font.wgsl` is a generated WGSL `const` array of 1,924 words. Generate the atlas **once**
  as a binary instead, feed it to `c_embed` (for the C CPU rasteriser and the Vulkan upload) and to the web bundle
  (for the WebGPU upload), and make it a storage buffer in WGSL. Then the CPU twin, Vulkan and WebGPU read the
  same bytes, and no generated WGSL can drift from the C copy.

## 5. One table → C create-infos and pipeline JSON

**The problem** (`vksc/README.md`, "offline pipeline workflow" step 4) [F]: SC needs every pipeline twice. The C
create-info is what the runtime passes. The JSON is what `pcconvk` packs, and what the SC driver matches by UUID.
Nothing checks that the two agree.

**Design** [P]. The source of truth is a C table, and the JSON is serialised from the very structs the runtime
uses:

```c
typedef struct {
    uint16_t id;                 /* enum ui_pipeline */
    uint8_t kind;                /* compute | graphics */
    uint8_t blend;               /* none | premultiplied */
    uint32_t bindings;           /* bit n = binding n used (all storage, 0 = uniform Frame) */
    const char *entries[2];      /* compute: [0]; graphics: vertex, fragment */
    const uint32_t *spirv[2];    /* c_shader symbols */
    uint32_t spirv_words[2];
} ui_pipe_row;
extern const ui_pipe_row ui_pipe_rows[UI_PIPELINES];      /* 9 rows, the only hand-written part */
```

1. **`lib/ui/pipetab`**, a pure C module with caller storage. `pipetab_expand(row, storage)` fills the complete
   `Vk*CreateInfo` graph for one row: descriptor-set layout, pipeline layout, render pass, and either
   `VkComputePipelineCreateInfo` or `VkGraphicsPipelineCreateInfo` with fixed state. Under `#ifdef` it adds the SC
   `VkPipelineOfflineCreateInfo`. The renderer calls it at startup.
2. **`pipetab_json(expanded, out, capacity)`**, in the same module, walks the *expanded* structs and writes the
   pcconvk JSON (`vksc_pipeline_schema.json`) with deterministic key order.
   - The UUID is the first 16 bytes of the SHA-256 of the canonical JSON with the UUID field zeroed, plus the SPIR-V
     bytes. Both C and JSON take it from the same expansion.
   - A changed shader or state gives a new UUID, so the cache and the binary can never silently disagree.
3. **`c_pipelines(name, table = ":rows", shaders = ":ui_shaders")`**, a gate macro, wires the rest:
   - It builds a tiny `c_binary` (`pipejson`: table + pipetab + a `main` that writes one JSON per row) for the exec
     platform and runs it.
   - `pcconvk --path <json+spv dir> --out cache.bin` makes the cache, and `c_embed` turns it into a C array.
   - Outputs: `:name` (the C library with the table and the embedded cache), `:name[json]` (for review),
     `:name[cache]`.
4. **The cross-check in CI.** The plain-Vulkan build runs once under Khronos `VK_LAYER_KHRONOS_json_gen` (from
   VulkanSC-pcutil; not built yet: it needs non-SC Vulkan-Headers/Loader, which the LunarG tree provides). The job
   diffs that JSON against `:name[json]`. This tests the serialiser itself, not just its consistency.
5. **The startup check at run time.** For each row the SC build reads `pipelineMemorySize` from the embedded cache
   header and asserts that the UUID matches. `hello_sc` already parses the header this way.

Why a C serialiser rather than a Python generator that emits both C and JSON: the gate is moving to C, and the
JSON must describe exactly the bytes the runtime passes, not a parallel rendering of the same table. A bug in
`pipetab_expand` then shows up in both outputs, and the SC validation layer catches it against the cache.

## 6. Wasm and the browser

### 6.1 Probe: a real pure module, native vs wasm32 (`probes/wasm/`) [F]

- **Sources.** `systems/demo_tally/counts/counter` (4 `.c` files) plus its closure: `lib/rt/evcontract`,
  `lib/rt/evdecl`, the 5 `lib/mod/*/catalog` modules and `counts/catalog`. 12 C files, copied unchanged from W5 at
  `838159d6`, plus a 94-line probe shim (`shim/probe_step.c`). The shim plays the host: it finds the handler by
  kind, gives it a view of `counts.totals`, collects `ev_reserve`/`ev_commit` output, and folds the emitted events
  into the state.
- **Compilers.**
  - Native: `clang-19` (the pinned 19.1.7 release, a copy at `/data/cache/fuzz-trial/llvm`) with the sealed flags
    and `-O2 -ftrivial-auto-var-init=zero -fstrict-flex-arrays=3`.
  - Wasm: the same clang with `--target=wasm32-unknown-unknown -nostdinc -ffreestanding -nostdlib`, the gate's
    `string.h` and `fsl.c`, and the same flags. The link is `wasm-ld-22 --no-entry`, fixed 2 MiB memory, 6 exports.
- **Build.** Native 0.31 s, wasm 0.35 s. Every `_Static_assert` on event layouts held on wasm32, with no warning
  under `-Werror`. `probe.wasm` is **7,266 bytes**, with imports `[]` and exports `memory` plus the 6 functions.
- **Input.** `gen_events.py` writes 14 events (848 bytes): 10 `counts.add` with valid, unknown (0, 65), full,
  limit (−5000) and `INT32_MAX` amounts and a `time_us = INT64_MIN`, 2 `ask_add`, and 2 `ask_show`.
- **Run.** Native: `out/native/probe events.bin`. Wasm: `node run_node.mjs` (node 22.23.1), 3.5 ms including
  instantiation.
- **Result.** Both outputs are 1,392 bytes (14 emitted events plus the 520-byte state), sha256
  `28bc254c1328b52b48dd6461547e23247261cd16805908c111a8a23102c6a3ac` for both. `cmp` reports them equal. The
  decoded stream is in `out/decoded.txt`: 5 added, 5 refused, 4 answered, `changes=6`.
- **Caveat.** The shim's `ev_view`/`ev_out` hold pointers, which are 4 bytes on wasm32. That is fine because they
  never cross the boundary. Only event bytes cross, and those use fixed-width fields with asserted offsets.

### 6.2 Probe: the WGSL library in a browser's WebGPU, no GPU (`probes/webgpu/`) [F]

- **Setup.**
  - `run.sh` starts Chrome for Testing 153.0.8010.12 headless shell inside `bwrap --dev-bind / / --dev /dev`.
    `/dev` is fresh, and `ls /dev/dri` fails inside it, so no GPU node exists.
  - It also sets `VK_DRIVER_FILES=lvp_icd.json` and the flags
    `--enable-unsafe-webgpu --use-webgpu-adapter=swiftshader --use-vulkan=swiftshader`.
  - The page must be a `file://` page: on `about:blank`, `navigator.gpu` was absent (not a secure context).
- **Adapter.** `vendor google, architecture swiftshader, isFallbackAdapter true`.
- **Shader modules.** All 6 assembled WGSL files compile with 0 compilation messages, in 5–12 ms each.
- **Pipelines.** All 9 (8 compute and 1 render, `layout: 'auto'`, `rgba8unorm`) are created, in 8–545 ms each.
  That holds with the adapter's maximum of 10 storage buffers per stage and with the WebGPU default of **8**
  (`DEFAULT_LIMITS=1`, `result_default_limits.json`). The whole run takes 1.0–1.2 s.
- **Meaning.** naga (wgpu's validator) and Tint (Chrome's) both accept the library unchanged, so one source serves
  both targets.

### 6.3 Which parts are wasm and which are JS [P]

| Part | Native | Browser |
|---|---|---|
| Host core (event log fold, step loop, replay), all pure modules, UI selectors (node table), layout, hit, focus, check, display list | C | **the same C, as one `c_wasm`** |
| CPU fixed-point rasteriser (golden, fallback) | C | same C in wasm, the fallback when `requestAdapter()` is null |
| Renderer driver | C on Vulkan (+SC seam) | **JS** (~500 lines [U]): one device; 18 buffers and 9 pipelines at startup; per frame it uploads the node table, text and inputs from wasm memory, encodes the passes and reads results back with `mapAsync`; device loss is an event |
| Input | X11/Wayland/evdev driver | **JS**: DOM pointer/key events → input batch events written into wasm memory |
| Storage | raw event file | **JS**: OPFS `FileSystemSyncAccessHandle` (worker only), append-only file, same bytes as native |
| Clock | `clock_gettime` driver | **JS**: `performance.timeOrigin + performance.now()`, stamped into events (time is an event) |
| Network | io adapters | **JS**: `fetch`/WebSocket adapters behind the same event contracts |

- **Threads.** The wasm, OPFS and WebGPU all run in **one dedicated Worker**. The canvas is moved there with
  `transferControlToOffscreen()`, and the main thread only forwards DOM events with `postMessage`.
- **No SharedArrayBuffer.** So no COOP/COEP headers, and no wasm threads, which the gate forbids anyway (`toolchain.md:122`).
- **Calls.** The C never calls JS (zero imports, as in the probe). JS calls the exports with batches, which keeps
  replay exact.
- **`web_bundle(name, wasm, js, shaders, assets)`**, a gate macro, writes `index.html`, `app.wasm`, `drivers/*.js`,
  `shaders/<pass>.wgsl`, `font.bin` and a `manifest.json` with every file's sha256 and the WGSL/SPIR-V hashes, for
  the catalog. JS is checked with `node --check` plus a lint for a banned-API list (`eval`, `Function`, `innerHTML`).
  There is no npm step. [P]

### 6.4 Toolchain comparison

| | **Freestanding clang wasm32 + hand JS** | emscripten + emdawnwebgpu (`webgpu.h`) | wasi-sdk (WASI) |
|---|---|---|---|
| In Simple today | **yes**: `c_wasm`, pinned LLVM, proven on a real module above [F] | no; emsdk not installed [F] | no [F] |
| Extra download | none | emsdk (its own LLVM, binaryen, node, Python): about 1 GB [U] | wasi-sdk ~100 MB [U] |
| libc / malloc | none (gate rule: 9 string functions) | musl + dlmalloc, against S2 "no allocation" | wasi-libc |
| Output size | 7 KB for the counter probe [F] | glue JS tens to hundreds of KB plus libc [U] | small, but needs a WASI shim in the browser |
| WebGPU access | JS driver, from the same WGSL | C calls `webgpu.h`: a third renderer API next to Vulkan and SC, not shared with native | none (needs JS anyway) |
| Determinism and replay | exports only, no imports: every input is explicit | async glue, Asyncify or JSPI for `mapAsync` | imports for clock and random are ambient |
| Pinning | already sha256 + manifest | emsdk pins by version; much more to verify | sha256 tarball |

**Recommendation: freestanding clang wasm32 + hand JS drivers.** WASI is useful only to run modules under wasmtime,
and node already runs them with no runtime. emscripten would bring libc, an allocator and a C WebGPU API that
native does not use.

## 7. Real GPU and the window (probes/gpu/)

### 7.1 `vulkaninfo` (read-only) [F `vulkaninfo_radeon_{summary,full}.txt`, `vulkaninfo_lvp_full.txt`]

`VK_DRIVER_FILES=radeon_icd.json vulkaninfo --summary` ran in 0.058 s with exit 0:
`AMD Radeon RX 6700 XT (RADV NAVI22)`, `driverInfo Mesa 26.2.4-1ubuntu1~26.04.1`, `apiVersion 1.4.354`,
`conformanceVersion 1.4.5.3`, instance 1.4.341, VRAM heap 11.98 GiB, one graphics+compute queue and 4 compute
queues.

| Feature (discipline it serves) | RADV RX 6700 XT | lavapipe (CI) |
|---|---|---|
| `robustBufferAccess` (OOB never hits memory) | true | true |
| `robustBufferAccess2` / `robustImageAccess2` / `nullDescriptor` (`VK_KHR_robustness2`) | true / true / true | ext present |
| `pipelineRobustness` (`VK_EXT_pipeline_robustness`) | true | ext present |
| timestamps (`timestampComputeAndGraphics`, period, bits) | true, 10 ns, 64 bits on gfx and compute queues | true |
| calibrated timestamps (`VK_KHR_calibrated_timestamps`) | yes | – |
| pipeline cache, `pipelineCacheUUID` | `af8e72e8-70b8-04ee-d300-4620025917c1` | yes |
| `VK_KHR_pipeline_binary` (`pipelineBinaries`) | true; `PrecompiledInternalCache` false | **absent** |
| `VK_EXT_device_fault` (`deviceFault`) | true; `deviceFaultVendorBinary` false | **absent** |
| `VK_EXT_memory_budget`, `VK_EXT_device_memory_report`, `VK_EXT_device_address_binding_report` | yes | – |
| `VK_KHR_display`, `VK_EXT_acquire_drm_display` (instance) | yes (the compositor owns DRM master, so direct display only from a VT) [U] | – |
| present modes, Wayland surface | MAILBOX, FIFO | – |
| present modes, XCB/Xlib (Xwayland) | IMMEDIATE, MAILBOX, FIFO, FIFO_RELAXED | – |
| `VK_KHR_present_wait` / `present_id` (frame pacing as events), `VK_EXT_swapchain_maintenance1` | yes | – |

Consequences [P]:
- `VK_EXT_device_fault` and `VK_KHR_pipeline_binary` are **optional** in the renderer, because CI's lavapipe
  lacks both. With `deviceFault` the device-lost event carries the fault report. Pipeline binaries are a later
  startup-time optimisation behind the same table.
- Robustness is required on every target: `robustBufferAccess` everywhere, plus `robustness2` where present.

### 7.2 `hello_sc` on radeon through the SC emulation [F `hello_lvp.log`, `hello_lvp_naga.log`, `hello_radeon.log`]

- **The copy.** `probes/gpu/hello_sc_probe.c` is `vksc/hello/hello_sc.c` with two changes: the expected device
  name comes from `HELLO_EXPECT_DEVICE` (default `llvmpipe`), and the fence wait is 2 s instead of `UINT64_MAX`, so
  it can never wait forever on a GPU.
- **On lavapipe first.** It passed with GLSL and with naga WGSL, 0 validation errors each.
- **On radeon, once.** The command was `DRIVER=radeon ./run_hello.sh`, which sets
  `VKSC_EMU_VK_DRIVER_FILES=VKSC_EMU_VK_ICD_FILENAMES=radeon_icd.json` and runs under `timeout 20`:

```
physical device: AMD Radeon RX 6700 XT (RADV NAVI22) (driver api 1.0.22)
pipeline pool entry sizes from cache: compute=880 graphics=2156
compute: 4096/4096 words match, data[0..3] = a5a5a5a5 3b92dc14 99cb56c7 7f03c8b6
graphics: pixel(0,0)=0,0,64 center=128,128,64
vkGetFaultData: result=0 faults=0 unrecorded=0
validation errors: 0
PASS
timing: shaders 0.27s, pipeline cache 0.01s, C compile 0.14s, run 0.096s
7196c56393e1080f51de0416620cb821985b9f38ef7c34babf69d38cc098ca57  build-radeon/hello_sc.ppm
```

- **Comparison.** The PPM sha256 is identical on lavapipe (GLSL and naga) and on radeon. This 256×256 gradient
  triangle happens to be exact everywhere; the UI raster is not expected to be (`../REPORT.md`).
- **Timing.** lavapipe run 0.051–0.140 s, radeon 0.096 s. Both are dominated by instance and device creation.
- **Not run on radeon.** The naga variant, the shaders demo host and anything open-ended. The naga variant is
  lavapipe-validated and ready if the owner wants one more run.

### 7.3 Which window path works here [F]

- **Session.** `XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP=COSMIC` (cosmic-comp 1.12), `WAYLAND_DISPLAY=wayland-1`,
  `DISPLAY=:0` (Xwayland 24.1.10 installed). RADV offers surfaces on both.
- **Runtime libraries are installed:** `libwayland-client0 1.24.0`, `libxcb1 1.17.0`, `libxkbcommon0 1.13.1`,
  `libdecor-0-0 0.2.5`, `libsdl2-2.0-0 2.32.10`, `libvulkan1 1.4.341`.
- **No dev headers:** `pkg-config` finds none of `wayland-client`, `wayland-protocols`, `wayland-scanner`, `xcb`,
  `x11`, `xkbcommon`, `libdecor-0`, `sdl2`, `sdl3`, `glfw3`, `vulkan`, `libdrm`, `gbm` or `egl`.
  `/usr/include/{wayland-client.h, xcb/xcb.h, X11/Xlib.h, vulkan/vulkan.h}` are missing.
- **The hermetic path works without apt.** The gate's sysroot already holds `X11/Xlib.h`, `X11/XKBlib.h` and
  libX11/libxcb (T117). So **phase 1 = an X11 window on Xwayland with `VK_KHR_xlib_surface`**, linked with
  `system_libs = ["X11"]`, with Vulkan headers from the fetched tree. [P]
- **Native Wayland later** [P]: `xdg-shell` + `xdg-decoration` client code generated once by `wayland-scanner`, and
  `libwayland-client` either `dlopen`ed or added to the sysroot members. COSMIC's support for server-side
  decorations decides whether libdecor is needed [U].
- **Loading Vulkan** [P]: the renderer gets `vkGetInstanceProcAddr` via `dlopen("libvulkan.so.1")` (or
  `libvulkansc.so.1` for SC) into a static function table. No link-time loader dependency, and the same seam serves
  SC, plain Vulkan and tests.

### 7.4 Packages the owner would install (only for local prototypes outside Buck2)

`sudo apt install libvulkan-dev vulkan-validationlayers spirv-tools libx11-dev libxcb1-dev libwayland-dev
wayland-protocols libxkbcommon-dev`. The last three are only for a native Wayland prototype; `libxcb1-dev` also
enables the SC emulation's WSI and `vksccube`. **None of these is needed for the Buck2 plan.** [P]

## 8. CI matrix

Approximate times are from the probes and the existing runs. The full-graph times are estimates [U] until the
targets exist.

| Job | When | Where | What fails it | Time |
|---|---|---|---|---|
| C build + unit tests, release/san/fuzz (existing gate) | every change | RE farm | existing gate rules | unchanged |
| Shader gates: naga validate, SPIR-V, spirv-val, lint | every change (cached when WGSL is unchanged) | RE | any error, any capability other than `Shader`, any atomic | < 1 s for 10 entries [F 0.011 s each] |
| Pipeline table → JSON → pcconvk → cache | every change | RE | pcconvk error, UUID mismatch | < 1 s [F pcconvk 0.01 s] |
| Plain Vulkan on lavapipe: VVL with **sync + GPU-AV**, layout/hit/check byte-equal vs C, raster determinism | every change | worker with lavapipe (phase 1: local-only test) | **any validation message**, any byte mismatch | ~15–30 s [U; the Rust host suite was 11 s F] |
| SC emulation on lavapipe: SC VVL, exact reservations, `vkGetFaultData` | every change | same | **any validation message**, reservation overflow | ~1–3 s [F hello_sc 0.05–0.14 s run] |
| CPU rasteriser goldens (fixed-point, bit-exact) | every change | RE (pure C) | any pixel diff from the checked-in golden hash | seconds [U] |
| Wasm: `c_wasm` build, exports check, node replay byte-equal vs native per module | every change | RE (node fetched) | export mismatch, any byte diff | < 1 s per module [F 0.35 s build, 3.5 ms run] |
| WebGPU on SwiftShader (headless CfT in `bwrap`, no `/dev/dri`): Tint compile, 9 pipelines, then the logic passes byte-equal vs C | every change touching WGSL or JS drivers | local worker | any compile message, any byte diff | ~2–5 s [F 1.0–1.2 s compile-only] |
| Width sweep + fuzz (201 widths, 1,000 scenes) | nightly | lavapipe | any mismatch | ~1 min [F 4.6 s fuzz + 1.4 s sweep on lavapipe] |
| json_gen cross-check, SC stack rebuild-and-diff, uncached toolchain verify | nightly | RE | diff | ~5 min [U] |
| Real GPU (RADV): startup self-test vs golden hashes, perf (timestamps per pass), present smoke on Xwayland | **on demand or nightly, with the owner's go**; fixed frame count, 2 s fence timeout, single run, never a loop | this desktop | hash mismatch, any fault, perf regression > 20% | < 30 s [U] |

### Diagram (b): the CI matrix

```mermaid
flowchart TB
    change([change pushed]) --> every
    subgraph every[Every change]
      c[C build + tests<br/>release / san / fuzz]
      sh[WGSL gates<br/>naga · spirv-val · lint]
      pt[pipeline table<br/>JSON · pcconvk · cache]
      vk[lavapipe plain Vulkan<br/>VVL sync + GPU-AV<br/>any message = fail]
      sc[SC emulation on lavapipe<br/>SC VVL · reservations]
      cpu[CPU rasteriser goldens]
      wasm[c_wasm + node replay<br/>byte-equal vs native]
      web[headless Chromium WebGPU<br/>SwiftShader, no /dev/dri]
    end
    sh --> pt --> sc
    sh --> vk
    sh --> web
    c --> wasm
    c --> cpu
    every --> nightly
    subgraph nightly[Nightly]
      sweep[width sweep + 1,000-scene fuzz]
      jg[json_gen cross-check]
      rebuild[SC stack rebuild-and-diff<br/>uncached toolchain verify]
    end
    nightly -. owner go .-> gpu
    subgraph gpu[Real GPU, on demand]
      st[startup self-test vs golden hashes]
      perf[per-pass timestamps]
      present[present smoke, Xwayland]
    end
```

## 9. Diagram (a): the build graph

```mermaid
flowchart LR
    subgraph src[Sources]
      csrc[C modules<br/>layout · hit · check · raster · host]
      wgsl[WGSL<br/>common + 6 passes]
      table[pipeline table<br/>ui_pipe_rows C]
      ttf[DejaVu Sans Mono<br/>sha256]
      js[JS drivers<br/>WebGPU · input · OPFS · clock]
    end
    subgraph tools[Pinned toolchains]
      llvm[LLVM 19.1.7 + sysroot]
      naga[naga 31.0.1<br/>cargo offline action]
      vksc[SC bundle<br/>pcconvk · SC VVL · spirv-val]
      sdk[LunarG SDK 1.4.341<br/>loader · VVL]
      node[node 22]
      cft[Chrome for Testing 153]
    end
    wgsl -->|assemble| awgsl[pass.wgsl]
    awgsl --> naga --> spv[entry.spv]
    spv -->|spirv-val + lint| spvok[checked SPIR-V]
    ttf -->|gen_font c_binary| atlas[font.bin]
    table --> pipejson[pipejson c_binary<br/>pipetab_expand → JSON]
    spvok --> pcc[pcconvk]
    pipejson --> pcc --> cache[pipeline_cache.bin]
    spvok -->|c_embed| cspv[SPIR-V arrays]
    cache -->|c_embed| ccache[cache array]
    atlas -->|c_embed| catlas[atlas array]
    csrc --> llvm
    cspv --> llvm
    ccache --> llvm
    catlas --> llvm
    table --> llvm
    llvm --> native[native binary<br/>Vulkan + SC seam + CPU raster]
    csrc -->|c_wasm| wasmmod[app.wasm]
    wasmmod --> bundle[web bundle<br/>wasm + js + pass.wgsl + font.bin + manifest]
    js --> bundle
    awgsl --> bundle
    atlas --> bundle
    native --> treports[test reports<br/>lavapipe · SC emu · goldens]
    sdk --> treports
    vksc --> treports
    bundle --> wreports[test reports<br/>node replay · WebGPU]
    node --> wreports
    cft --> wreports
```

## 10. Order of work [P]

1. **Gate:**
   - `toolchains//:naga` (rust tree, crate vendor, offline build) and `toolchains//:vksc` (phase-1 bundle with
     manifest);
   - `c_shader`, then `c_pipelines`, then `web_bundle`, each with a rigor-c `buckfiles` twin;
   - the `string.h` set stays as is.
2. **`lib/ui/pipetab`:** with its JSON serialiser and its tests, compare the JSON for `hello_sc`'s two pipelines
   with the hand-written `vksc/hello/pipelines/*.json`.
3. **Renderer driver** (C, dlopen'd Vulkan, SC seam): lavapipe and SC emulation tests that fail on any message.
4. **Wasm target:** a `c_wasm` of the host core and the UI modules, the node replay test, then the JS WebGPU driver
   and the headless test reusing `probes/webgpu`.
5. **Owner-approved real-GPU runs:** the naga `hello_sc`, then the renderer's self-test, each once, with a timeout.

## 11. Probe files

| Path | What |
|---|---|
| `probes/wasm/build.sh`, `src/` (copied W5 sources), `shim/`, `rt/` (gate `string.h`, `fsl.c`), `gen_events.py`, `run_node.mjs`, `out/` | native vs wasm32 byte-equality |
| `probes/webgpu/run.sh`, `probe.mjs`, `result.json`, `result_default_limits.json` | WGSL in Chromium WebGPU, no GPU |
| `probes/naga/` | WGSL→WGSL and SPIR-V reproducibility; naga-cli 31.0.1 `Cargo.lock` |
| `probes/gpu/vulkaninfo_*`, `hello_sc_probe.c`, `run_hello.sh`, `hello_{lvp,lvp_naga,radeon}.log`, `build-*/` | real-GPU and lavapipe probes |
