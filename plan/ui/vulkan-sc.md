# Vulkan SC as the UI base: research, 2026-12-06

Scope: whether Simple's UI should sit on Vulkan SC, and how. The owner clarified mid-task:
**no certification, commodity hardware, reliability first; remove as many classes of problems as possible
before the program first runs.** Certification and vendor HMI tools are therefore cut to one short section.

Tags: **[V: Sn]** verified against source Sn (list at the end; files I read are named there). **[U]**
unverified. **[R]** my reasoning or estimate, not a sourced fact.

## Verdict (12 sentences)

1. Write our own UI on **plain Vulkan (1.2 feature level, C, no wrapper) under a Vulkan SC discipline**; do not
   buy an SC HMI tool and do not make Vulkan SC the production API.
2. A real SC driver exists on commodity hardware only for **NVIDIA Turing/Ampere/Ada**, inside the ordinary R560+
   drivers (Linux and Windows, direct-to-display only, "primarily provided for development purposes"); AMD,
   Intel, Mali, Adreno, Raspberry Pi and Apple have none we could use [V: S10, S11].
3. The Khronos **Vulkan SC Emulation ICD** runs SC code on any Vulkan driver (lavapipe included) and enforces
   object counts and command-pool reservations, but it compiles pipelines from SPIR-V at run time, so it belongs
   in **CI, not production** [V: S12].
4. Most of what SC buys is **discipline**, which plain Vulkan can adopt and CI can check: create everything at
   startup, free nothing, fix every count, compile no shaders after startup, use no atomics, and treat device
   faults as a designed path [V: S2, S4; R].
5. Because the SC API is a subset with identical signatures, one C driver module with a small `#ifdef` seam can
   run plain on lavapipe, SC-checked on the Emulation ICD, and later on an NVIDIA SC driver [V: S3; R].
6. Our WGSL library already fits: no atomics or barriers, constant-bounded loops, fixed buffers and integer logic
   passes, which comes to **8 compute pipelines + 1 graphics pipeline, 1 descriptor set, about 18 buffers**
   [V: S24; R].
7. The biggest single lever is **recording command buffers once at startup and never again**, which makes
   synchronization validation, GPU-assisted validation and the startup self-test exhaustive rather than sampled
   [R].
8. Three classes cannot be removed before the first run: driver compiler bugs on untested inputs, GPU hangs or
   device loss, and present failures; they become designed events with a CPU-rasteriser fallback [V: S7; R].
9. Cross-vendor pixel differences remain because Vulkan allows float contraction and ULP error, and they vanish
   only if coverage is computed in integer fixed point [V: S4; R].
10. Keep **WGSL as the shader source**, translated **at build time** by naga with `ReadZeroSkipWrite` bounds
    checks, gated by `spirv-val` and an opcode lint, and hashed into the catalog [V: S17; R].
11. Keep **wgpu as the development harness and web target only**: it removes API undefined behaviour but adds a
    large runtime, internal allocation and run-time shader translation [V: S16, S24; U for size].
12. Production order: Linux x86 panels on Mesa (Intel or AMD iGPU), then Raspberry Pi 5 (v3dv, Vulkan 1.3), then
    an NVIDIA RTX box only if a real SC driver is wanted; Android tablets get plain Vulkan behind a compositor
    [V: S21; R].

---

## 1. Commodity hardware reality

