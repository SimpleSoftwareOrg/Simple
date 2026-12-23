# lib/fmt/diskline

One line format between `factory-disk` and the factory. Pure: no I/O, no allocation, no writable static data.

## Kinds

| Kind | Letter | Fields in order |
|---|---|---|
| `DISKLINE_FREE` | `F` | `root` (0..7), `state` (0 or 2), `free` (u64), `size` (u64), `floor` (u64), `path` |
| `DISKLINE_SIZE` | `S` | `root` (0..7), `state` (0..3), `number` (u64, non-zero), `bytes` (u64), `rebuild` (u64 <= `bytes`), `entries` (u64), `newest_us` (i64 >= 0), `took_ms` (u32), `hidden` (0 or 1), `cut` (0 or 1), `name` |
| `DISKLINE_FOUND` | `N` | `root` (0..7), `number` (u64, non-zero), `hidden` (0 or 1), `cut` (0 or 1), `name` |
| `DISKLINE_GONE` | `G` | `root` (0..7), `number` (u64, non-zero) |
| `DISKLINE_END` | `E` | `root` (0..7: the last root the program was given), `folders` (u32: the S, N and G lines before it), `done` (0 or 1) |

## Line rules

- Each line begins with `dk1 <letter> ` and ends with ` .\n`.
- Fields are printable ASCII separated by one space.
- Decimal numbers have no sign and no leading zeros.
- `number` is exactly 16 lower-case hex digits and never zero.
- A `FREE` line with state 2 (unreadable) has `free` 0 and `size` 0. State 0 (whole) has `size > 0` and `free <= size`. Both states carry `path`.
- A `path` is 1 to 64 bytes, starts with `/`, does not end with `/` unless it is `/` alone, has no NUL or `:`, and has no empty, `.` or `..` part.
- In a `path`, `/` stays as it is; bytes outside `A-Z a-z 0-9 . _ - /` are written `%XX` with upper-case hex.
- Only `FREE` lines use `path` and `path_len`; every other kind must leave them zero.
- `SIZE` states: 0 whole, 1 least by time, 2 least unreadable, 3 least by depth.
- `newest_us` is the newest change below the folder in microseconds since 1970-01-01 UTC, `took_ms` milliseconds, `free`, `size`, `floor`, `bytes` and `rebuild` bytes.
- A `FOUND` line names a folder that was seen but not read yet.
- A hidden folder has `hidden` 1, `cut` 0, length 0, and wire token `-`.
- A shown name is 1 to 48 bytes without NUL or `/`, and never `.` or `..`.
- Bytes outside `A-Z a-z 0-9 . _ -` are written `%XX` with upper-case hex. A lone `-` is written `%2D`.
- The longest `FREE` line is 266 bytes. The longest valid line is 272 bytes including its line feed (`DISKLINE_MAX`).

## Functions

- `diskline_write` checks all rules and writes nothing if a value is invalid or the buffer lacks room.
- `diskline_read` accepts only exact output of `diskline_write` with its line feed; on false it zeroes `line`.
- `diskline_next` slices one line with its line feed from `rest`, or the tail if none is present.
