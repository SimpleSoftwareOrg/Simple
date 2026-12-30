# evgraft: graft a foreign system into a running app

`evgraft` copies the declaration tables of an `ev_system` built apart (for example from a shared object) into caller
storage so that `evplan_build` can accept it without changes to `evwire` or `evplan`. It is pure: no allocation, no
writable global data, no I/O. It depends on `lib/rt/evdecl` and `lib/rt/evcat` only.

What a system that is shipped as a file of its own may do, and what refuses it, stands in `docs/architecture.md` 3.4.

## Targets

| Target | Contents |
|---|---|
| `//lib/rt/evgraft:evgraft_export` | Header-only (`evgraft_export.h`, depends on `evdecl` only): `evgraft_export` for symbol `simple_system`, contract version, the expected sizes (of the tables, and of `ev_out` and `ev_view`, which every call hands over), and `evgraft_export_ok`. |
| `//lib/rt/evgraft:evgraft` | `evgraft.h` (includes `evgraft_export.h`) and the library implementation. |

## What grafting does

1. **Count and pointer checks first.** Every count in the foreign system (and in `apps`) is checked against its
   `EV_MAX_*` limit before any pointer behind it is followed: `EV_MAX_SYSTEMS`, `EV_MAX_SUBSYSTEMS`, `EV_MAX_SHARED`,
   `EV_MAX_INPUTS`, `EV_MAX_OUTLETS`, `EV_MAX_INSTANCES`, `EV_MAX_ENTRIES`, `EV_MAX_LIBRARIES`, `EV_MAX_FIELDS`,
   `EV_MAX_BINDS`, `EV_MAX_HANDLERS`, `EV_MAX_READS`, `EV_MAX_SELECTORS`, `EV_MAX_SLOTS`, `EV_MAX_EMITS`,
   `EV_MAX_FOLDS`, `EV_MAX_STATE_BYTES`, `EV_MAX_SCRATCH_BYTES`. A non-zero count with a `NULL` pointer is refused.
   `EV_MAX_MOST`, `EV_MAX_ROUTES`, `EV_MAX_STEP_BYTES`, `EV_MAX_INBOX_BYTES`, and `EV_MAX_INBOX_INPUTS` are not checked
   by `evgraft`; `EV_MAX_NAME_BYTES` is enforced during name validation and catalog matching rather than in the
   pre-walk count checks.
2. **Entry matching by hash.** All known entries are gathered from `ev_rt_catalog` and `apps` (subsystem catalogs,
   their libraries, and foreign catalogs). Each foreign entry is validated with `evcat_entry_check` and hashed with
   `evcat_entry_hash`. Equal name and equal hash maps to the app's own `const ev_entry *` in all eight tables:
   catalogs (and their libraries), handlers, emits, folds, slots, inputs, outlets, and the foreign catalog.
   Same name with a different hash is refused with `EVGRAFT_ENTRY_CHANGED` and the entry's name.
   Names are looked up in all of `apps` together and the first hit counts. When two systems of the app use one entry
   name with two layouts, a graft that brings the second layout is refused, although `evplan_build` takes such an app.
   An entry that does not appear in `ev_rt_catalog` or `apps` (for example, appended in a grown catalog) is copied
   with its `fields` and `tail_fields` into `table_mem` and deduplicated across the grafted system.
   The catalogs come first. An input, an outlet or a module that refers to an entry of one of them is not matched a second time.
3. **Catalog growth rule.** When a foreign catalog (subsystem, foreign, or library) has the same name as a catalog in
   `apps`:
   - Fewer entries than the app's catalog is refused with `EVGRAFT_CATALOG_SHORT` and the catalog's name.
   - A different entry name at an existing index is refused with `EVGRAFT_CATALOG_MISMATCH` and the entry's name.
   - More entries than the app's catalog is allowed and reported (`report->grown = true`). `report->grown_count` is
     the number of grown catalogs; a library that several subsystems list counts once.