| Hardware | Vulkan SC driver? | Plain Vulkan driver | Notes |
|---|---|---|---|
| NVIDIA GeForce/RTX/Quadro, Turing, Ampere, Ada (x86-64) | **Yes, conformant**, driver R560, Linux and Windows, 2024-09-11 [V: S10] | Yes | "Integrated into NVIDIA's production drivers"; "not safety-certified and is primarily provided for development purposes"; presentation via `VK_KHR_display` (direct to display) [V: S11]. Blackwell is not listed [V: S10]. A desktop PCC (pipeline cache compiler) download was not found [U] |
| NVIDIA Jetson Orin/Thor, IGX, DRIVE (Arm) | Yes, conformant (2022–2026; IGX Thor 2026-01-16) [V: S10] | Yes | The PCC ships in the `nvidia-l4t-vulkan-sc-dev` package; presentation via OpenWFD/NvSci on DRIVE and Jetson [V: S11; S15 is a search extract]. Embedded boards, not panels |
| Intel Iris Xe | Conformant via **Lynx Software Technologies**, Windows 11, 2026-08-07 [V: S10] | Yes (Mesa ANV, Intel Windows driver) | A commercial product; likely CoreAVI-based [U] |
| AMD Embedded Radeon E9171 | Conformant via CoreAVI, Windows 10, 2022 [V: S10] | Yes | Commercial, quote-only [U] |
| Arm Mali-G78AE | Conformant via CoreAVI, Debian 11, 2025-05-16 [V: S10] | — | An automotive part, not in consumer tablets [U] |
| AMD consumer Radeon, Intel Arc/UHD, Adreno, Mali (tablets), Raspberry Pi V3D, Apple | **None** on the conformance list [V: S10] | Yes: RADV/ANV; Turnip; PanVK reaches Vulkan 1.2 on Mali v10+ (Mesa 25.1); v3dv reaches Vulkan 1.3 on Pi 4/5 (Mesa 24.3); MoltenVK 1.4 (2025-08) or KosmicKrisp (Vulkan 1.4 conformant) on Apple [V: S21, S22, search extracts] | Plain-Vulkan quality on cheap Android tablets varies by vendor [U] |
| Any GPU with a Vulkan driver, including lavapipe | **Emulated** via the Khronos Emulation ICD (non-conformant, development) [V: S12, S25] | — | See §3 |

**Spec state.** Vulkan SC is still 1.0, with patch revisions 1.0.19 (2025-08-01), 1.0.20 (2025-11-10), 1.0.21
(2026-03-16) and 1.0.22 (2026-07-22, latest) [V: S1]. 1.0.21 moved the JSON tooling into **VulkanSC-pcutil**
[V: S1]. No Vulkan SC 1.1 has been announced [U: absence of evidence]. A unified Linux/Windows SC SDK 1.0.21,
maintained by RasterGrid, bundles loader, emulation stack, validation layers and pcutil [V: S14, news extract only].

**Cost.** NVIDIA desktop SC is free with the driver (NVIDIA lists SDK 1.0.15) [V: S11]; CoreAVI and Lynx are
quote-only [U]; Pi 5 and x86 mini-PCs are commodity.

**Targets that fit a POS or venue panel** [R]:

- an x86 fanless panel PC (Intel iGPU, Linux, Mesa, KMS, no compositor);
- a Raspberry Pi 5 with a DSI or HDMI touch panel;
- Android tablets, but only through a compositor, with no `VK_KHR_display` and whatever driver the vendor ships;
- an RTX desktop card, possible but over-specified.

## 2. The Vulkan SC rules that matter for a UI library

All from the SC spec sources at `sc_main` 6e80f3b (1.0.22).

- **Compatibility.** "Where the APIs overlap the only changes are to Valid Usage rules. All functions and
  structures that exist in both APIs have the same signatures" [V: S3]. Every deviation cites a goal: SCID-1
  deterministic behaviour, SCID-4 no garbage collection or fragmentation, SCID-6 defined fatal conditions, SCID-8
  less complexity [V: S3].
- **Removed** [V: S2]: `vkCreateShaderModule`/`vkDestroyShaderModule`; `vkFreeMemory`; `vkDestroyCommandPool`;
  `vkTrimCommandPool` and `RESET_RELEASE_RESOURCES`; `vkDestroySwapchainKHR` (and `oldSwapchain` must be null);
  pipeline derivatives; sparse resources. `pAllocator` must be NULL everywhere.
- **Pipelines** [V: S5, S2]:
  - Compilation is offline: SPIR-V plus a pipeline JSON go to the vendor's pipeline cache compiler (PCC).
  - The cache is passed to `vkCreateDevice` inside `VkDeviceObjectReservationCreateInfo`.
  - Pipelines are selected by identifier through `VkPipelineOfflineCreateInfo`; `pipelineCache` must not be null,
    and a miss returns `VK_ERROR_NO_PIPELINE_MATCH`.
  - Pipeline memory comes from pools reserved at device creation, sized per pipeline by the PCC.
