# tools/graphask

A second program that reads a repository folder through `lib/ds/buildgraph` and prints what must be green, plus `graphask-compare` to compare its answers with build-tool output files.

Reads a folder; changes nothing. Every list printed by `graphask` is sorted by unsigned byte order (`memcmp`, shorter prefix first).

## Commands

```
graphask DIR touched FILE...
graphask DIR parents PACKAGE
graphask DIR users PACKAGE
graphask DIR tests PACKAGE...
graphask DIR required [--mode M]
graphask DIR digest TARGET
graphask DIR targets
graphask DIR deps [TARGET]
```

| Command | Prints |
|---|---|
| `touched FILE...` | targets that read any given file (including transitive includers; a `BUCK` file or missing file in an existing package selects that package), and every transitive user of them |
| `parents PACKAGE` | targets of `PACKAGE` and of every package that directly uses a target in `PACKAGE` |
| `users PACKAGE` | targets of `PACKAGE` and every transitive user |
| `tests PACKAGE...` | `c_test` targets in the given packages and in every transitive user |
| `required [--mode M]` | targets required in mode `M` (`all` default, `release`, `sanitizer` or `san`, `fuzz`). `fuzz` selects `c_fuzz`; `release` and `sanitizer` select all non-fuzz kinds (`c_library`, `c_test`, `c_embed`, `c_binary`) |
| `digest TARGET` | 64 lowercase hex digits of `target->digest` (computed with a zero rules digest). When the target is unsure, prints 64 zeros and exits 4 |
| `targets` | every target as `//package:name<TAB>kind` (`c_library`, `c_test`, `c_fuzz`, `c_embed`, `c_binary`) |
| `deps [TARGET]` | direct dependency labels for `TARGET`, or every edge as `//package:name<TAB>dep` when omitted |

Accepted input forms:
- `PACKAGE`: `lib/a`, `//lib/a`, `simple//lib/a`, or `""` / `//` for the root package.
- `TARGET`: `//lib/a:a`, `simple//lib/a:a`, or `lib/a:a`.
- `FILE`: relative path inside `DIR` (leading `./` is stripped). Absolute paths, `..` components, `\` and paths longer than 255 bytes are refused.

Root directory entries named `.git`, `gate`, `buck-out`, and `cache` are ignored (matching `.buckconfig` and `buildgraph`). Symlinks and non-regular files anywhere else inside `DIR` are refused.

## Exit codes of `graphask`

| Exit | Meaning |
|---|---|
| 0 | answer printed (may be 0 lines when a valid query has no matches, e.g. `touched README.md`) |
| 1 | bad usage, unknown command, unknown `--mode`, or bad label/path syntax |
| 2 | unreadable folder or file, missing `DIR`, `readdir` error, symlink or non-regular file, or limit exceeded (file bytes, files, directories, depth, path length) |
| 3 | package, target, or touched file (outside every package) not found in the graph |
| 4 | `buildgraph_make` refused the tree, or `digest` requested an unsure target |
| 6 | output write error |

A folder that cannot be read is always an error (exit 2), never an empty answer.

## Limits

Static caller storage only; no heap allocation.

| Limit | Value |
|---|---|
| Files | `BUILDGRAPH_FILES` (32,768) |
| Directories | 8,192 |
| Directory depth | 32 |
| Relative path length | `BUILDGRAPH_PATH_MOST` (255 bytes) |
| Full filesystem path length | 1,024 bytes |
| Single file size | `BUCKREAD_BYTES` (1,048,576 bytes) |
| Output items sorted in memory (labels) | `BUILDGRAPH_TARGETS` (16,384) |
| Output edges sorted in memory (`deps`) | `BUILDGRAPH_USES` (49,152) |

Any input beyond a limit is refused with a named error; nothing is truncated or skipped silently.

## `graphask-compare`

Compares `graphask` with what Buck2 printed for the same commit. It never calls Buck2: the answers come as JSON files. From the root of the repository, with `buck2` for `gate/tools/buck2`:

```
CONFIG="--config-file .github/ci/local.buckconfig"
COMPARE="python3 -I -B tools/graphask/graphask-compare . --graphask PROGRAM --seed 7"
buck2 uquery $CONFIG --json --output-attribute '^(buck.type|deps|exported_deps)$' 'simple//...' > graph.json
buck2 uquery $CONFIG --json "kind('^cxx_test$', simple//...)" > tests.json
buck2 uquery $CONFIG --json 'rdeps(simple//..., %s, 1000, target_deps())' $($COMPARE --draw) > users.json
$COMPARE --targets graph.json --deps graph.json --users users.json --tests tests.json
```

`--targets` and `--deps` also take the list of `buck2 targets $CONFIG --json --output-attribute '^(buck.type|buck.package|name|deps|exported_deps)$' simple//...`. `--users` and `--tests` may be left out; the summary then says `skipped`.