4. **Caller-provided state memory.** Every foreign instance must carry `state == NULL` and its true `state_bytes`.
   A non-NULL `state` is refused with `EVGRAFT_STATE_GIVEN`. For `state_bytes > 0`, `evgraft` assigns an
   `EV_ALIGN`-aligned slice from `state_mem`, copies `initial` if non-NULL (otherwise zeroes it, unless the caller says `state_is_zero`), and copies
   `initial` bytes into `table_mem` so `dst->initial` no longer points into the foreign system. A part of 4,096 bytes that
   already holds what it must hold is read and not written, so pages that the kernel has just given and that stay zero cost no memory.
5. **Atomic refusal.** All validation, matching, and size checks finish before any byte of `out`, `table_mem`, or
   `state_mem` is written. On any refusal nothing in caller storage changes.
6. **Code and text.** Function pointers (`handle`, `fold`) and strings (`name`, `selector`) stay pointing at the
   foreign system. All other table pointers point into `table_mem`, `state_mem`, or the app's own entries.

## Parts with folds and parts without folds

A selector with no folds is constant configuration read from `initial`, not event state (for example, the table of
`lib/mod/declare`). Its pointers always come from the version that runs. **Rule:** a selector with one or more folds
must hold no pointer addresses in its state.

## Memory formula (`evgraft_need`)

Let `align8(n)` be `n` rounded up to a multiple of `EV_ALIGN` (8). All arithmetic is checked in 64 bits.

Two numbers of entries matter, and they are not the same:

- `K` = catalog rows: the sum of `entry_count` over the unique catalogs (subsystem catalogs, libraries, `foreign`).
- `R` = all references to entries, repeats included (`need->entry_refs`): the `K` catalog rows, plus inputs, outlets,
  and the handlers, emits, folds and non-NULL slots of each unique module.

The demo system of the tests has 7 different entries, `K` = 8 and `R` = 29. For a foreign system:

- `state_bytes` = sum over all instances (subsystem + shared) of `align8(instance.state_bytes)`.
- `table_bytes` = `data_bytes` + `scratch_bytes`, where `data_bytes` is the sum of:
  - `align8(subsystem_count * sizeof(ev_subsystem))`
  - `align8(shared_count * sizeof(ev_instance))`
  - `align8(input_count * sizeof(ev_kind_ref))`
  - `align8(outlet_count * sizeof(ev_kind_ref))`
  - for each unique catalog (subsystem catalogs, their libraries, and `foreign` if non-NULL):
    `align8(sizeof(ev_catalog)) + align8(entry_count * sizeof(const ev_entry *)) + align8(library_count * sizeof(const ev_catalog *))`
  - for each subsystem: `align8(instance_count * sizeof(ev_instance))`
  - for each instance: `align8(bind_count * sizeof(ev_bind))` + (`align8(state_bytes)` if `initial != NULL && state_bytes > 0`)
  - for each unique `ev_module`: `align8(sizeof(ev_module))` + `align8(handler_count * sizeof(ev_handler))` +
    sum of `align8(emit_count * sizeof(ev_emit))` + `align8(read_count * sizeof(ev_read))` +
    `align8(selector_count * sizeof(ev_selector))` + sum of `align8(fold_count * sizeof(ev_fold))` +
    `align8(slot_count * sizeof(const ev_entry *))`
  - for each unique unmatched `ev_entry`: `align8(sizeof(ev_entry))` + `align8(field_count * sizeof(ev_field))` +
    `align8(tail_field_count * sizeof(ev_field))`
- `scratch_bytes` (temporary deduplication maps used only during commit and zeroed before return) =
  `align8(entry_map_cap * 2 * sizeof(const void *)) + align8(module_map_cap * 2 * sizeof(const void *)) + align8(catalog_map_cap * 2 * sizeof(const void *))`
  (16 bytes per pair on 64-bit hosts), where `entry_map_cap` is `R`, `module_map_cap` is
  total instances, and `catalog_map_cap` is unique catalogs (subsystem + libraries + foreign).

