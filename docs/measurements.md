# Measurements

A measurement says how something ran: the figures of a machine, how long a step took, when a tap was answered, which button was visible.
An event says what happened. Both have one form, the event of [architecture.md](architecture.md) (head, catalog, lock file), but they lie
in two places.

| | What happened | What was measured |
|---|---|---|
| Entries | the catalogs of the applications | the library catalog `measure`, [`lib/mod/measure/catalog`](../lib/mod/measure/catalog/README.md) |
| Place | the raw event file of the application | files of their own beside it, one for each start of a program and each UTC hour |
| Kept | for ever | until an end date |
| Record of truth | yes: restart and replay read this file and nothing else | **no**: every measurement may be missing, and nothing else changes |

So the event file stays small, and a replay stays exactly the same with and without measuring.

How long each request of a server took is not an entry of `measure` but a row of fixed size in a folder of its own, written by the driver
alone ([`lib/drv/reqtime`](../lib/drv/reqtime/README.md)). Rule R1 holds for it too; `hostsim_times_test` tests it.

## Rules

- **R1. A measurement is never written to the raw event file of an application.** No application has an entry of `measure` as input, emit
  or route. `tools/measure/apart` tests this for every declared application.
- **R2. A decision made from a measurement is an ordinary event.** A module that decides on a measurement stores the decision together
  with the numbers it used. The measurement itself goes at its end date; the reason for the decision stays.
- **R3. Use and trace share no number.** The trace (`tap`, `wire`, `step`) follows one press through the system. Use (`visit`, `seen`,
  `trouble`) says which screens and elements people see and need. A press number stands only in the trace, the random number of a visit only
  in use. Times of use are rounded to the minute, those of a tap to the second; the four times since finger down inside a `tap` are lengths
  and are not rounded. `measure_groups_test` compares the names of the fields.

A measurement holds numbers, codes, names of screens and elements, and names of programs. It has no field for a text that a person typed.

## Kept how long

| What | Entries | Kept |
|---|---|---|
| Raw files on the machine that measures | all, also `source`, `count`, `lost` and `closed` | 48 hours |
| Figures of a machine, each second | `machine` | 14 days |
| Figures of a machine, each minute | made from `machine` | 731 days |
| Steps, wires and taps | `step`, `wire`, `tap` | 14 days; slow ones, failed ones and 1 of 100 for 90 days |
| Use | `visit`, `seen`, `trouble` | 30 days; sums without a visit number or a mark stay longer |

The raw files are one for each start of a program and each UTC hour. The hourly sums made from `source`, `count`, `lost` and `closed` follow
the same times as the other sums. These are the defaults that the programs which store measurements start from. A raw row goes only after
what is made from it was stored and read back. After its end date a measurement cannot be made again.

## The list of names

A device sends no names of screens and elements, only a number made from each name. The list of the build turns the numbers into names again.
A number that is not on the list becomes `other`, so a name that a program made from data is neither sent nor stored.

The list is ASCII text. Each line ends with a line feed. The first line is `names 1`. Then comes one line for each element, sorted by the
bytes of screen and element, each pair once, with seven fields and a tab between them:

| Field | Form | Example |
|---|---|---|
| screen | identifier of the screen, 1 to 48 bytes, no digits | `counts` |
| its number | FNV-1a, 32 bits, 8 lowercase hexadecimal digits | `59ffbb85` |
| element | identifier of the element, 1 to 48 bytes, no digits | `plus` |
| its number | the same form | `c4adc675` |
| type | name of the component | `Button` |
| can be pressed | `yes` or `no` | `yes` |
| source folder | folder of the screen in the repository | `systems/demo_tally` |

- FNV-1a starts with 2166136261. For each byte of the identifier: exclusive or with the byte, then times 16777619, modulo 2^32. The number of
  `foobar` is `bf9cf968`.
- An identifier with a digit is refused, because a name that was built may hold data. The rows of a list count once, as their template.
- Two screens with one number, or two elements of one screen with one number, make the list invalid.
- One list belongs to each build, so the measurements of an old version can still be read.
