# switches library catalog

The `switches` library catalog (`EV_SCOPE_LIBRARY`): which feature switches the program has, and who set one to what. It defines no
kind numbers. Both entries are external and consumed, and are kept for ever: a field never changes, a new event comes at the end.
A library's name stands in front of its entries (`lib/rt/evcat` refuses others): `switch.set` of the plan is `switches.set` here.

| Index | Entry | In the plan | Bytes | Behind it |
|---|---|---|---|---|
| 0 | `switches.declared` | `switch.declared` | 8 | 0 to 128 rows of 216 bytes: the whole table of the code |
| 1 | `switches.set` | `switch.set` | 40 | the name, 1 to 48 bytes |

| Entry | Fields |
|---|---|
| `declared` | 0 `count` u16, 0 to 128; 2 `spare_code` u16; 4 `spare_number` u32 |
| its row | 0 `name` char[48]; 48 `about` char[160]; 208 `name_bytes` u16, 1 to 48; 210 `about_bytes` u16, 1 to 160; 212 `starts` u8, 1 off, 2 on; 213 `spare_byte` u8; 214 `spare_code` u16 |
| `set` | 0 `question` u64; 8 `customer` u64; 16 `set_by` u32; 20 `value` u32; 24 `state` u8, 1 to 5; 25 `property` u8, 0 to 3; 26 `name_bytes` u16, 1 to 48; 28 `after_order` u32; 32 `reason` u16, 0 for now; 34 `spare_code` u16; 36 `spare_number` u32 |

- **One `declared` holds the whole table**, not one switch each. A handler may send at most 64 events of one kind, and there may be 128
  switches. And only the whole table says which switch is absent.
- **The spare fields** are plain fields with the range 0 to 0. A later version may widen the range and give them a meaning; reserved bytes could
  never get one. No other field was needed: that a switch is absent, and since when, follows from the tables and the heads of their events.
- `after_order` is the number of the last order for this switch that the sender saw, 0 when there was none (see below).
- `reason` is 0 for now. Later it says why: a person, a figure that got worse, and so on.
- `question` is the number of the question or act the setting comes from, 0 when there was none, `set_by` the person who set it, 0 for nobody.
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
`switches_book` (36,936 bytes) holds 128 entries of 288 bytes, declared and absent ones together (`absent`, `absent_us`, `absent_seq`). State types are not part of the lock.

| Function | Answer |
|---|---|
| `switches_on(book, name, known)` | yes or no for this customer with his properties; no for an unknown or absent switch |
| `switches_may_set(book, event, name)` | whether a `switches.set` will be taken, or why not. The caller asks before he sends it |
| `switches_list(book, list, room)` | every entry with its setting and its `order`, the absent ones too (`absent` true): the list for a page, where a person can turn one off |
| `switches_for(book, asker, list, room)` | the switches on for this one person only: name, sentence, `order`, and how far the next step goes when the asker knows it |
| `switches_to_take_out(book, now, list, room)` | the declared switches fully on for 90 days or longer: they can leave the code |
| `switches_last_dropped(book)` | the name of the last own setting that went; empty when none did |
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
- **An own setting (off, one person, a country, a share, all) never goes by age,** whatever the clocks say. It goes only when a declared switch
  needs its place: declared switches always find room. Then the absent ones that were never set go first, own settings only after them, and
  within each group the one that was left alone longest: since it became absent, or since it was turned off while absent (`absent_seq`).
- An absent entry that was never set goes after 400 days, at the next `declared` with a known time. Nothing is lost with it.
- **A lost setting is never silent:** `dropped` counts them, and `switches_last_dropped` names the last one. A page shows both when `dropped` is not 0.
- **One person, one country.** A second person or a second country takes the place of the first. A team can come later as a state of its own.
- "Fully on" is `all`, or never set and declared on. The 90 days begin at the first event with a known time, and again after each break.
  The time a switch was absent does not count; when its length is not known, the 90 days begin again.

## Who changes a switch says what he saw

Each order that is taken gets a number in the book, one row of numbers for all switches, so none is given twice. The entry keeps its last one as
`order`. The sender puts the `order` he read into `after_order`.

- Every `set` except off is refused when `after_order` is not the present `order` (`SWITCHES_OUT_OF_DATE`), and counted in `refused`. So an order
  to grow that was sent before *off* and arrives after it changes nothing. Of two people who change at once, the second one is told; he reads
  again and decides again.
- **Off always counts,** whatever it saw.
- **Whoever grows a share by a timer** reads `order` when he decides, sends it, and does not send again by himself after a refusal: somebody
  changed the switch, and that order wins.
- The numbers follow from the events, so a second copy of the book has the same ones only when it folds both events from the first one on.

## Files

`switches.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/switches/catalog`; `switches_lock_test` holds it to the
catalog. `switches_payload_test` tries the sizes, spare bytes and ranges at their edges, `switches_table_test` the table in the code.
The folds and readings are tested one folder up.