On a 64-bit host the entries cost `K * 8` bytes of catalog pointers and `R * 16` bytes of entry map, on top of the rows
above. `R` is the larger part: the demo system pays 64 and 464 bytes. The number of different entries is not enough to
size the memory; ask `evgraft_need`.

## Drop check (`evgraft_drop`)

`evgraft_drop(system, range, report)` checks every count against `EV_MAX_*` first, then walks:

- Every data pointer in the system tables (`system`, `subsystems`, `foreign`, `shared`, `inputs`, `outlets`,
  `catalog`, `entries`, `libraries`, `entry->fields`, `entry->tail_fields`, `instances`, `module`, `binds`, `initial`,
  `handlers`, `emits`, `reads`, `selectors`, `folds`, `slots`, and all `entry` pointers), scanning each unique
  `ev_module` once across all instances.
- Every `sizeof(uintptr_t)`-aligned word inside every instance's `state` buffer `[0, state_bytes)` (read via
  `memcpy`).
- Text pointers (`name`, `selector`) are counted separately in `report->text_hits`.

If `table_hits > 0 || state_hits > 0`, it returns `EVGRAFT_IN_USE` with the first hit's instance index, byte offset
(for state hits), and name (if any). Otherwise it returns `EVGRAFT_OK`. Code pointers (`handle`, `fold`) are not cast
to integers.

## How a system gets its two forms

The states of a system stand apart from its code and tables, so that the same rows serve a program that links the system and a file that is
loaded beside it. For a system `x` in `systems/x/system`, without a change to any row:

1. `x_states.h`: one struct `x_states` with a member for each instance that has a state, and `extern x_states x_memory;`. `x_states.c` defines
   it, and nothing else in the package is writable. Target `:states`.
2. `x_rows.h`: every table of the old `x_system.c`, still `static const`. An instance has `.state = X_LINKED ? &x_memory.member : NULL` and
   `.state_bytes = sizeof(member type)`. The host's needs (`step_bytes`, inbox) and the numbers stay in `x_system.h`. Target `:rows`, with all
   dependencies on modules as `exported_deps`.
3. `x_system.c` and `x_file.c`: `enum { X_LINKED = 1 };` or `0`, then `#include` of the rows, then `x_system` or `x_file_system`. A table that
   something outside reads belongs in a `.c` file of `:rows`, not in `x_system.c`: who links that file links the states as well.
4. A function that read a state by its name takes the `ev_system` as `context` and finds the instance by its place (`X_PART_AT`), and answers
   "unknown" when there is no system or no state.
5. A `static` room inside a module goes to its `scratch`, to the caller or to the stack (512 bytes a function). Hidden state is refused as well.
6. `tests/x_file_test.c` with `:formkit`: both forms have the same rows, and the file form starts in memory that it is given.

Proof that nothing else changed: the old and the new program write the same event file, and give the same states for one log.

## Result codes

