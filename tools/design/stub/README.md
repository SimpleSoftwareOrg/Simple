# tools/design/stub

Writes the empty event modules and the draft catalogs of a checked design into an empty folder `OUT`. A design counts
only when these modules compile and pass the checks of the tree; `check_stub.py` beside it does that. Static memory
only, no network, nothing is written outside `OUT`.

**Every generated catalog and module is a draft. No `.lock` file and no lock line (`lock `, `range field `,
`range record `, `head `) is ever written.** The README files in `OUT` begin with `DRAFT`.

## Usage

```sh
designstub [--figures NAME,NAME] FOLDER OUT
python3 -B tools/design/stub/check_stub.py OUT
```

`FOLDER` holds `*.design` files that pass `tools/design/check` without a finding; `--figures` is handed to that check.
`OUT` exists, is a folder and is empty.

| Exit | Meaning |
|---|---|
| 0 | the stubs are written |
| 1 | a finding of the design check, or a design that this program refuses; file and line of the design are named |
| 2 | wrong use, a file that cannot be read or has a wrong form, `OUT` refused, a write that failed, more text than fits |

A refusal of the design comes before the first write. A write that fails in the middle leaves a part of the files in `OUT`.

## What it writes

A part `door.entry.book` belongs to the subsystem `door.entry`. A part with a name of one word belongs to `<word>.core`.

| Path in `OUT` | Content |
|---|---|
| `README.md`, `stub_map.tsv` | the list of catalogs and modules; each generated path with its part and design file |
| `systems/<system>/<subsystem>/catalog/` | the draft catalog of a subsystem: header, source, `BUCK`, README |
| `lib/mod/<word>/catalog/` | a draft library catalog, see below |
| the `module` folder of each last-level part | `<module>.h`, `src/<module>_part.h`, `src/<module>_glue.c`, `src/<module>_on.c`, `tests/<module>_test.c`, `BUCK`, README |

- An event belongs to the subsystem whose word it begins with, when no other subsystem uses events with that word.
  All others go into a library catalog, once, so that two subsystems share one struct.
- `<module>` is the last word of the module folder. The outside names begin with it: `book_module`, `book_on_door_scan`.
- A handler does nothing. `<module>_not_built_yet(kind)` answers `"not built yet"` for each event that the design
  answers with an event whose name contains `refus`, or whose own name does, and `NULL` for all others.
- More than 40 handlers of a module are written into two files, `src/<module>_on.c` and `src/<module>_on_more.c`.
- `stub_map.tsv` names for a subsystem the part with exactly that name; if there is none, its first last-level part. For
  a library it names the first part, by name, that drafts its first event.
- The bytes are the same for the same design files, in whatever order they are read.
- `tests/designstub_example.txt` holds the whole output for the example design of the tests.

## Fields

`event NAME draft FIELD:TYPE ...` with `u8 u16 u32 u64 i8 i16 i32 i64 char`, an array `TYPE[N]`, and a range
`(LOW..HIGH)` for all but `char`. An upper bound of `u64` is at most `INT64_MAX`. Fields have their natural alignment,
each gap is a visible field `reserved_pad_<offset>` (with one more number when a field of the design has that name), and
size and offsets are checked at compile time. Tails (`text`, `records`) are not supported.

## What it refuses

- `OUT` that is missing, a link, a file or not empty, and `OUT` written with `/` or `/.` at its end, because that would
  follow a link. Files are created with `O_EXCL | O_NOFOLLOW`; a link that stands in `OUT` meanwhile is refused.
- Names with other signs than small letters, digits, `.` and `_`, names above 47 bytes (events, fields, subsystems) or
  64 bytes (parts), words of C, and `bool`, `true` and `false`.
- A module folder that is not words of small letters, digits and `_`, each beginning with a letter, or that is the
  folder of a draft catalog.
- Two C names that would be the same anywhere in the design, such as the scope of `a.b_c` and the event `c.scope` in `a.b`, or
  two modules with one last word; and names that begin with `ev_`, `ctest_` or `t_` or end with `_t`.
- An event without a draft, two drafts of one event with different fields, and an event that cannot be laid out.

## Limits

| Limit | Value |
|---|---|
| Design files, modules | 64 |
| Subsystems | 5 |
| Library catalogs | 16 |
| Events of the design | 256 |
| Fields of all events, with padding | 2,048 |
| Fields of an event | 32 in the design, 64 with padding |
| Bytes of an event | 256 |
| Handlers of a module | 64 |
| Bytes of all files together | 1,048,575 |

The room for files (598) holds 64 modules, 5 subsystems and 16 libraries at once. From about 35 events of one field on, the
source of a catalog is longer than the 500 lines that the tree allows. It is written all the same and `check_stub.py`
reports it.

## check_stub.py

It copies the tree to a scratch folder, puts `OUT` over the copy and runs there: `buck2 test` of the generated packages,
the limits of `tools/evlimits.py`, `tools/evborders.py` and `tools/evlock.py lint`. Each line of a red check is printed behind
the design part it comes from, or behind `no part`. The copy is removed at the end. The tree itself is never changed, and
nothing is written through a link: a generated path that the tree has already, or that lies behind a link of the tree such as
`gate`, is reported with its design part before the copy is made.

- A system that no application has gets a made-up application in the scope file **of the copy**. A permanent module needs a row in
  `tools/evscopes.toml`. When that file is reached through a link, the script stops instead of changing it.
- `catalog-without-lock` is printed as expected of a draft and is no complaint: a permanent catalog needs its lock.
- `--skip-build` leaves the build out and says so. `--build-cmd` and `--gate-cmd` run another command in the copy.
- `--log FILE` runs nothing and names the parts in a kept log.

Exit 0: all checks are green. Exit 1: a complaint. Exit 2: something could not be checked, or the log names no file of the design, which
does not mean that it is clean.

## What it does not do

No module logic, no wiring into an application, no permanent catalogs, no changes to files that exist.
