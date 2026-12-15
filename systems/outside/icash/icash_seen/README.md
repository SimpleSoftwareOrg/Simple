# outside.icash seen

What Outside last put to Money for each iCash item, group and category, so the menu parser (`icash.parse_menu`) can
leave out a row that has not changed. Left out are `pos.put_item`, `pos.put_item_name`, `pos.put_group`,
`pos.put_category_name` and `pos.put_category`; `pos.pull_complete`, `pos.categories_complete`, results and the walk
records are always emitted.

| Part | Content |
|---|---|
| module | `icash.seen`; descriptor `icash_seen_module`; C prefix `icash_seen`; one instance, last in the `icash` subsystem |
| selector | `icash.seen` (`icash_seen_rows`, 26,664 bytes): up to 512 item rows sorted by `pos_id`, up to 128 group rows sorted by group, the times of the last full listings, the `full`, `groups_full` and `overflow` flags, the `readers` number and the page being answered |
| handlers | none; `icash.parse_menu` reads `icash.seen` and `outside.money` and asks `icash_seen_same`, `icash_seen_group_told`, `icash_seen_category_same` and `icash_seen_copies` |
| folds | `outcall.go`, `outcall.result`, `icash.pull_again`, the seven `pos` puts above, `pos.item_set`, `pos.change_applied`, `rt.started` (it changes nothing; kept so the plan is unchanged) |
| slot | `sync.run_wanted` (fold only) |

The module is pure and changes state only in the folds of records (AE1).

## The rules

- **An item** is left out only when its `pos.put_item` and `pos.put_item_name` digests equal the seen ones, neither a
  seen row nor an item Money holds (in `outside.money`: pulled, not gone, not local) lies between its `prev_pos_id` and
  its `pos_id`, the listing is sorted, its total is known and at most 512, and the listing is not full.
- **A category** is left out only when both its digests equal the seen ones, no category Money holds lies between its
  `prev_group` and its group, no change of it is waiting (Money judges a waiting change at each listing, so such a
  category is always put), the listing is sorted and not full.
- **A group named by an item** is left out when Money would do nothing with it: the group is a listed category, or Money
  holds exactly this name. Outside a full listing nothing else needs it: only Money reads `pos.put_group`.
- **A row Money refused** is not taken as seen. Money's refusal is not routed here (a known kind newly routed into a
  known system cannot be rolled back), so the row is compared with what Money holds: for a category all its fields in
  `outside.money`; for an item that it is held, and that the last `pos.item_set` of it says what the put says. If they
  differ the row is put again, at most once an hour (`ICASH_SEEN_AGAIN_S`) counted from its last put. After a change of
  our own (`pos.change_applied` with `POS_APPLIED_DONE`) Money holds new values without a `pos.item_set`, so the
  comparison of that item is off until the next one. A refused item name cannot be seen (`pos.item_named` is not routed
  here); Money refuses only a name that is not valid text, and the parser puts none.
- **A full listing** puts every row. Items and categories count apart. Full is the first listing after a `pull_again`, a
  requested sync (`sync.run_wanted` for iCash), an overflow of the item table, a clock that went back, or six hours
  (`ICASH_SEEN_FULL_EVERY_S`) after the end of the last full one. The fold of the `outcall.go` of a listing's first page
  decides; `pos.pull_complete` or `pos.categories_complete` of a full listing records its time, so a full listing that
  never ended leaves the next one full.
- **New readers.** A start keeps every row, and a target that a new build newly routes the puts to starts at the end of
  the file, so it has to be given every row once. The parser writes `ICASH_SEEN_READERS` into the result of each listing
  page (`icash_done.readers`); when it is not the number seen before, the next listing of each kind is full, unless this
  page opened a full one. **Raise the number in the pull request that routes one of the puts to another system**:
  `apps/club/app/tests/club_readers_test.c` pins the number and the systems together. An older build wrote 0.
- The item folds mirror Money's gone rules (`POS_GONE_PER_PUT` and `POS_GONE_PER_PULL` in `pos_limits.h`): a
  `pos.put_item` drops at most 6 seen rows between its `prev_pos_id` and its `pos_id`, a `pos.pull_complete` with a
  `count` at most 8 above its `last_pos_id`; one with `count` 0 drops nothing. The category folds drop every seen row in
  the gap: a row dropped too early is only put once more.
- The parser repeats an item put whose gap holds `m` items Money still holds `ceil(m / 6)` times, at most 8
  (`ICASH_SEEN_COPIES_MAX`); a wider gap clears over the next pulls, since such a row is never left out.
- The digest is FNV-1a 64 over the whole record, reserved bytes included; a change of any single byte changes it.
- A full item table sets `overflow`, and the next listing is full. A group that finds no room in the group table is
  never left out; Money holds at most 64.

## Files

| File | Content |
|---|---|
| `icash_seen.h` | the state, the constants, `icash_seen_view` (the seen rows and `outside.money`) and the queries the parser uses |
| `src/icash_seen_glue.c`, `.h` | the fixed-shape glue |
| `src/icash_seen_rows.c` | the digest, the sorted item table and its folds |
| `src/icash_seen_groups.c` | the group table and its folds |
| `src/icash_seen_held.c` | what Money last said it holds of an item |
| `src/icash_seen_full.c` | when a listing is full: the page, the readers, a requested sync |
| `src/icash_seen_told.c` | `icash_seen_group_told` and `icash_seen_category_same` |
| `src/icash_seen_judge.c` | `icash_seen_open`, `_same`, `_copies` and the Money items they count |
| `tests/` | the folds, the limits, the full pull and the digest |
