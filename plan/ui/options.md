# Simple UI: options and recommendation

*2026-12-06 · lead summary of the work in /data/simple-ui. Owner goal: reliability on commodity hardware, remove as
many problem classes as possible before the first run; certification does not matter.*

## Short answer

Build our own small UI in C on **plain Vulkan 1.2, written under Vulkan SC's rules**:
- everything is created at startup;
- counts are fixed;
- pipelines are compiled offline;
- command buffers are recorded once;
- nothing is freed.

The shaders stay in WGSL, compiled to SPIR-V at build time by naga with bounds checks. Khronos' Vulkan SC stack
runs in CI as a second, stricter checker, through its emulation driver on lavapipe; it already builds here. The
same C can later target a real SC driver: ordinary NVIDIA RTX drivers ship one, and the function signatures
are identical. No existing library, C or SC, removes more problem classes than this, and none fits Simple's
events and replay as well.

## What was built and measured

| Piece | Where | Result (re-run by the lead) |
|---|---|---|
| Shader-only UI library (WGSL) | `shaders/` | Size: 1,752 lines, 12 components, 9 pipelines, 1 capability (`Shader`). Layout, binning, hit testing and checks are integer-only and byte-equal to a CPU reference over 201 widths and 1,000 fuzzed scenes. Cycles, depth past 16 and tile overflow are flagged, never a hang. 1280×800 frame: 49 ms on lavapipe, CPU only |
| Vulkan SC stack from source | `vksc/` | All Apache/MIT, built in 3–4 min, 701 MB. `hello_sc` runs with an offline pipeline cache, exact object reservation and `vkGetFaultData`: 0 validation errors. naga's SPIR-V runs unchanged under SC. Edit-build-run 0.55 s |
| C/C++ UI library survey | `research/c-ui-libraries.md` | Best fit is Clay (caller buffer, pure function). Only open-source certified option is GUIX. Nothing combines static memory, injectable time and input, and a MISRA claim |
| Vulkan SC research | `research/vulkan-sc.md` | Spec still 1.0. The only commodity SC driver is NVIDIA Turing/Ampere/Ada (R560+, "for development"). Defect-class table of 18 classes |
| Simple → UI mapping | `REPORT-draft-principles.md` | The rules carried over one by one |

## The architecture

```mermaid
flowchart LR
    os[OS input driver] -- input batch event --> core
    subgraph core[Host core]
      log[(raw event file)]
    end
    core -- events --> view[View modules C: state → node table]
    view --> layout[Layout C: top-down, integer]
    layout --> hit[Hit + focus C: input events → UI events]
    hit -- UI events --> core
    layout --> dl[Display list: fixed buffers]
    dl --> gpu[Renderer driver: Vulkan, emit + bin + raster]
    gpu -- frame presented, hash --> core
    gpu -. device lost .-> cpu[CPU fixed-point rasteriser]
```

My recommendation for the split, not yet decided:
- **The CPU side:** layout, hit testing and the checks run on the CPU as pure C modules. They are integer-only
  and take microseconds for a screen, so the gate, CBMC and replay cover them without a GPU.
- **Why not hit testing on the GPU:** a GPU round trip per input batch costs ≥0.25 ms (simple-gpu-runtime
  result).
- **The GPU side:** it only turns the display list into pixels. The GPU layout and check passes stay as a bulk
  checker for width sweeps and fuzzing, kept byte-equal to the C.

## Problem classes and when they are removed

| Class | How | When |
|---|---|---|
| Memory exhaustion, allocation mid-frame | All objects and buffers at startup, fixed counts, SC reservation enforced in CI | Before first run |
| Shader compile failure or stall at run time | Offline SPIR-V + pipeline cache, all pipelines created at start | Build / startup |
| Out-of-bounds buffer access | naga bounds-check policy in the SPIR-V + `robustBufferAccess` | Build |
| Unbounded loops, recursion | Every loop bound is a constant; WGSL has no recursion | Build |
| Nondeterministic ordering | No atomics (SC flags them); fixed slots, in-order summaries | Build |
| Sync hazards | One command buffer recorded once; sync + GPU-assisted validation exhaustive in CI | CI |
| Layout cycles | Parent-first storage, top-down only | By construction |
| Overflow at any cap | Designed: flagged and drawn; a generated test fills every cap | CI |
| Input or clock nondeterminism | Input and time are logged events; animation uses the stamped time | By construction |
| Pixel differences across GPUs | Not removable with floats; replay compares the display list hash | Accepted |
| Driver compiler bug, device lost, present failure | Fence timeout below the kernel watchdog; startup self-test against golden hashes; ladder: swapchain → device → CPU rasteriser, each a logged event | Run time, designed |

## Next steps (proposed)

1. One C table generates both the pipeline JSON and the C create-info structs. This removes the C/JSON drift
   that the SC workflow otherwise has.
2. A C Vulkan renderer driver: plain Vulkan 1.2 with an `#ifdef` SC seam. CI runs plain Vulkan on lavapipe
   with full validation, plus SC emulation, and fails on any validation message.
3. Port layout, hit and check from the Rust reference into C pure modules in Simple's style, with CBMC
   harnesses.
4. Add a CPU fixed-point rasteriser: the pixel golden and the fallback.
5. Text: one atlas per size, a proportional font with integer advances, top-down line wrap.
6. Binning bounded at full capacity, with a coarse pre-bin and a measured worst-case frame.
7. On screen: Wayland/X11 dev headers (needs root) or `VK_KHR_display`. Real-GPU runs only with the owner's go.