- **Object reservation** [V: S9]:
  - Caps the live count of every object type: semaphores, fences, events, device memories, buffers, images,
    (layered) image views, buffer views, query pools, pipeline caches and layouts, render passes, graphics and
    compute pipelines, descriptor set layouts, pools and sets, samplers, framebuffers, command pools and buffers,
    swapchains.
  - Also caps totals of subpasses, attachments and layout bindings, plus mip, layer, query and immutable-sampler
    maxima.
  - The man page does not say what happens on overflow; the Emulation ICD raises a critical
    `INVALID_API_USAGE` fault [V: S12 source].
- **Command pools** [V: S2]: each needs `VkCommandPoolMemoryReservationCreateInfo`. `vkFreeCommandBuffers`
  returns no recording memory; only `vkResetCommandPool` does. `vkGetCommandPoolMemoryConsumption` reports usage.
- **Host memory.** If `deviceNoDynamicHostAllocations` is true, commands that disallow it must not return
  `VK_ERROR_OUT_OF_HOST_MEMORY` [V: S2]. This is the one driver-side guarantee plain Vulkan cannot give [R].
- **SPIR-V** [V: S4, S2]: the same capability tables, checked against what went into the PCC. `OpAtomic*` is
  forbidden unless the optional `shaderAtomicInstructions` is enabled, citing SCID-1. `vulkanMemoryModel` must be
  true. There is no rule against unbounded loops [V: absent from S2/S4].
- **Faults** [V: S6, S2]: `vkGetFaultData` (polled) or a fault callback, with levels critical, recoverable and
  warning, and types including system, physical device, command buffer full and invalid API usage. The runtime
  "will perform minimal error and state checking"; validation layers are for development.
- **`VK_KHR_object_refresh`**: optional; refreshes implementation-internal data held in memory without SEU
  (single-event upset) protection. Irrelevant for commodity panels [V: S8; R].
- **WSI**: surface, swapchain and display presentation remain. Swapchains cannot be destroyed or recreated, so the
  display mode is fixed for the device's lifetime. The Emulation ICD emulates displays in X11 or Win32 windows
  [V: S2, S11, S12; U for the full extension list].
- **Determinism** [V: S4]: SCID-1 is a design goal, not a bit-exactness guarantee. The precision rules are
  Vulkan's:
  - add, sub and mul are correctly rounded, with an implementation-defined direction unless RTE is declared;
  - contraction (FMA) is allowed unless an operation is decorated `NoContraction`;
  - denormals may flush.

  So two conformant GPUs can differ in float results.

## 3. Open tooling: what each piece is and what it checks

| Piece | What | Licence | Use for us |
|---|---|---|---|
| VulkanSC-Headers, Loader, ValidationLayers, Tools, Utility-Libraries | SC versions of the normal SDK repositories | Apache-2.0 [U per repo; the emulation and pcutil repositories were checked] | Headers for the SC build variant; SC validation in CI |
| **VulkanSC-Emulation ICD** (`vksconvk`), by Khronos and RasterGrid; latest commit 2026-12-01 | A ~6.7k-line C++ ICD that implements the SC API on top of a normal Vulkan driver loaded through the regular loader [V: S12, files counted] | Apache-2.0 [V: S12] | **CI enforcement** of SC rules on lavapipe |
| **Mock PCC** (`pcconvk`) | Validates SPIR-V before and after specialisation, then writes a device-independent cache holding only "debug information" (JSON + SPIR-V). The ICD builds real pipelines at run time [V: S12] | Apache-2.0 | Builds the cache for the emulation path |
| **VulkanSC-pcutil** | Pipeline JSON schema and parser/generator; pipeline cache reader/writer; `vkscpcinfo`; `vkscpcctool`; **`VK_LAYER_KHRONOS_json_gen`**, which captures pipeline JSON from a running *plain Vulkan* application; PCC discovery by manifest [V: S13] | Apache-2.0 [V: S13] | Generate the JSON from our plain-Vulkan build, so the two variants cannot drift |
| Vendor PCC | Real offline compilation to GPU code; one per driver (Jetson: `nvidia-l4t-vulkan-sc-dev`) [S15 extract] | Proprietary | Only when targeting a real SC driver |

**What the Emulation ICD enforces**, read in source [V: S12]:

- **Per-object-type live counts against `VkDeviceObjectReservationCreateInfo`.** A tracker macro covers each of
  the 23 object types plus subpass, attachment and binding totals. Exceeding a count, or freeing more than
  remain, raises a critical fault and a fatal log entry.