| Code | Meaning |
|---|---|
| `EVGRAFT_OK` | Succeeded (or `evgraft_drop` found no table or state pointer into `range`). |
| `EVGRAFT_ARG` | NULL required pointer, unaligned buffer, NULL list with non-zero count, missing required name/catalog/module/entry, or zero-byte range or NULL range base. |
| `EVGRAFT_LIMIT` | Count above `EV_MAX_*`, `state_bytes` above `EV_MAX_STATE_BYTES`, `scratch_bytes` above `EV_MAX_SCRATCH_BYTES`, or size overflow. |
| `EVGRAFT_EXPORT_MISMATCH` | `evgraft_export` contract version or any struct size differs from this build. |
| `EVGRAFT_CATALOG_LAYOUT` | A foreign entry fails `evcat_entry_check`, a catalog name/scope is invalid, a library lists libraries, or a catalog has zero entries. |
| `EVGRAFT_ENTRY_CHANGED` | Same entry name with a different `evcat_entry_hash` (`report->name` holds it). |
| `EVGRAFT_CATALOG_SHORT` | Same catalog name with fewer entries than the app's (`report->name` holds it). |
| `EVGRAFT_CATALOG_MISMATCH` | Same catalog name with a different entry name at an existing index (`report->name` holds it). |
| `EVGRAFT_STATE_GIVEN` | A foreign instance has `state != NULL`. |
| `EVGRAFT_MEMORY` | `table_bytes` or `state_bytes` is smaller than `evgraft_need`. |
| `EVGRAFT_IN_USE` | `evgraft_drop` found a table pointer or state word inside `range`. |

## What it does NOT do

- It does not open files or call `dlopen`/`dlsym`/`dlclose`.
- It does not swap a running system inside an open host.
- It does not check signatures or who built a shared object.
- It does not replace `evwire` or `evplan`; callers pass the grafted `ev_system` to `evplan_build`.
- It does not copy code or text strings out of the foreign system.
- It cannot detect a count that lies past the real allocation behind a non-NULL pointer in C.

## Tests

| File | Proves |
|---|---|
| `tests/evgraft_plan_test.c` | `a_second_copy_of_the_demo_system_builds_a_strict_plan`, identical bytes on demo events, grown catalog reporting (a shared library once), a new entry copied with `fields` and `tail_fields`, `evgraft_export` check, shared instances. |
| `tests/evgraft_states_test.c` | The states are the same in fresh and in used memory, one wrong byte at any place is put right, and memory that already holds the wanted bytes is not written: it may be read-only. |
| `tests/evgraft_refuse_test.c` | `another_layout_with_the_same_name_is_refused`, `a_table_without_states_gets_them_from_the_caller`, `evplan_build` refuses un-grafted table, non-NULL foreign state refused, shorter/mismatched catalog refused, every refusal leaves caller memory unchanged, exact `evgraft_need` formula, also for a new entry. |
| `tests/evgraft_layout_test.c` | A changed layout of a known name is refused with its name, and caller memory stays unchanged: one row at a time in each of the eight tables, in a library and in the catalog of a second subsystem. The app's layout is found in a subsystem catalog, a library, a foreign catalog, a later system and `ev_rt_catalog`. |
| `tests/evgraft_drop_test.c` | `an_address_left_in_a_state_is_found` (with `lib/mod/declare`), an address in the first and last word of a state and in the state of a shared instance, `nothing_points_into_the_foreign_system_but_code_and_text` (a walk over all rows). |
| `tests/evgraft_rows_test.c` | `evgraft_drop` finds each kind of table row: the range is one table of a clean graft at a time, and the number of hits is worked out by hand. Range edges and text hits. |
| `tests/evgraft_limit_test.c` | Tests all 18 checked `EV_MAX_*` limits across its test cases (starting with `a_count_beyond_the_limit_is_refused_before_it_is_used`, including `tail_field_count`, library `library_count`/`entry_count`, `emit_count`, `fold_count`, and module `state_bytes`), a non-zero count with a `NULL` pointer, and `evgraft_drop` limit checks. |
| `tests/evgraft_formkit_test.c` | The kit `:formkit` names the row in which two forms of one system differ. `systems/*/system/tests/*_file_test.c` use the kit: the linked form and the file form have the same rows but for the states, and `evgraft_graft` takes the file form and starts each state as told. |
| `tests/evgraft_fuzz.c` | Fuzz target mutating `subsystem_count`, `desk_catalog.entry_count`, `ask_entry.field_count`, `ask_fields[0].offset`, and toggling `kiosk_instances[0].state` non-NULL, checking refusal immutability and `evgraft_drop` over `fuzz_twin`. |
