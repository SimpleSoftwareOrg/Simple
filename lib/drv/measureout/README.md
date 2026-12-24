# measureout: hand measurements to the collector without ever waiting

A program says what it measured; the collector on the same machine gets it over a Unix socket. When the collector is slow, gone or broken,
the program does not notice. **R4: Measuring never delays the program that is measured.** All memory is the caller's.

## measureout

| Call | Does |
|---|---|
| `measureout_init` | takes the settings. False: they do not fit, and measuring stays off; the program goes on and may call everything below |
| `measureout_say` | copies one record into the buffer and returns. No system call |
| `measureout_turn` | connects if it is time, and sends what the socket takes at once. Give it a monotonic clock in ms, about once a second or more often |
| `measureout_close` | closes the connection. What still waits is gone, so call `measureout_turn` before it |

- **Place.** `measureout_place` (`/run/measure/sources.sock`) is the default for every program, so an application measures as soon as a
  collector listens there. Whoever installs the collector makes the folder. `settings.place` names another place, `settings.off` turns
  measuring off: nothing connects and nothing is counted. The text of the place and the buffer must live as long as the `measureout`.
- **No collector:** the first turn tries at once, then after 1, 2, 4 ... 32 s, then each 60 s. After a broken connection it begins again with 1 s.
- **After each new connection** the `measure.source` record of the settings goes first, unchanged. A frame that was cut off by a break is
  sent again whole, after it. Only this one source is told again: a program that speaks for several uses one `measureout` for each.
- **Buffer.** The caller gives it, `MEASUREOUT_BUFFER_BYTES` (64 KiB) is the usual size, `MEASUREOUT_BUFFER_LEAST` (512) the smallest. When it is
  full the new record is dropped, so without a collector the oldest records stay.
- **Dropped records are counted.** `measure.lost` tells the number, in the place of the hole, as soon as there is room for it; its time is that
  of the last dropped record. A record that `measureframe_write` refuses counts too. `out.dropped_total` is the number since the start.
- What the socket has taken counts as handed over. When the collector dies before it has read that, those records are missing and in no `lost`.
- The socket is `lib/io/qmp`, a client of a Unix socket that makes one attempt for each call and never waits.

## measureframe

Writes one frame and takes one apart. Pure. The collector reads with it what a program sent.

| Offset | Bytes | Field |
|---|---|---|
| 0 | 4 | length of the whole frame, these 16 bytes included; at most 472 |
| 4 | 2 | entry: its place in the catalog `measure` |
| 6 | 2 | zero |
| 8 | 8 | time of the record in microseconds, on the clock of the source: the time in the head of the event |
| 16 | length - 16 | body: the entry's record, as `lib/mod/measure/catalog` has it |

Numbers are little-endian. The refusals are `MEASUREFRAME_LENGTH`, `_ZERO`, `_ENTRY` (an entry of any other catalog) and `_BODY` (`evcat_layout` or
`evcat_values` says no). After a refusal `measureframe_read` leaves an empty record, and `measureframe_write` a length of 0 and an untouched
frame. The body that was read points into the frame and may lie at any address: copy it into its struct. One field is not checked against
another; the reader does that, as the catalog's README says.

Not here: the collector, collecting a frame from pieces, reading a clock, what is measured.

## Tests

`measureframe_test` has the smallest and the largest record of each entry and each refusal. `measureframe_fuzz` takes any bytes apart; what is
accepted is written back to the same bytes. `measureout_test` and `measureout_break_test` use a made-up collector that checks each frame, number and
hole: it takes nothing, a few bytes, starts late, and dies after every single byte, also twice. A small record that follows a dropped large
one finds each number of free bytes up to the one where it fits. `measureout_real_test` uses real sockets.