`--draw` prints the packages drawn from those of `graphask` with `--seed N` (default 0) and `--sample N` (default 200), and stops. `--users` must answer exactly these packages, asked with the same seed and sample: another set is refused with exit 2 and is not a difference. `target_deps()` is needed because Buck2 cannot follow the toolchains of this repository in `rdeps`.

Buck2 speaks of the rules the macros of `gate//rules:c.bzl` make. The tables at the top of the script translate them:

| Buck2 prints | Taken as |
|---|---|
| cell `simple//`, cell `root//` | `//`, `gate//` |
| `cxx_library`, `cxx_test`, `cxx_binary`, `fuzz_run` | `c_library`, `c_test`, `c_binary`, `c_fuzz` |
| `cxx_library` with a `c_embed_gen` named `<name>__gen` | `c_embed` |
| `<name>_facts`, `_facts_san`, `_mutsrc`, `__gen`, `_coverage`, `_results`, `_needed`, `__bin`, `__facts_unit` of the type the macro gives them, beside a target `<name>` of a fitting kind | that target: their deps and their place among users count for `<name>` |
| dep `root//ctest:ctest` of a `c_test` | nothing: the macro adds it |

All else is compared as it stands. A type that is not in the tables is a difference, printed as `unknown:TYPE`; so is a wrapper without its target. Every difference is printed by exact set and value comparison (never counts alone), with both answers:

```
DIFF targets only-graphask //pkg:a c_library
DIFF targets only-tool //pkg:b unknown:genrule
DIFF targets kind //pkg:a graphask=c_library tool=c_test
DIFF deps only-graphask //pkg:a //pkg:extra
DIFF deps only-tool //pkg:a //pkg:hidden
DIFF users package=lib/a only-graphask //lib/extra:extra
DIFF users package=lib/a only-tool //lib/other:other
DIFF tests only-graphask //lib/extra:extra_test
DIFF tests only-tool //lib/other:other_test
SUMMARY questions=N differences=M users=checked|skipped tests=checked|skipped
```

Exit codes: `0` no differences, `1` one or more differences, `2` usage, unreadable, malformed or empty input file, a target or package named twice, an `$error` of Buck2 in the place of an answer, or non-zero exit from `graphask`.

## Stop rule

After 30 nights of running `graphask-compare`, more than one unexplained difference a week ends the use of `graphask` for decisions.

## Not in this part

- `.github/workflows/graph.yml` (nightly workflow) and `.github/ci/labels.sh` check.
- Comparison against main and ten older commits that touched many packages.
- Comparison of `touched` against `select.sh` for ten real merges.
- Replacing `select.sh`, or reading from memory.

## Measured

On main `f4e9796ea` with this folder, `graphask` compiled with `clang -O2 -std=c17` and a standalone SHA-256, on a busy shared machine, the middle of three runs:

| Command | Lines | Time (s) |
|---|---|---|
| `targets` | 8,555 | 1.71 |
| `deps` | 26,317 | 1.80 |
| `required --mode release` | 7,819 | 1.65 |
| `required --mode fuzz` | 736 | 1.59 |
| `touched lib/ds/buildgraph/buildgraph.h` | 21 | 1.63 |
| `touched lib/fmt/sha256/src/sha256.c` | 2,611 | 1.56 |
| `parents lib/ds/buildgraph` | 21 | 1.60 |
| `digest //lib/ds/buildgraph:buildgraph` | 1 | 1.64 |

`graphask-compare` on the same tree, with the commands above: 203 questions, 0 differences, for the form of `uquery` and for that of `targets`. It takes 6.5 minutes, nearly all for the 200 packages of `--users`.

Not measured: a quiet machine, and the program as Buck2 links it.

## Tests

- C tests (Buck2): `graphask_ask_test`, `graphask_folder_test`, `graphask_cli_test`, `graphask_fuzz`.
- Python tests of `graphask-compare`, by hand: `python3 -I -B tools/graphask/tests/test_graphask_compare.py -v`. No workflow runs them yet. `tests/fixtures` holds what Buck2 printed for a small tree with all five kinds. Without `GRAPHASK_BIN` a stand-in with fixed answers takes the place of `graphask`; with it the real program answers.
