# `line` catalog

The events of a lasting line between a small helper program and the application. `lib/drv/linelink` is the driver.

| Entry | Fixed | Fields | Who writes it |
|---|---|---|---|
| `line.opened` | 16 B | `heard` (from 0), `connection` | the driver |
| `line.in` | 24 B and the text | `number`, `connection`, `length` (0 to 16,384), `form` (0) | the driver |
| `line.out` | 24 B and the text | the same | the application |
| `line.closed` | 8 B | `connection`, `reason` | the driver |
| `line.taken` | 16 B | `number`, `connection` | the driver |
| `line.refused` | 16 B | `number`, `connection`, `reason` | the driver |

- `connection` is a fixed place, 1 to 4. It belongs to a helper and stays the same over cuts and restarts.
- `number` counts the lines of one place in one direction: 1, 2, 3 and so on, for ever.
- **One module of an application counts the numbers of `line.out` on a line.** Two that count apart give the same number twice, and the
  second line is refused with reason 2. Every other module that has something to say hands its text to this one.
- `line.opened`: a helper has greeted. `heard` is the number in its greeting, the last line it says it has printed; 0 when it knows of
  none. **What is above `heard` is not known to have arrived**, also when a `line.taken` came before: the helper can take a line and die
  before anybody sees it. Who sends again: the driver, by itself, with the old numbers, as far as the line is one of the last 256.
  An older one is gone from the state. The module that counts the numbers sees this in `heard` and says it again with a new number, when
  it still matters.
- `line.taken`: the helper has all lines up to `number`, until a `line.opened` with a smaller `heard`.
- `form` says what the bytes of the text are: 0 plain, and nothing else for now. A sealed text will get a number here and never a marker
  in the text, because whoever writes a text could forge the marker.
- `line.refused`: a `line.out` was not kept, and none after it. `number` is the one that has to come next: emit again from there when
  this event comes. Reason 1: 256 lines waited already. The event comes when there is room for one line or more, so not while the
  helper is away. Reason 2: the number was not the next one. The event comes at once.
- `line.closed`, reasons: 1 the connection is gone, 2 the helper did not read for 10 s, 3 a line over 16,384 bytes, 4 not
  understood, 5 the counts of the two sides do not fit, 6 another connection took the place.
- A text is any bytes. What it means is not decided here.
- A field `spare`, `spare_byte` or `spare_code` is a plain field with the range 0 to 0. Its range can grow and give it a meaning; its
  name and place stay. No field is reserved: such a field could never be used.

`linebook_book.h` (target `book`) is the state that `line.linebook` folds from these events, with its folds. It is here because a
driver may read a catalog but not a module.

After any change: `python3 -I -B tools/evlock.py --root . write lib/mod/line/catalog > lib/mod/line/catalog/line.lock`. An entry that
has shipped never changes.
