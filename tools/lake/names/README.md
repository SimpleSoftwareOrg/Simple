# tools/lake/names

System 3, kind 4117 becomes a word, a table with columns, and a place in the code. Two parts:

- **`names-demo`** (C) walks the application that `demo` writes its event file with, and prints every kind and field. The library
  `tools/evnames` does it for any `ev_application`; each application gets one tiny program.
- **`typed.py`** (Python): removed on 31 December 2026, last in 63113b7d2.

```
gate/tools/buck2 build //tools/lake/names:names-demo --target-platforms toolchains//:linux_release --show-full-output
names-demo > demo.names
```

`names-factory` does the same for the application `factory`, without a table of folders: every line names `apps/factory/app`. So a new catalog
there needs no change here.

## The listing

[`tools/evnames`](../../evnames/README.md) writes it and describes its lines. `names-demo` ends with 0, with 3
when a catalog has no folder, with 6 when the output cannot be written.

## A new application, a new scope

A new application gets `src/names_<name>_places.c` (one row for each catalog: its address and its folder) and
`src/names_<name>_main.c`. A new scope without a row turns `every_scope_has_a_folder` red. A folder that was moved or deleted no
longer compiles, because the table includes its header by the whole path.

## Tests

The C tests run with Buck2; `tests/demo` holds the test that links the whole demo. (`typed.py`, `harmless.txt`, `tests/test_typed.py`, `tests/test_folders.py`: removed on 31 December 2026, last in 63113b7d2.)
