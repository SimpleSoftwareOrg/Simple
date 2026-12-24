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
| `declared` | 0 `count` u16, 0 to 128; 2 `reserved` u8[6] |
| its row | 0 `name` char[48]; 48 `about` char[160]; 208 `name_bytes` u16, 1 to 48; 210 `about_bytes` u16, 1 to 160; 212 `starts` u8, 1 off, 2 on; 213 `reserved` u8[3] |
| `set` | 0 `question` u64; 8 `customer` u64; 16 `set_by` u32; 20 `value` u32; 24 `state` u8, 1 to 5; 25 `property` u8, 0 to 3; 26 `name_bytes` u16, 1 to 48; 28 `reserved` u8[4] |

- **One `declared` holds the whole table**, not one switch each. A handler may send at most 64 events of one kind, and there may be 128
  switches. And only the whole table says which switch is no longer in the code.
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
`switches_book` (33,800 bytes) holds 128 entries. State types are not part of the lock.

| Function | Answer |
|---|---|
| `switches_on(book, name, known)` | yes or no for this customer with his properties; no for an unknown name |
| `switches_may_set(book, event, name)` | whether a `switches.set` will be taken, or why not. The caller asks before he sends it |
| `switches_for(book, asker, list, room)` | the switches on for this one person only: name, sentence, and how far the next step goes when the asker knows it |
| `switches_to_take_out(book, now, list, room)` | the switches fully on for 90 days or longer: they can leave the code |
| `switches_find(book, name)` | the whole entry, also who set it and when |
| `switches_table_good(table)` | whether the table in the code can be declared: 0 to 128 rows, no name twice, no text empty or too long |
| `switches_book_on_declared`, `switches_book_on_set` | the folds |

- **Never set:** the declared state, for everybody.
- **One person:** he and nobody else. **An event without a customer number gets the declared state**, also at one property and a share.
- **Each reach keeps the smaller ones.** The person stays when a country begins, both stay when a share begins. A share that grows takes nobody
  out: the choice is that of `lib/ds/relroute`, with a hash of the switch's name as its `release`. So two copies of the book give the
  same answers, and the same people are chosen when a switch goes off and on again.
- **A smaller reach is an order to take back.** One person after a share leaves this person only; off forgets everybody.
- **A `set` for an unknown name, or without what its state needs, changes nothing** and is counted in `refused`.
- **A switch that is no longer in the table is forgotten.** When its name comes back it stands as declared, not as it once was set. Going back
  to an older program and forward again does this too.
- "Fully on" is `all`, or never set and declared on. The 90 days begin at the first event with a known time, and again after each break.

## Files

`switches.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/switches/catalog`; `switches_lock_test` holds it to the
catalog. `switches_payload_test` tries the sizes, spare bytes and ranges at their edges, `switches_table_test` the table in the code.
The folds and readings are tested one folder up.