- **Command-pool reservation.** It returns `VK_ERROR_OUT_OF_DEVICE_MEMORY` when recording exceeds the reserved
  size. The cost per command comes from a generated model (for example 32 bytes), **not** the real driver's
  consumption.
- **The logical device limit** and an instance limit (Linux only); emulated displays; the `recyclePipelineMemory`
  property.

**What it does not give** [R from S12]:

- real offline compilation, because pipelines are still compiled at run time from SPIR-V;
- any guarantee about the underlying driver's own host allocations;
- real fault detection, only API-usage faults it raises itself.

**Production use?** Technically possible: Apache-2.0, any Vulkan driver. Not worth it: it is a development tool by
its own description ("test their Vulkan SC applications on systems with only Vulkan implementations"), it is
non-conformant [V: S12, S25], and it allocates on the heap internally (its shadow stack falls back to `malloc`)
[V: S12 `icd_shadow_stack.h`].

**Desktop Linux with lavapipe?** Yes. The ICD sits on top of any Vulkan implementation through the loader
[V: S12]. Running it on lavapipe specifically was not tried here [U]. The parallel checkout in
`/data/simple-ui/vksc/src` (all SC repositories) suggests someone is about to try.

**Development → production path** [R]:

1. Write the C driver against the API intersection, plus the seam.
2. CI, plain variant: lavapipe, `VK_LAYER_KHRONOS_validation` with synchronization validation and GPU-AV
   (GPU-assisted validation), and `json_gen` to emit the pipeline JSON.
3. CI, SC variant: `pcconvk` on that JSON and our SPIR-V, then the Emulation ICD on lavapipe, which enforces the
   counts.
4. Production: the plain variant on Mesa or vendor Vulkan. An optional SC variant can run on an NVIDIA RTX SC
   driver with the vendor PCC [U: PCC availability on desktop].

## 4. Defect classes: removed before the first run, detected at run time, or not removable

Key:

- **B**: removed before the first run, by construction or by a build/CI check.
- **R**: run-time detection with a designed fallback, as an event.
- **N**: not removable.

The "SC buys" column says what the Vulkan SC rule gives on commodity hardware *without* an SC driver.

