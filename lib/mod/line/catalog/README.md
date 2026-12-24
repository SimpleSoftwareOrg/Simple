# `line` catalog

The events of a lasting line between a small helper program and the application. `lib/drv/linelink` is the driver.

| Entry | Fixed | Fields | Who writes it |
|---|---|---|---|
| `line.opened` | 8 B | `connection` | the driver |
| `line.in` | 16 B and the text | `number`, `connection`, `length` (0 to 16,384) | the driver |
| `line.out` | 16 B and the text | the same | the application |
| `line.closed` | 8 B | `connection`, `reason` | the driver |
| `line.taken` | 16 B | `number`, `connection` | the driver |
| `line.refused` | 16 B | `number`, `connection`, `reason` | the driver |

- `connection` is a fixed place, 1 to 4. It belongs to a helper and stays the same over cuts and restarts.
- `number` counts the lines of one place in one direction: 1, 2, 3 and so on, for ever. Who emits `line.out` counts them.
- `line.taken`: the helper has all lines up to `number`.
- `line.refused`: a `line.out` was not kept, and none after it. `number` is the one that has to come next: emit again from there when
  this event comes. Reason 1: 256 lines waited already. The event comes when there is room for one line or more, so not while the
  helper is away. Reason 2: the number was not the next one. The event comes at once.
- `line.closed`, reasons: 1 the connection is gone, 2 the helper did not read for 10 s, 3 a line over 16,384 bytes, 4 not
  understood, 5 the counts of the two sides do not fit, 6 another connection took the place.
- A text is any bytes. What it means is not decided here.

`linebook_book.h` (target `book`) is the state that `line.linebook` folds from these events, with its folds. It is here because a
driver may read a catalog but not a module.

After any change: `python3 -I -B tools/evlock.py --root . write lib/mod/line/catalog > lib/mod/line/catalog/line.lock`. An entry that
has shipped never changes.
