# advicebook library catalog

The `advicebook` library catalog (`EV_SCOPE_LIBRARY`): what was proposed to a person, and what he answered. It defines no kind numbers. Every
entry is external and consumed, and is kept for ever: a field never changes, a range only grows, a new event comes at the end. A library's name
stands in front of its entries (`lib/rt/evcat` refuses others): `advice.made` of the plan is `advicebook.made` here.

| Index | Entry | Bytes | Behind it | Who sends it |
|---|---|---|---|---|
| 0 | `advicebook.found` | 64 | names and sentence, at most 512 | the program that proposes |
| 1 | `advicebook.made` | 80 | the same | `advicebook.keep` |
| 2 | `advicebook.answered` | 32 | | the page or tool, for a person |
| 3 | `advicebook.gone` | 32 | | the program that proposes |

| Entry | Fields |
|---|---|
| `found` | the figures, below |
| `made` | 0 `number` u64, the number of the `found` event; 8 `digest` u64; 16 the figures |
| `answered` | 0 `number` u64; 8 `person` u32, not 0; 12 `answer` u8: 1 make a request, 2 rare but needed, 3 not now; 13 to 31 spare |
| `gone` | 0 `number` u64; 8 `why` u8: 1 the element is gone, 2 it is used now; 9 to 31 spare |

| Figure, place in it | Meaning |
|---|---|
| 0 `opens`, 4 `sessions` u32 | how often the screen was opened, in how many sessions |
| 8 `uses` u32, 33 `uses_known` u8 | 1: counted; 2: only "rare" is known, and then `uses` is 0 |
| 12 `most_people_on_one_day` u32, 34 `people_known` u8 | see below. 1: counted; 2: fewer than 5; 3: not counted |
| 16 `first_day`, 20 `last_day` u32 | the days looked at, both included, counted from 1 January 1970 |
| 24 `days_used` u16 | on how many of these days it was used |
| 26 `screen_bytes`, 28 `element_bytes`, 30 `sentence_bytes` u16 | 1 to 64, 0 to 64 (0: the whole screen), at least 1; the three texts stand behind each other |
| 32 `kind` u8 | 1 not used, 2 never visible, 3 taps lead to nothing, 4 slow, 5 form broken off |
| 36 `project` u32 | the number of the project in the settings of the factory, from 1; given once and never again |
| 40 `version` u32 | the newest version of the project in these days, as the number of the good line; 0: not known |
| 48 `cases`, 52 `cases_of` u32 | "60 of 900 taps slow": 60 and 900. `cases` is never above `cases_of`; both 0: not known |
| 35, 44 to 47, 56 to 63 | spare: plain fields with the range 0 to 0, so that a later version can give them a meaning |

- **`most_people_on_one_day` is the largest number of people on one single day.** It is never the number of people over the whole time: days are
  never added up. 1 to 4 is refused (`ADVICEBOOK_PEOPLE_TOO_FEW`), because so small a number points at persons. The range is 0 to
  65,536; a range cannot leave out 1 to 4, so `advicebook_may_ask` does it, and the fold of `made` once more. The sentence is not read: that it names no such
  number is for the program that writes it.
- **`people_known` says what a 0 means.** Counted: the number is at least 5. Fewer than 5, also nobody: the number is 0. Not counted: the number is 0 as well.
  Taps carry no mark of a person, so advice that comes from taps, such as "slow", says "not counted"; else it would claim "fewer than 5".
- **A 0 in `opens` and in `sessions` means "not measured" when only taps were measured**, not "never opened": taps tell nothing about either.
- **The digest** says which proposals are the same: the first 8 bytes, smallest byte first, of the SHA-256 of project (4 bytes,
  smallest first), kind (1 byte), length of the screen's name (1 byte), screen and element. 0 becomes 1. So "rare but needed" in one project silences no
  other. The numbers, the version and the sentence are not in it, so new numbers make no new proposal.

`lib/rt/evcat` checks each range alone. `advicebook_may_ask` also refuses a last day before the first, more days of use than days looked at, a number
beside "only rare", a number of people that does not go with its mark, more cases than were looked at, and lengths that do not fit the text.

## The book (`advicebook_book.h`, target `:book`)

The state, its folds and all readings, as plain functions. They lie here because a module may use only the catalog of another module. The book holds
512 entries of 608 bytes, open and answered ones together. State types are not part of the lock.

| Function | Answer |
|---|---|
| `advicebook_may_ask(book, event, tail, time)` | whether a `found` becomes a question now, or why not |
| `advicebook_may_answer(book, event, time)`, `advicebook_may_go(book, event)` | whether an `answered` or a `gone` will be taken, or why not |
| `advicebook_request(book, event, time)` | the entry, when this answer is a "make a request" that counts; else `NULL` |
| `advicebook_find(book, number)` | the entry with its figures, texts, person and time |
| `advicebook_list(book, state, list, room)` | the entries that are open (`ADVICEBOOK_OPEN`) or have this answer, in no order |
| `advicebook_screen`, `_element`, `_sentence` | the texts of an entry |

| The entry is | The same proposal again | `gone` |
|---|---|---|
| open | is not asked | takes it off the list |
| make a request | is not asked: the matter is with the requests | forgets it. If it is found again later, that is a new matter |
| rare but needed | is never asked | is refused, or an element that comes back would be asked again |
| not now | is asked again from exactly 90 days after the answer | is refused |

- **An answer to an unknown or closed number is refused:** `ADVICEBOOK_IS_CLOSED` when it has its answer, `ADVICEBOOK_UNKNOWN_NUMBER` when the number was
  never given, is gone, or was asked again under a new number. The first answer stands.
- **"Not now" needs a known time** (`ADVICEBOOK_WITHOUT_TIME`), or nobody would know when the 90 days are over. A proposal that comes at an unknown
  time, or before the time of the answer, waits.
- **64 are open at most; more are dropped and counted** in `dropped`. The program hands them in again another day.
- **512 are known at most.** When all places are taken, the oldest "not now" that is over gives its place. No other answer is ever forgotten for lack of
  room: a new proposal is dropped and counted instead, and `gone` for a request that is done makes room. An answer never fails for lack of room.
- `refused` counts every `found`, `made`, `answered` and `gone` that is not taken for another reason than room. A proposal that was asked before is
  not counted.
- The limits are part of how an old list of events is read. 64 and 512 may only grow and 90 days may only shrink, or an old `made` would be refused.

## Files

`advicebook.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/advicebook/catalog`; `advicebook_lock_test` holds it to the
catalog. `advicebook_payload_test` tries sizes, ranges and spare bytes at their edges. The book is tested one folder up.
