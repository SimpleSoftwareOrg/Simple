# consentbook library catalog

The `consentbook` library catalog (`EV_SCOPE_LIBRARY`): who said yes or no to being measured, which switch was in force, and who was forgotten. It defines no kind numbers.
Every entry is external and consumed, and is kept for ever: a field never changes, a range only grows, a new event comes at the end. A library's
name stands in front of its entries (`lib/rt/evcat` refuses others): `consent.wanted` of the plan is `consentbook.wanted` here.

| Index | Entry | Bytes | Who sends it |
|---|---|---|---|
| 0 | `consentbook.wanted` | 48 | the page or window, for the person who is signed in |
| 1 | `consentbook.answered` | 48 | `consentbook.keep` and nobody else |
| 2 | `consentbook.refused` | 16 | `consentbook.keep` |
| 3 | `consentbook.switched` | 80 | `consentbook.keep`, at a start |
| 4 | `consentbook.forgotten` | 16 | whoever erases a person in the application |

| Entry | Place, field | Why it is there |
|---|---|---|
| `wanted`, `answered` | 0 `person` u32 | whose answer it is. 0 in `wanted` is somebody without a number, and is refused; never 0 in `answered` |
| | 4 `person_class` u8: 1 staff, 2 guest | the classes have switches of their own, and number 7 of the staff is not guest 7 |
| | 5 `sorts` u8: 1 use, 2 taps, 3 both | one press can answer both questions, but a yes to one is none to the other |
| | 6 `answer` u8: 1 yes, 2 no | the answer |
| | 8 `text` u8[32] | digest of the set of texts that was shown, see below: it proves to what the person said yes. Zeros: no text was shown |
| | 40 `language` char[2] | which text of the set: two small letters, such as `bg`. Both 0: not known |
| `refused` | 0 `why` u8: 1 switch off, 2 unknown person, 3 text not in force, 4 full | the screen can say why. Who asked stands in the `wanted` that `cause` names |
| `switched` | 0 `checked_day` u32 | day of the legal check, counted from 1 January 1970; 0: none |
| | 4 `person_class` u8 | whose switch |
| | 5 `word` u8: 0 off, 1 ask, 2 on | the word in force, after the rules below. The numbers are fixed for all applications |
| | 8 `reference` u8[32] | digest of the reference of the legal check: which document allowed it. Zeros: none |
| | 40 `text` u8[32] | digest of the set of texts in force from now on. Zeros: none. While the word is off nobody is shown it |
| `forgotten` | 0 `person` u32, never 0 | whose answers go |
| | 4 `person_class` u8 | number 7 of the staff can go while guest 7 stays |
| all | the other bytes | spare: plain fields with the range 0 to 0, so that a later version can give them a meaning |

The time of an answer is the time of its event.

**The texts of one version in several languages are one set, and `text` is the digest of the set:** the SHA-256 of a list that is kept as a blob.
The list has one line for each language, in the order of the letters: the two small letters, a space, the SHA-256 of that text as 64 small
hexadecimal digits, a line feed. A language stands in it once. So an answer leads to the list, and with `language` to the very words. A yes that was given in Bulgarian counts in the English
window too. One changed word, or one more language, makes a new set. Whoever fills the settings makes the list; the texts themselves are never seen here.

**A language that is not two small letters is kept as not known.** It is no reason to refuse, or a no could be lost. A range cannot say this for letters, so
`consentbook_wanted_of`, `consentbook_answered_of` and the fold do it.

**`switched` comes at a start when word, day, reference or text of a class changed**, one event for each class, also when only the text did. Without it nobody
could see that another text was in force for a while when an old one comes back.

## The word (`consentbook_book.h`, target `:book`)

The state, its folds and all readings, as plain functions. They lie here because a module may use only the catalog of another module. State types are
not part of the lock.

| Function | Answer |
|---|---|
| `consentbook_word(from, person, sort)` | the word for this person: off, ask or on |
| `consentbook_look(from, person, view)` | the switch, and for use and taps the word, the answer, its text, language and time |
| `consentbook_wanted_of(signed_in, content, event)` | the request, with number and class of the person signed in; false when the content is no answer |
| `consentbook_answered_of(event)` | the `answered` for a request that is taken |
| `consentbook_judge(settings, book, event)` | whether a `wanted` will be taken (0), or why not |
| `consentbook_switch_of(settings, class)` | the switch and the text in force, as `switched` stores them |

| Switch | No answer yet | Yes | No |
|---|---|---|---|
| off | off | off | off |
| ask | ask | on | off |
| on | on | on | off |

- **Switch and text come from the settings, answers from the events.** So a replay gives the same answers whatever the settings say, and the word follows
  the settings of today. `switched` is the record of what was in force; no word is read from it.
- **Guests need the legal check:** without day and reference their switch is off. A day after the year 9999 is none. An unknown word is off.
- **A yes holds for its set of texts**, in every language of it. It is taken only for the set in force; without a text in the settings no yes is taken.
- **When the set changes, a yes stays under two conditions**, and both must hold:
  1. both lists are there: the one of the set that was answered and the one of the set in force;
  2. the language of the answer is known, and its line is the same in both.

  In every other case the yes counts as no answer yet, and the person is asked again. When the settings go back to its set, it counts again.
- **The caller hands the lists in**, beside settings and book (`from` is a `consentbook_reading`): `in_force`, and `answered` for use and for taps, in
  the order of `answers` in the view, whose `text` names the list to fetch. An empty list is a missing one. A list counts only when its SHA-256 is the digest it stands for and every line has the form
  above, in order. So a wrong list can never keep a yes. They are not looked at while the answer is for the set in force.
- The stored answer does not change when a yes stays: it still names the set and the language the person saw.
- **A no is always taken** from a person with a number and a place: also for an old text, without a text, and while the switch is off. Otherwise an earlier
  yes would count again when the switch comes back. It holds over new texts.
- Only the newest answer to each sort is kept in the book. The older ones stand in the events.
- **At most 65,536 people have an answer**, or `persons_most` of the settings when that is less; 0 keeps none. When the book is full, somebody
  new is refused with "full", and **the word for everybody without an answer is off**, also where the switch says ask or on: his no could not be kept.
  Whoever has a place can go on changing his answer. A smaller number forgets nobody. After a larger one, people who were refused are asked again, or
  measured where the switch says on, for nothing of theirs was kept.
- `refused` counts the refusals for each reason, `ignored` the events whose values are out of range or that find no place.

**`forgotten` takes a person out of the book**: number, answers, texts and times. The last entry moves to the free place and its old place becomes zeros, so
nothing of the person is left in the state, also after a start from the events or from a saved state. Somebody without an answer is forgotten without a
trace. Nothing else ever takes a person out. How long an answer may be kept is a question of the legal check.

- **A forgotten person is one without an answer yet**, so an earlier no is gone as well, and where the switch says on the word is on. Send it only when this
  person can no longer sign in, and never give the number to somebody else. An answer that comes later is taken like the first one.
- **The events stay**, also the old answers with the number and the `forgotten` itself: nothing is ever taken out of the log. Who the number was belongs
  elsewhere, sealed with a key of the person that is destroyed (`docs/architecture.md` 9.5); this module does not do that.
- A saved state from before the `forgotten` still holds the entry until it is written anew. Whoever erases a person has the saved states made anew.

## Files

`consentbook.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/consentbook/catalog`; `consentbook_lock_test` holds it to the
catalog. `consentbook_payload_test` tries sizes, ranges and spare bytes at their edges. The book is tested one folder up.
