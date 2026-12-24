# consentbook library catalog

The `consentbook` library catalog (`EV_SCOPE_LIBRARY`): who said yes or no to being measured, and which switch was in force. It defines no kind numbers.
Every entry is external and consumed, and is kept for ever: a field never changes, a range only grows, a new event comes at the end. A library's
name stands in front of its entries (`lib/rt/evcat` refuses others): `consent.wanted` of the plan is `consentbook.wanted` here.

| Index | Entry | Bytes | Who sends it |
|---|---|---|---|
| 0 | `consentbook.wanted` | 48 | the page or window, for the person who is signed in |
| 1 | `consentbook.answered` | 48 | `consentbook.keep` and nobody else |
| 2 | `consentbook.refused` | 16 | `consentbook.keep` |
| 3 | `consentbook.switched` | 48 | `consentbook.keep`, at a start |

| Entry | Place, field | Why it is there |
|---|---|---|
| `wanted`, `answered` | 0 `person` u32 | whose answer it is. 0 in `wanted` is somebody without a number, and is refused; never 0 in `answered` |
| | 4 `person_class` u8: 1 staff, 2 guest | the classes have switches of their own, and number 7 of the staff is not guest 7 |
| | 5 `sorts` u8: 1 use, 2 taps, 3 both | one press can answer both questions, but a yes to one is none to the other |
| | 6 `answer` u8: 1 yes, 2 no | the answer |
| | 8 `text` u8[32] | SHA-256 of the text that was shown, the name of its blob: it proves to what the person said yes. Zeros: no text was shown |
| `refused` | 0 `why` u8: 1 switch off, 2 unknown person, 3 text not in force, 4 full | the screen can say why. Who asked stands in the `wanted` that `cause` names |
| `switched` | 0 `checked_day` u32 | day of the legal check, counted from 1 January 1970; 0: none |
| | 4 `person_class` u8 | whose switch |
| | 5 `word` u8: 0 off, 1 ask, 2 on | the word in force, after the rules below. The numbers are fixed for all applications |
| | 8 `reference` u8[32] | digest of the reference of the legal check: which document allowed it. Zeros: none |
| all | the other bytes | spare: plain fields with the range 0 to 0, so that a later version can give them a meaning |

The time of an answer is the time of its event.

## The word (`consentbook_book.h`, target `:book`)

The state, its folds and all readings, as plain functions. They lie here because a module may use only the catalog of another module. State types are
not part of the lock.

| Function | Answer |
|---|---|
| `consentbook_word(settings, book, person, sort)` | the word for this person: off, ask or on |
| `consentbook_look(settings, book, person, view)` | the switch, and for use and taps the word, the answer, its text and its time |
| `consentbook_wanted_of(signed_in, content, event)` | the request, with number and class of the person signed in; false when the content is no answer |
| `consentbook_judge(settings, book, event)` | whether a `wanted` will be taken (0), or why not |
| `consentbook_switch_of(settings, class)` | the switch in force, as `switched` stores it |

| Switch | No answer yet | Yes | No |
|---|---|---|---|
| off | off | off | off |
| ask | ask | on | off |
| on | on | on | off |

- **Switch and text come from the settings, answers from the events.** So a replay gives the same answers whatever the settings say, and the word follows
  the settings of today. `switched` is the record of what was in force; no word is read from it.
- **Guests need the legal check:** without day and reference their switch is off. A day after the year 9999 is none. An unknown word is off.
- **A yes holds for its text only.** It is taken only for the text in force. When the text changes, it counts as no answer yet; when the settings go back to
  its text, it counts again. Without a text in the settings no yes is taken.
- **A no is always taken** from a person with a number and a place: also for an old text, without a text, and while the switch is off. Otherwise an earlier
  yes would count again when the switch comes back. It holds over new texts.
- Only the newest answer to each sort is kept in the book. The older ones stand in the events.
- **At most 65,536 people have an answer**, or `persons_most` of the settings when that is less; 0 keeps none. When the book is full, somebody
  new is refused with "full", and **the word for everybody without an answer is off**, also where the switch says ask or on: his no could not be kept.
  Whoever has a place can go on changing his answer. A smaller number forgets nobody. After a larger one, people who were refused are asked again, or
  measured where the switch says on, for nothing of theirs was kept.
- `refused` counts the refusals for each reason, `ignored` the events whose values are out of range or that find no place.

An answer that was taken needs its place for ever: the module forgets nobody. How long an answer may be kept is a question of the legal check.

## Files

`consentbook.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/consentbook/catalog`; `consentbook_lock_test` holds it to the
catalog. `consentbook_payload_test` tries sizes, ranges and spare bytes at their edges. The book is tested one folder up.
