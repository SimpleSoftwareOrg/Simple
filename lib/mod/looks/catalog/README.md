# looks library catalog

The `looks` library catalog (`EV_SCOPE_LIBRARY`): who wants to open protected content, and what was noted before it was shown. It defines no
kind numbers; an application gives them. Both entries are external and consumed: the system that asks is another one, and systems meet
only through events. They are kept for ever: a field never changes, a range only grows, a new event comes at the end.

**No event has a field for the content, or for a name:** people are numbers here.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others): `look.asked` of the plan is `looks.asked` here.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `looks.asked` | `look.asked` | 32 |  | the system that holds the content |
| 1 | `looks.noted` | `look.noted` | 40 |  | the module `looks`, before anything is shown |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `asked` | 0 `tap` u64; 8 `event` u64, 1 to 2^63 - 1; 16 `person` u32; 20 `system` u16, 1 to 16; 22 `kind` u16, 0 to 65,534; 24 `why` u8, 1 to 3; 25 `asker_class` u8, 1 to 3; 26 `reserved` u8[6] |
| `noted` | 0 `asked` u64, 1 to 2^63 - 1; 8 `tap` u64; 16 `event` u64, 1 to 2^63 - 1; 24 `person` u32; 28 `system` u16, 1 to 16; 30 `kind` u16, 0 to 65,534; 32 `why` u8, 1 to 3; 33 `answer` u8, 1 to 3; 34 `reserved` u8[6] |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated.
- `event`, `system` and `kind` name what is to be opened: the number of the event in its system, the system (1 to 16) and the kind of the
  event. `tap` is the number that the device gave the tap, 0 when there was none.
- `person` is who looks, 0 for an agent or a machine without a person. `asker_class` has the numbers of `lib/mod/acts/catalog`: 1 person, 2
  agent, 3 machine.
- `why`: 1 a find, 2 a complaint, 3 a check.
- `asked` in `noted` is the number of its `looks.asked`; the other fields are repeated from there. `answer`: 1 opened, 2 shape only (length
  and kind), 3 refused.

`lib/rt/evcat` checks the ranges. It cannot check one event against another.

## Files

`looks.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/looks/catalog`; `looks_lock_test` holds it to the catalog.
`looks_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range at its edges.
