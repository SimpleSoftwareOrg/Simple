# disk_look

Pure package that picks which folders `factory-disk watch` measures next and writes its `LIST` text.
It has no events, no clock, no memory of its own, and does no I/O.
It reads `disk_book` without changing it.

## Interface

- `disk_look_plan`: 12 bytes (`items`, `waiting`, `hurry`, `root`, `reserved[2]`).
- `disk_look_fell(root, now_us)`: true when an active readable root lost at least 10 GiB since a mark at most 60 minutes old.
- `disk_look_write(ask, into, plan)`: writes the `LIST` into `into` and fills `plan`. `ask` holds the table, the two times and room for 32 `disk_book_due_item`, which the caller lends.
- When a pointer is missing or `into` has less than `DISK_LOOK_TEXT_MAX` bytes left, `disk_look_write` returns false and writes nothing.

## Decision numbers

| Decision | Constant | Value |
|---|---|---|
| Normal items | `DISK_LOOK_ITEMS` | 32 |
| Hurry or overdue `-now` items | `DISK_LOOK_HURRY_ITEMS` | 8 |
| Sum of limits | `DISK_LOOK_SUM_S` | 1,800 s |
| Default watch seconds | `DISK_LOOK_SECONDS` | 900 s |
| Text room | `DISK_LOOK_TEXT_MAX` | 1,024 bytes |
| Whole-read limit | `ceil(4 * took_ms / 1000)` | 60 s minimum, 1,800 s maximum |
| Other-row limit | `disk_book_due` formula | 300 s minimum, 1,800 s maximum |
| Overdue age | `now_us - last_read_us` | 24 h (`86,400` s) |
| Hurry drop | `mark_free - free` | 10 GiB (`10,737,418,240` bytes) |
| Hurry mark age | `now_us - mark_us` | 60 minutes (`3,600` s) |

## Rules

- Each list item is `ROOT-NUMBER-LIMIT` or `ROOT-NUMBER-LIMIT-now`, joined by `.`.
- `ROOT` is 0 to 7. `NUMBER` is 16 lower-case hex digits. `LIMIT` is decimal seconds.
- When no folder is due and no hurry look applies, the list is `none` and `items` is 0.
- Normal order matches `disk_book_due`.
- A folder read whole uses four times its last reading time in seconds, rounded up, at least 60.
- Every other folder uses the limit from `disk_book_due`.
- No item limit is over 1,800 s.
- The limits of one list add up to at most 1,800 s.
- An item that does not fit is skipped, and later items are still tried.
- The first item is always kept.
- If `last_read_us` is above 0 and at least 24 hours old, the first 8 normal items end in `-now`.
- If `last_read_us` is 0, no `-now` suffix is added.
- A root fell when it is active and readable, `mark_free` is above 0, `mark_us` is not in the future, the mark is at most 60 minutes old, and `free` is at least 10 GiB below `mark_free`.
- When any root fell, the look is a hurry look for the root that lost most. Equal loss picks the lower root number.
- A hurry look picks only folders of that root, at most 8, all with `-now`, ignoring due time.
- Folders read after `mark_us` are left out. If none is left, the look falls back to a normal look.
- Hurry order is largest `|bytes - base_bytes|`, then larger `bytes`, then lower row index.
- A never-read folder counts as difference 0 and size 0.
- In a hurry look, `waiting` counts the remaining eligible folders of that root.
- In a normal look, `waiting` counts the remaining due folders.
- All subtractions avoid wrap and signed overflow.

## The gap of the hurry look

It goes by what is known: the folders that moved before come first, then the large ones. A small folder that never moved before is asked for only in one of the next looks, 8 folders at a time. A folder that was read shortly before the fall counts as read after the mark, since a mark can be 30 to 60 minutes older than the fall; it is read again when it is due.
