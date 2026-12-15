# outside.icash seen

What Outside last put to Money for each iCash item, so the menu parser (`icash.parse_menu`) can leave out a row
that has not changed since the last pull. Only `pos.put_item` and `pos.put_item_name` are left out; groups,
categories, `pos.pull_complete`, results and the walk records are emitted as before.

| Part | Content |
|---|---|
| module | `icash.seen`; descriptor `icash_seen_module`; C prefix `icash_seen`; one instance, last in the `icash` subsystem |
| selector | `icash.seen` (`icash_seen_rows`, 12,304 bytes): up to 512 rows of `{pos_id, item digest, name digest}` sorted by `pos_id`, the time of the last full pull, the `full` and `overflow` flags |
| handlers | none; `icash.parse_menu` reads `icash.seen` and `outside.money` and asks `icash_seen_same` and `_copies` |
| folds | `outcall.go`, `icash.pull_again`, `pos.put_item`, `pos.put_item_name`, `pos.pull_complete`, `rt.started` (it changes nothing; kept so the plan is unchanged) |

The module is pure and changes state only in the folds of records (AE1).

## The rules

- A row is left out only when its `pos.put_item` and `pos.put_item_name` digests equal the seen ones, Money holds an
  item at its `pos_id` (in `outside.money`: pulled, not gone, not local), neither a seen row nor such a Money item
  lies between its `prev_pos_id` and its `pos_id`, the listing is sorted, its total is known and at most 512, and
  the pull is not full. Anything else is emitted as before. A put Money rejected for a new item is therefore put again
  at the next pull; a rejected change of a held item comes back at the next full pull.
- A start keeps every row and the time of the last full pull: the table is the fold of the puts the file holds, so
  a restart with the same rows emits none of them. A target that a new build newly routes the puts to (as Trade was)
  gets every row at the first full pull, at most an hour after the last one.
- A full pull: the first listing after a `pull_again`, after an overflow, after a clock that went back,
  and the first listing at least an hour after the end of the last full one. The fold of the `outcall.go` of an items
  listing from `prev_id` 0 decides; the `pos.pull_complete` of a full pull records its time, so a full pull that never
  ended leaves the next one full. A full pull emits every row.
- The folds mirror Money's gone rules (`POS_GONE_PER_PUT` and `POS_GONE_PER_PULL` in `pos_limits.h`, which Money's
  `ITEMS_GONE_PER_PUT` and `ITEMS_GONE_PER_PULL` are): a `pos.put_item` drops at most 6 seen rows between its
  `prev_pos_id` and its `pos_id`, a `pos.pull_complete` with a `count` at most 8 above its `last_pos_id`; one with
  `count` 0 drops nothing, as in Money.
- The parser repeats a put whose gap holds `m` items Money still holds `ceil(m / 6)` times, at most 8
  (`ICASH_SEEN_COPIES_MAX`); a wider gap clears over the next pulls, since such a row is never left out.
- The digest is FNV-1a 64 over the whole put record, reserved bytes included; a change of any single byte changes it.
- A full table sets `overflow`; rows it could not hold are never left out (they are not found), and the next listing
  is full.

## Files

| File | Content |
|---|---|
| `icash_seen.h` | the state, the constants, `icash_seen_view` (the seen rows and `outside.money`) and the queries the parser uses |
| `src/icash_seen_glue.c`, `.h` | the fixed-shape glue |
| `src/icash_seen_rows.c` | the digest, the sorted table and the folds |
| `src/icash_seen_judge.c` | `icash_seen_open`, `_same`, `_copies` and the Money items they count |
| `tests/` | the folds, the limits, the full pull and the digest |
