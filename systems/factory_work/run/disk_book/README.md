# disk_book

Pure table of disk root space and folder sizes, folded from `run.disk.free`, `run.disk.size`, and `run.disk.same`.
It does no I/O, allocates nothing, holds no writable static data, and never reads a clock or a setting.
Every time comes from `ev_head.time_us` or the caller's `now_us` parameter.

## Layout and sizes

| Type | Size | Notes |
|---|---|---|
| `disk_book_root` | 136 bytes | Path up to 64 bytes, space values, level, two mark points, 4-byte named pad |
| `disk_book_row` | 136 bytes | Size fields, base fields, name up to 48 bytes, flags, 1-byte named pad |
| `disk_book_due_item` | 16 bytes | `{number, limit_s, root}`, 3-byte named pad |
| `disk_book` | 35,920 bytes | Counters (`used`, `full`, `odd`), 8 roots, 256 rows |

## Files

- `src/disk_book_fold.c`: `disk_book_init`, `disk_book_find`, `disk_book_on_free`, `disk_book_on_size`, `disk_book_on_same`, each for a whole payload, and `disk_book_take_free`, `disk_book_take_size`, `disk_book_take_same` for a record and its tail apart.
- `src/disk_book_news.c`: `disk_book_news`, `disk_book_changed`, `disk_book_free_news`, and shared safe math helpers.
- `src/disk_book_level.c`: `disk_book_left_s`, `disk_book_level`, and exact 128-bit multiply/divide helpers.
- `src/disk_book_due.c`: `disk_book_due` and `disk_book_growth`.

## Decision numbers

| Decision | Constant | Value |
|---|---|---|
| Size news | Minimum byte move | 256 MiB (`268,435,456` bytes) |
| Size news | Minimum share of larger size | 5 % (exact integer check) |
| Free news | Minimum free-space move | 1 GiB (`1,073,741,824` bytes) |
| Marks | Shift interval | 30 minutes (`1,800` s) |
| Level | Warning space margin | `floor + floor / 4` (saturating) |
| Level | Warning fall horizon | 60 minutes or less (`3,600` s) |
| Level | Minimum fall history | 10 minutes (`600` s) |
| Level | Clear to 0 space margin | `floor + floor / 4 + 1 GiB` (saturating) |
| Level | Clear to 0 fall horizon | More than 90 minutes (`5,400` s) |
| Level | Clear from 2 to 1 margin | `floor + 1 GiB` (saturating) |
| Due | Maximum returned items | 32 |
| Due | Roots 0 to 2 interval | 1 hour (`3,600` s) |
| Due | Changed by 5 % from base | 6 hours (`21,600` s) |
| Due | All other rows | 24 hours (`86,400` s) |
| Due | Limit multiplier | `2 * took_ms / 1,000` |
| Due | Limit bounds | 300 s minimum, 2,400 s maximum |
| Base | Rollover age | 24 hours (`86,400` s) |
| Growth | Minimum elapsed age | 1 hour (`3,600` s) |
| Table | Roots / rows | 8 roots / 256 rows |

## Key rules

- Backwards times produce age 0 and never underflow.
- A free record with a new path empties the old rows of that place, and any other place holding that path.
- A free record with state gone empties the place and its rows.
- A free record of an unreadable root changes only its state, level and time: the last known free space and the marks stay.
- `disk_book_due` takes folders never read and folders read before in turn, so that many new short-lived ones cannot push the known ones aside. Within each kind the longest unread goes first.
- Folders of a place that is gone or cannot be read are never due, so they cannot fill the list of the other places.
- A mark is a value that was true at its time. After 60 minutes or more without a shift, the last recorded free space counts as true until 30 minutes ago, because no record means no move of 1 GiB. After a stop of the factory this may warn too early; that is the safe side.
- A `run.disk.size` with state `FOUND` for a known row replaces `name`, `name_bytes`, `hidden`, `cut`, `label`, `reason`, and `run_id` from the record, and leaves all other fields (sizes, times, state, and base) as they are.
- `run.disk.same` for a folder that was never read is odd and changes nothing.
- Odd records increment `odd`; an odd size record naming an existing row sets its label to unknown with reason 0.
- All arithmetic is safe up to `UINT64_MAX`.
