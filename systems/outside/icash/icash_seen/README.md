# outside.icash seen

What Outside last put to Money for each iCash item, so the menu parser (`icash.parse_menu`) can leave out a row
that has not changed since the last pull. Only `pos.put_item` and `pos.put_item_name` are left out; groups,
categories, `pos.pull_complete`, results and the walk records are emitted as before.

| Part | Content |
|---|---|
| module | `icash.seen`; descriptor `icash_seen_module`; C prefix `icash_seen`; one instance, last in the `icash` subsystem |
| selector | `icash.seen` (`icash_seen_rows`, 12,304 bytes): up to 512 rows of `{pos_id, item digest, name digest}` sorted by `pos_id`, the time of the last full pull, the `full` and `overflow` flags |
| handlers | none; `icash.parse_menu` reads `icash.seen` |
| folds | `outcall.go`, `icash.pull_again`, `pos.put_item`, `pos.put_item_name`, `pos.pull_complete`, `rt.started` |

The module is pure and changes state only in the folds of records (AE1).

## The rules

- A row is left out only when its `pos.put_item` and `pos.put_item_name` digests equal the seen ones, no seen row lies
  between its `prev_pos_id` and its `pos_id`, the listing is sorted, its total is known and at most 512, and the
  pull is not full. Anything else is emitted as before.
- A full pull: the first listing after a start or a `pull_again`, after an overflow, and the first listing at least
  an hour after the last full one (the fold of the `outcall.go` of an items listing from `prev_id` 0 decides, by
  the record's time). A full pull emits every row, so a put Money rejected comes back within the hour.
- The folds mirror Money's gone rules: a `pos.put_item` drops at most 6 seen rows between its `prev_pos_id` and its
  `pos_id` (`ITEMS_GONE_PER_PUT`), a `pos.pull_complete` at most 8 above its `last_pos_id` (`ITEMS_GONE_PER_PULL`).
  The parser repeats a put whose gap holds `m` seen rows `ceil(m / 6)` times, so a wide deletion clears in one pull.
- The digest is FNV-1a 64 over the whole put record, reserved bytes included; a change of any single byte changes it.
- A full table sets `overflow`; rows it could not hold are never left out (they are not found), and the next listing
  is full.

## Files

| File | Content |
|---|---|
| `icash_seen.h` | the state, the constants and the queries the parser uses |
| `src/icash_seen_glue.c`, `.h` | the fixed-shape glue |
| `src/icash_seen_rows.c` | the digest, the sorted table and the folds |
| `src/icash_seen_judge.c` | `icash_seen_open`, `_same`, `_copies` |
| `tests/` | the folds, the limits, the full pull and the digest |
