# switches library catalog

The `switches` library catalog (`EV_SCOPE_LIBRARY`): which feature switches the program has, and who set one to what. It defines no
kind numbers. Both entries are external and consumed, and are kept for ever: a field never changes, a new event comes at the end.
A library's name stands in front of its entries (`lib/rt/evcat` refuses others): `switch.set` of the plan is `switches.set` here.

| Index | Entry | In the plan | Bytes | Behind it |
|---|---|---|---|---|
| 0 | `switches.declared` | `switch.declared` | 8 | 0 to 128 rows of 216 bytes: the whole table of the code |
| 1 | `switches.set` | `switch.set` | 32 | the name, 1 to 48 bytes |

| Entry | Fields |
|---|---|
| `declared` | 0 `count` u16, 0 to 128; 2 `spare_code` u16; 4 `spare_number` u32 |
| its row | 0 `name` char[48]; 48 `about` char[160]; 208 `name_bytes` u16, 1 to 48; 210 `about_bytes` u16, 1 to 160; 212 `starts` u8, 1 off, 2 on; 213 `spare_byte` u8; 214 `spare_code` u16 |
| `set` | 0 `question` u64; 8 `customer` u64; 16 `set_by` u32; 20 `value` u32; 24 `state` u8, 1 to 5; 25 `property` u8, 0 to 3; 26 `name_bytes` u16, 1 to 48; 28 `spare_number` u32 |

- **One `declared` holds the whole table**, not one switch each. A handler may send at most 64 events of one kind, and there may be 128
  switches. And only the whole table says which switch is absent.
- **The spare fields** are plain fields with the range 0 to 0. A later version may widen the range and give them a meaning; reserved bytes could
  never get one. No other field was needed: that a switch is absent, and since when, follows from the tables and the heads of their events.
- `question` is the number of the question or act the setting comes from, `set_by` the person who set it, 0 for nobody.
- `state` and what it needs. A field that is not named is not read:

| `state` | Reach | Needs |
|---|---|---|
| 1 | off | |
| 2 | one person | `customer`, not 0 |
| 3 | one property, for example a country | `property`, and `value`, not 0 |
| 4 | a share | `value`, 1 to 10,000: 1,000 are 10% |
| 5 | all | |

`lib/rt/evcat` checks the ranges; whether one field fits another is asked at `switches_may_set`.

## The book (`switches_book.h`, target `:book`)

The state, its folds and all readings, as plain functions. They lie here because a module may use only the catalog of another module.
`switches_book` (35,856 bytes) holds 128 entries of 280 bytes, declared and absent ones together (`absent`, `absent_us`, `absent_seq`). State types are not part of the lock.

| Function | Answer |
|---|---|
| `switches_on(book, name, known)` | yes or no for this customer with his properties; no for an unknown or absent switch |
| `switches_may_set(book, event, name)` | whether a `switches.set` will be taken, or why not. The caller asks before he sends it |
| `switches_list(book, list, room)` | every entry with its setting, the absent ones too (`absent` true): the list for a page, where a person can turn one off |
| `switches_for(book, asker, list, room)` | the switches on for this one person only: name, sentence, and how far the next step goes when the asker knows it |
| `switches_to_take_out(book, now, list, room)` | the declared switches fully on for 90 days or longer: they can leave the code |
| `switches_find(book, name)` | the whole entry, also who set it and when; an absent one too, with `absent` true |
| `switches_table_good(table)` | whether the table in the code can be declared: 0 to 128 rows, no name twice, no text empty or too long |
| `switches_book_on_declared`, `switches_book_on_set` | the folds |

- **Never set:** the declared state, for everybody.
- **One person:** he and nobody else. **An event without a customer number gets the declared state**, also at one property and a share.
- **Each reach keeps the smaller ones.** The person stays when a country begins, both stay when a share begins. A share that grows takes nobody
  out: the choice is that of `lib/ds/relroute`, with a hash of the switch's name as its `release`. So two copies of the book give the
  same answers, and the same people are chosen when a switch goes off and on again.
- **A smaller reach is an order to take back.** One person after a share leaves this person only; off forgets everybody.
- **A `set` for an unknown name, or without what its state needs, changes nothing** and is counted in `refused`.
- **A switch that is not in the table of one start is absent, not forgotten.** Its entry stays with setting, person, country, share and times.
  It answers no, and only `switches_list` and `switches_find` show it, marked absent. When a table names it again, it stands as before.
- **An absent switch can be turned off, nothing else.** Off stands when a table names it again, so a feature that made trouble does not come back
  with the next step forward. Any other `set` is refused (`SWITCHES_IS_ABSENT`) and counted, because nobody could see its effect.
- **An absent entry goes in two cases only.** After 400 days, at the next `declared` with a known time (an unknown time never counts). Or when a
  declared switch needs its place: declared switches always find room. Then those that were never set go first, any own setting (off, one person,
  a country, a share, all) only after them, and within each group the one absent longest.
- **A lost setting is never silent:** `dropped` counts the own settings that went, in both cases. A page shows it when it is not 0. An entry that
  was never set loses nothing and is not counted.
- "Fully on" is `all`, or never set and declared on. The 90 days begin at the first event with a known time, and again after each break.
  The time a switch was absent does not count; when its length is not known, the 90 days begin again.

## Files

`switches.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/switches/catalog`; `switches_lock_test` holds it to the
catalog. `switches_payload_test` tries the sizes, spare bytes and ranges at their edges, `switches_table_test` the table in the code.
The folds and readings are tested one folder up.