| # | Defect class | Status | How (tool or rule) | SC buys without an SC driver |
|---|---|---|---|---|
| 1 | Out of memory at run time (our allocations) | **B** | Every `VkDeviceMemory` (2: device-local and host-visible) is allocated at startup and sub-allocated by a compile-time table. Host memory is static. Startup either completes or emits `gpu.unavailable` | The rule "allocate once, never free" (`vkFreeMemory` removed), plus `deviceMemoryRequestCount` enforced by the Emulation ICD in CI [V: S2, S12] |
| 2 | Allocation failure mid-frame (driver-internal) | **R** (cannot be B on plain Vulkan) | Nothing is created or recorded per frame (see #12), which leaves only submit, acquire and present. Any `VK_ERROR_OUT_OF_*` from those becomes an event, then a device restart | No. `deviceNoDynamicHostAllocations` is a driver property; plain Vulkan cannot promise it [V: S2; R] |
| 3 | Pipeline or shader compilation failure, or a stall, at run time | **B** for run time, **R** at startup | All 9 pipelines are created before the first frame and before input is accepted. Optionally `VK_KHR_pipeline_binary` or a `VkPipelineCache` speeds this up (in Mesa: RADV from 24.3, ANV and NVK from 26.0) [V: S19 extracts]. A failure is a startup event, then the CPU fallback | The rule "no shader modules after init". The SC variant makes it impossible to call `vkCreateShaderModule` [V: S2] |
| 4 | Driver shader-compiler bugs | **B** (partly) + **N** | (a) A small shader feature surface: no atomics, subgroups, derivatives in logic passes, images, BDA (buffer device address) or descriptor indexing. (b) A **startup self-test**: run a fixed full-capacity scene and compare every logic buffer byte for byte with golden hashes from the C twin, and pixels with a per-driver golden. (c) Record the driver ID and version as an event. Bugs on inputs never tested remain **N** | The SC capability gate pushes toward a small feature surface [V: S4; R] |
| 5 | Device lost / GPU hang | **R** | Fence waits with a timeout (our watchdog, below the kernel's: amdgpu `lockup_timeout` is 2–10 s depending on kernel version [V: S20 extract]). `VK_ERROR_DEVICE_LOST` becomes `gpu.lost`. On plain Vulkan: destroy and recreate the device (allowed), N retries, then the CPU rasteriser. `VK_EXT_device_fault` where available, for diagnostics [U for availability] | The fault model (levels and types) as a design template. On plain Vulkan a lost device can be recreated; in SC it cannot be destroyed [V: S6, S7] |
| 6 | Unbounded loops in shaders | **B** | Every loop is bounded by a constant (already true [V: S24]). Build lint: walk the naga IR or SPIR-V and reject any loop whose bound is not a constant. **Bounded is not fast:** `bin_tiles` is 10,240 tiles × 16,384 prims as a worst case, so the startup self-test must time a full-capacity frame against the budget and the watchdog [R] | Nothing directly; SC has no loop rule [V: S4]. WGSL calls an unbounded loop a dynamic error that may cause "device loss" [V: S16] |
| 7 | Out-of-bounds buffer access | **B** | (a) Clamps in source (every pass clamps `Frame` fields [V: S24]). (b) naga `ReadZeroSkipWrite` injected at build time [V: S17]. (c) Enable `robustBufferAccess` (a core feature; assumed required since 1.0 [U]) and `robustBufferAccess2` where present [V: S23 extract]. (d) GPU-AV in CI [V: S18]. No BDA, so no raw pointers | Robust access is the same in SC |
| 8 | Resource leaks | **B** | Nothing is created after startup and nothing destroyed until exit. Validation layers report live objects at `vkDestroyDevice` in CI | "No destroy" is the SC model, and the ICD counts live objects [V: S2, S12] |
| 9 | Swapchain or present errors (`OUT_OF_DATE`, `SUBOPTIMAL`, `SURFACE_LOST`) | **R**, made rare by design | A fixed mode: KMS `VK_KHR_display`, no compositor, no resize. Any present error becomes an event, then a swapchain rebuild (plain) or a device restart. Acquire uses a timeout | SC forbids swapchain recreation, which forces the "fixed mode" design [V: S2 wsi]; `VK_KHR_display` on Mesa [U] |
| 10 | Float precision differences across GPUs | **N** for floats; **B** if integer | Logic passes are already integer, so bit-exact [V: S24]. Pixels use `f32` SDFs and are not bit-exact [V: S24, S4, S16]. Fix: compute coverage in integer fixed point, giving bit-exact pixels on every GPU and the CPU twin. If floats stay: `NoContraction`, and tolerance golden images [R] | None: SC has the same precision rules [V: S4] |
| 11 | Nondeterministic ordering (atomics, races) | **B** | No atomics, barriers or cross-invocation writes [V: S24]. Summaries are single-invocation bounded loops. Build lint: reject `OpAtomic*`, `OpControlBarrier` and `OpGroupNonUniform*` in `spirv-dis` output | SC treats atomics as optional *for determinism* [V: S4] |
| 12 | Synchronisation hazards | **B** | One fixed pass graph; **command buffers recorded once at startup** (one per swapchain image) and resubmitted unchanged. Run synchronization validation on that fixed stream in CI: since the stream never changes, one clean run covers every frame | Command-pool reservation and "no per-frame recording" fit naturally [R] |
| 13 | Font and text failures | **B** | The font is baked at build time into a constant table (`font.wgsl`). No run-time font loading, shaping or atlas growth. Missing glyph becomes a designed glyph; text length clamps; the font licence is recorded | — |
| 14 | Layout cycles and runaway trees | **B** | Node table invariant: parent index < own index, with `MAX_DEPTH` bounds. Checked by the `check` pass and by the C gate (CBMC on the C twin) [V: S24 for depth bounds; R for the CBMC proof] | — |
| 15 | Input races | **B** | Input is an event from the log, batched per frame. `fold_events` runs in a single invocation in order [V: S24]. The GPU never reads devices | — |
| 16 | Timing and clock nondeterminism | **B** for content, **R** for presentation | Time is an event. Frame content is a pure function of state. Present timing (vsync, drops) never feeds back into state; record it as an event if it is needed [R] | SCID-3 (avoid asynchronous callbacks) as a principle [V: S3] |
| 17 | Missing feature or wrong driver on a new box | **R** at startup | A feature checklist at device creation; any miss becomes `gpu.unavailable`, then the CPU fallback. The checklist is generated from the same table as the object counts | The SC variant fails at `vkCreateDevice` on a bad reservation [V: S2] |
| 18 | Driver update changes behaviour | **R** | Pin the driver package; run the startup self-test against golden hashes every boot; a hash change becomes an event (and refuses GPU mode if the logic buffers differ) [R] | — |

## 5. The recipe: SC discipline on plain Vulkan

**API level.**

- Target the Vulkan 1.2 feature set, which is SC's base [V: S25], so the SC variant stays possible.
- Use render passes, not dynamic rendering, which arrived after 1.2 [U].
- Use binary semaphores and fences only: `timelineSemaphore` is optional in SC [V: S2 features tag].

**Required features.**

- `robustBufferAccess`, plus `robustBufferAccess2` if present.
- `vulkanMemoryModel`: SC requires it [V: S2].
- Nothing else.

**Forbidden in our code.** A lint over C sources and SPIR-V:

- atomics, subgroup operations, BDA, descriptor indexing;
- sparse resources and pipeline derivatives;
- custom allocators: `pAllocator` is always NULL, as SC requires [V: S2];
- any `vkCreate*`, `vkAllocate*` or `vkBeginCommandBuffer` after the "sealed" flag is set.

**One reservation table** (a C header, generated, also emitted as `VkDeviceObjectReservationCreateInfo` for the
SC variant):

| Object | Count [R] | Object | Count [R] |
|---|---|---|---|
| device memory | 2 | buffers | 18 |
| compute pipelines | 8 | graphics pipelines | 1 |
| pipeline layouts | 1 | descriptor set layouts / bindings | 1 / 18 |
| descriptor pools / sets | 1 / 1 | pipeline caches | 1 |
| render passes / subpasses / attachments | 1 / 1 / 1 | swapchain | 1 |
| swapchain image views / framebuffers | 3 / 3 | command pools / buffers | 1 / 3 |
| fences / semaphores | 3 / 6 | images, samplers, queries | 0 |

Capacities come from the WGSL contract: 4,096 nodes, 16,384 prims, 10,240 tiles, about 3.8 MB of buffers plus
the target [V: S24].

**Startup sequence.** Each step either succeeds or emits a named failure event.

1. Instance → physical device chosen by a fixed rule.
2. Feature checklist.
3. Device.
4. Two memory allocations, mapped persistently.
5. Buffers bound at fixed offsets.
6. Descriptor set written once.
7. Pipelines from SPIR-V embedded in the binary, with hashes checked against the catalog.
8. Display and swapchain in a fixed mode.
9. Command buffers recorded once.
10. **Self-test frame**: compare logic buffers with goldens; time the frame.
11. Seal.

**Frame loop.** Only these calls, and every `VkResult` maps to an event:

1. `vkWaitForFences(timeout)`.
2. memcpy the node table, text and inputs into mapped memory.
3. `vkAcquireNextImageKHR(timeout)`.
4. `vkQueueSubmit` of the pre-recorded buffer.
5. `vkQueuePresentKHR`.
6. Read back the UI-event and check buffers (small) after the fence.

Dispatch sizes are fixed at capacity, and passes early-out on `node_count` [R].

**Failure ladder.**

1. A recoverable result triggers a swapchain rebuild.
2. A device lost or timeout triggers a device rebuild, up to N times.
3. After that, the **CPU rasteriser**: the same node table, the integer C twin that already exists as the
   reference, presented through a KMS dumb buffer.

The UI logic (layout, hit, check) has a C twin either way, so input handling never depends on the GPU [R].

**Output check (optional).** The Qt Safe Renderer pattern, CRC over the output, is in S25. Cheap here: hash the
logic output buffers every frame and compare with the C twin on a sampled schedule. Pixel CRCs only work if
coverage is integer (#10) [R].

**Build gate for shaders** [R]:

1. naga, WGSL → SPIR-V 1.5 at most (the SC/1.2 base), with `ReadZeroSkipWrite`.
2. `spirv-val --target-env vulkan1.2`.
3. `spirv-dis` lint: the forbidden-opcode list, and a capability allowlist.
4. Hash into the catalog.
5. `pcconvk` + Emulation ICD run.

Whether naga's SPIR-V passes the SC capability rules is **unverified**. The `vksc` checkout makes it cheap to test
next. A GLSL/glslang route is the fallback; there is no need to hand-write SPIR-V [U].

## 6. WebGPU (wgpu or Dawn) as the portability layer, under the same discipline

**What it removes by construction** [V: S16, S17]:

- **API undefined behaviour.** Every call is validated, and invalid usage is an error, not UB [U for exact wgpu
  semantics].
- **Out-of-bounds access.** WGSL defines it as a dynamic error with a bounded set of outcomes (trap, load of zero
  or of any in-buffer value, dropped store). naga's policies implement this.
- **Barriers.** wgpu infers them, so most synchronisation hazards go away.
- **Portability.** Metal, DX12 and the web from one codebase.

**What it adds** [R; U for sizes]:

- **Run-time shader translation.** WGSL → SPIR-V/MSL/HLSL inside `createShaderModule` on every start, so a
  translator bug is a run-time failure. Mitigation: a startup self-test anyway.
- **A large runtime.** wgpu is Rust and Dawn is C++, each far bigger than our whole driver module. It has its own
  heap allocations, tracking and internal threads.
- **Control.** Less control over memory (no single fixed allocation), over presentation (no direct
  `VK_KHR_display`) and over device-lost handling [U].
- **Precision.** WGSL explicitly allows reassociation and fusion, so floats are no more deterministic than Vulkan
  [V: S16 §15.7.5].

**Conclusion:**

- Keep wgpu (the current host, wgpu 31 [V: S24]) as the **development harness, the reference runner on lavapipe,
  and the web target**.
- Production native uses the plain-Vulkan C driver.
- Take WebGPU's main safety gain, injected bounds checks, **offline**, through naga at build time.

## 7. Writing our own: size and risks

**Size estimate** [R]:

| Part | Lines |
|---|---|
| C Vulkan driver module (instance, device, display/swapchain, static memory table, pipelines, one-time recording, frame loop, result→event mapping, self-test) | 1,500–2,500 |
| SC seam (reservation structs, offline pipeline create, no destroys) | 200–400 |
| Integer CPU rasteriser twin, if not already covered by the existing reference | 1,000–1,500 |
| Build tooling: naga invocation, SPIR-V lint, reservation-table generator | ~500 |
| Shaders (exist today) | 1,752 WGSL [V: wc on S24] |

**Main risks:**

1. Naga SPIR-V versus SC capability rules [U].
2. Worst-case GPU time at full capacity on a weak iGPU or Pi, against the kernel watchdog [R].
3. Mesa `VK_KHR_display` coverage per driver [U].
4. Plain-Vulkan driver quality on Android tablets [U].
5. Integer coverage costs some visual quality (anti-aliasing) [R].
6. No real offline compilation on plain Vulkan: startup compiles on every boot. Pipeline binaries reduce this
   only on drivers that support them [V: S19].

## 8. Existing Vulkan SC HMI tools (short, since certification is out)

The earlier survey covers these [V: S25]. CoreAVI VkCore SC / VkCoreGL SC (Mali-G78AE, AMD E9171) and Lynx (Iris Xe)
are drivers, not UI libraries. The UI tools are proprietary model-driven generators:

- SCADE Display: OpenGL SC;
- VAPS XT, GL Studio, IData, Kanzi, CGI Studio: OpenGL ES/SC per vendor;
- Qt Safe Renderer: a CPU renderer.

No public pricing exists for any of them [U]. None was verified to target Vulkan SC directly in this pass [U]. Any
of them could be driven by an event stream only through its generated step function, so replay would mean logging
its inputs [R]. For commodity hardware without certification they add lock-in and buy nothing the recipe in §5
does not.

---

## Sources

- **S1** VulkanSC-Docs at `sc_main` 6e80f3b (2026-07-24), `ChangeLogSC.adoc`. Cloned to
  `/tmp/claude-1000/s/872968907344/scratchpad/scdocs/d` (read). https://github.com/KhronosGroup/VulkanSC-Docs
- **S2** The same repository: `appendices/vulkanscdeviations.adoc`, plus the `scremoved`, `scdeviation` and
  `scaddition` tags in `chapters/{fundamentals,devsandqueues,cmdbuffers,shaders,pipelines,memory,features,limits,VK_KHR_surface/wsi,debugging}.adoc`
  (read).
- **S3** The same repository, `chapters/introduction.adoc`: the SCID table and the compatibility statement (read).
- **S4** The same repository, `appendices/spirvenv.adoc`: the SC capability rules, the atomics VUID and the
  precision sections (read).
- **S5** The same repository, `chapters/pipelines.adoc` §Offline Pipeline Compilation (read).
- **S6** The same repository, `chapters/debugging.adoc` §Fault Handling (read).
- **S7** The same repository, `chapters/devsandqueues.adoc` §Lost Device (read).
- **S8** The same repository, `appendices/VK_KHR_object_refresh.adoc` (read).
- **S9** https://registry.khronos.org/VulkanSC/specs/1.0-extensions/man/html/VkDeviceObjectReservationCreateInfo.html
- **S10** Khronos conformant products, Vulkan SC: https://www.khronos.org/conformance/adopters/conformant-products/vulkansc
- **S11** NVIDIA Vulkan SC page: https://developer.nvidia.com/vulkan-sc
- **S12** https://github.com/KhronosGroup/VulkanSC-Emulation: the README, `icd/README.md` and `pcc/README.md`.
  Cloned at the 2026-12-01 commit; read `icd/icd_object_tracker.h`, `icd/vksc_command_pool.cpp`,
  `icd/icd_shadow_stack.h`, `icd/generated/vksc_command_buffer_memory_tracker.cpp`, `LICENSE.txt`.
- **S13** https://github.com/KhronosGroup/VulkanSC-pcutil (README).
- **S14** https://www.khronos.org/news/permalink/vulkan-sc-sdk-released (search extract only, not opened).
- **S15** https://docs.nvidia.com/jetson/archives/r35.3.1/DeveloperGuide/_sources/text/SD/Graphics/VulkanSC.rst.txt
  (search extract only).
- **S16** WGSL, https://www.w3.org/TR/WGSL/ (downloaded): §6.5.7 Out-of-Bounds Access, §15.7.5 Reassociation and
  Fusion, the loop dynamic error, i32 wrapping.
- **S17** https://docs.rs/naga/latest/naga/proc/index/enum.BoundsCheckPolicy.html (naga 31.0.1).
- **S18** https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/main/docs/gpu_validation.md
- **S19** Search extracts: https://docs.mesa3d.org/relnotes/26.0.0.html (ANV pipeline binary),
  https://www.phoronix.com/news/Vulkan-1.3.294
- **S20** Search extract: https://www.kernel.org/doc/html/latest/gpu/amdgpu/module-parameters.html
- **S21** Search extracts: https://docs.mesa3d.org/relnotes/24.3.0.html (v3dv 1.3),
  https://docs.mesa3d.org/relnotes/25.1.0.html (PanVK 1.2)
- **S22** Search extracts: https://github.com/KhronosGroup/MoltenVK/releases,
  https://www.khronos.org/news/permalink/kosmickrisp-achieves-vulkan-1.4-conformance-on-apple-silicon
- **S23** Search extract: https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_robustness2.html
- **S24** Local files: `/data/simple-ui/shaders/README.md`, `*.wgsl` (wc and grep for loops and atomics),
  `host/Cargo.toml`, `run.sh`.
- **S25** `/data/simple-ui/research/c-ui-libraries.md`, section "Certified rendering paths".
- **S26** `/data/simple-wt/W5/docs/architecture.md`: Short answer, §12.

## Not verified

- NVIDIA PCC for the **desktop** SC driver (availability, licence); whether naga's SPIR-V meets SC capability and
  version rules; whether the Emulation ICD runs cleanly on lavapipe (not run here).
- `robustBufferAccess` being a required core feature on every version (from memory); `VK_KHR_display` in Mesa
  ANV/RADV/v3dv; `VK_EXT_device_fault` availability; GPU-AV's exact check list.
- wgpu/Dawn runtime sizes and allocation behaviour; the full SC WSI extension list; SDK 1.0.21 contents beyond a
  news extract.
- CoreAVI and Lynx pricing; whether the Lynx Iris Xe product is CoreAVI-based; amdgpu and i915 hang-timeout
  defaults on our kernels; PanVK and v3dv conformance (Mesa notes and press only, not the Khronos list).
