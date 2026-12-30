# lib/ds/explorepick

Which app is explored next, and with which seed. Pure: whole numbers, no memory of its own, no clock. The table, at most
1,024 rows, belongs to the caller.

- `explorepick_next(table, draw)` for each piece before it starts. It answers with the place of a row, the number of the
  piece and the seed, and counts `next_piece` of that row up.
- `explorepick_ended(row, result)` when a piece is over. A result may also be the sum of many pieces.
- `explorepick_renew(row, version)` when the app, or the program that shows its screens, has changed.

| Rank | Meaning |
|---|---|
| 1 `EXPLOREPICK_CHANGED` | code that changed today |
| 2 `EXPLOREPICK_RELEASING` | a version on its way to release |
| 3 `EXPLOREPICK_LIVE` | what runs in production |
| 4 `EXPLOREPICK_REST` | the rest, and every number that is no rank |

**Which row**
- The best rank with a fresh row comes first. Inside a rank the weight decides; weight 0 counts as 1.
- A row is dull from 20 pieces without anything new. When all rows are dull, all share by weight, whatever their rank.
- One draw in ten goes to any row, each with the same chance, so a light dull row is not forgotten.
- A paused row is never chosen. No row, only paused rows or more than 1,024 rows: `found` is false and no row changes.
- `draw` must be 64 random bits. A draw that counts up gives a pattern.

**What a piece gave**
- Only `new_things` makes a row fresh, not `finds`: a known fault is found again and again. The caller compares with
  everything earlier pieces saw of this version.
- `pieces` 0 with `dropped` 1 is a dropped piece. Only `dropped` changes, whatever else the result says.
- A result of another version is refused with false and changes nothing.
- A new version sets the five counts (`pieces`, `dull_pieces`, `dropped`, `steps`, `finds`) to 0 and keeps `next_piece`:
  a release that goes back gets its old version again, and its old seeds must not come a second time.
- Counts stop at the largest number.

**Seeds**
- 1 to 999,999,999: the fuzz script takes at most 9 digits, JUI's explorer keeps only 32 bits, and 0 means "make one
  yourself" to a fuzzer.
- They depend on `number`, `version` and the number of the piece. For one row and one version 999,999,999 numbers in a row
  give different seeds; then they repeat.
- Several pieces may run at once, because `explorepick_next` gives out the numbers. A dropped piece has used up its own.
- Two machines use the same table with other numbers: machine 0 begins with `next_piece` 0, machine 1 with 1,000,000 and so
  on. A million numbers last five days when 128 pieces of a full minute run at once. Shorter and dropped pieces use them up
  sooner. The caller writes the start of a new range into `next_piece` in time; nothing here watches the end of a range.

`kind` is only carried for the caller. The weight will later come from how many people use an app. Pointers must not be
NULL; only `rows` may be when `count` is 0.

`tests/explorepick_test.c` covers each rule at its edge, and 100,000 seeds of 4 machines. `tests/explorepick_fuzz.c`
compares every order with a second plain computation.
