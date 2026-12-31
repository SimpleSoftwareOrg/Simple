# rulesteps

Turns the targets of a `buildgraph` into steps: arguments, inputs, outputs, steps before. It starts nothing and reads no file.

One table holds one mode. A step that makes a text from a file is the same in every mode.

| You ask | Call |
|---|---|
| all steps of a set in a mode, and why a target has none | `rulesteps_make` |
| the words, inputs and outputs of one step | `rulesteps_spell` |
| headers a text reaches that its target does not declare | `rulesteps_hidden` |

The set holds with each target all it uses (`buildgraph_add_needs`). The memory is the caller's. The steps keep pointers to the graph and the set: both must stay unchanged as long as the steps are used. The words of `rulesteps_spell` hold until the next call with the same `rulesteps_words`.

A compile gets the headers its text includes, of those its target sees. Another one is missing in the box: the compiler says so.

Link, look at the loaded libraries and run are one step. Its exit code: 3 link, 4 look, 5 the machine. A red test ends with 0.

The caller lays ready: `toolchain/llvm`, `toolchain/sysroot`, `out/given/mbedtls`, and bash, awk, od, grep, mktemp and python3 in the box.

`out/given/mbedtls` must be compiled with the flags of `rules/third_party.bzl` of the same gate (since 28975513 also `-ffunction-sections -fdata-sections`). Nothing checks this yet (#1993).

Flags stand in `src/rulesteps_flags.c`, in the order of the line. They come from gate 28975513: `rules/c.bzl` (`_SEALED`, `_COMPILE_BY_MODE`, `_LINK_BY_MODE`), `toolchains/tools.bzl`, `rules/third_party.bzl`. **No test notices by itself that the pin has moved**: the tests compare with a copy of the flags of `rules/c.bzl`, `tests/rulesteps_gate.c`, now kept by hand (`tests/rulesteps_gate.py`: removed on 31 December 2026, last in 63113b7d2).

Other than the build tool: no argument files; three header folders for all; no `-ffile-prefix-map`; own names below `out/`; one step instead of three; the report of a red fuzz run keeps its addresses.

Refused by name: kinds and arguments we do not know, `gate//third_party/tls_peer`, `gate//ctest:perf`. Not here: wasm, catalogs, perf.
