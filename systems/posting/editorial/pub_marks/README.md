# editorial.pub_marks

Pure state module for `systems/posting` subsystem `editorial` (scope 1).
It folds the watcher's `channels.gone` entry into one bounded table of publication gone marks and serves the
gone time of each `(pub_id, channel)`. It holds no writable static data, does no I/O, reads no clock, calls no
other module, and allocates nothing.

The publication itself stays `live` in `editorial.publications` and keeps its `remote_id` and address, so no
publication path sends it again. A later `channels.confirmed` answer for the same post does not clear the mark;
the post stays shown as gone until a person withdraws it or publishes a new approved revision.

## Public interface

| Function | Purpose |
|---|---|
| `pub_marks_init` | Clears caller-owned `pub_marks_state` to empty. |
| `pub_marks_fold` | Folds one `channels.gone` record; rejects invalid length, kind, channel, absent count, reserved bytes, or zero id. |
| `pub_marks_count` | Number of stored gone marks, clamped to 4,096. |
| `pub_marks_ignored` | Gone records dropped or rejected during folds. |
| `pub_marks_at` | Stored mark by slot index. |
| `pub_marks_find` | Stored mark for one `(pub_id, channel)` or NULL. |
| `pub_marks_service_has_no` | True when the gone record had `absent_count` of 3 or more: the service answered for this one post. |
| `pub_marks_gone_utc` | UTC second the publication was found gone, or false when no mark exists. |

`pub_marks_module` exposes selector `editorial.pub_marks` folding `channels.gone` only, with state
`pub_marks_state`.

## State and layout

| Part | Bytes | Content |
|---|---:|---|
| `records` | 131,072 | 4,096 marks of 32 B: `pub_id[16]`, `gone_utc` i64, `channel` u8, `used` u8, `is_certain` u8, `reserved[5]` |
| `index` | 16,384 | 8,192 `uint16_t` slots mapping `(pub_id, channel)` to `slot + 1`; zero is empty |
| `count` | 4 | used mark slots |
| `ignored` | 4 | rejected or dropped records, saturating |
| total | 147,464 | fits `EV_MAX_STATE_BYTES` |

## Limits and failure cases

- Marks: 4,096 (`PUB_MARKS_CAP`); past the cap new marks are dropped and `ignored` rises.
- Duplicate `(pub_id, channel)`: the first `gone_utc` is kept; later records add nothing and are accepted.
- Invalid records: wrong kind or length, channel outside 1..16, `absent_count` outside 1..16, non-zero reserved
  bytes, or all-zero `pub_id` are ignored and increment `ignored`.
- Index: 8,192 slots (twice the cap); a full index drops the mark and increments `ignored`.

## Files

| File | Content |
|---|---|
| `pub_marks.h` | public types, constants, module descriptor, fold and selectors |
| `src/pub_marks_internal.h` | internal slot lookup and fold declarations |
| `src/pub_marks_fold.c` | validation, hash index, stored mark insertion, fold and init |
| `src/pub_marks_select.c` | bounded selectors |
| `src/pub_marks_glue.c` | `ev_module` descriptor, fold thunk, selector row |
| `tests/pub_marks_fold_test.c` | fold, duplicate, invalid record, capacity, and replay equality tests |
| `tests/pub_marks_select_test.c` | selector bounds and lookup tests |
| `tests/pub_marks_fuzz.c` | fuzz target folding extreme stored `channels.gone` records |
