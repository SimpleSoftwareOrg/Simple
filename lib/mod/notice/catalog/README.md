# notice library catalog

The `notice` library catalog (`EV_SCOPE_LIBRARY`): everything a list of notices, its answers and its morning report keep in the log.
It defines no kind numbers; an application gives them. Every entry is external and consumed. These events are kept for ever: a field never
changes, a range only grows, a new entry comes at the end. A `spare` field is a plain field whose range is 0 to 0, so its range can still grow and
give it a meaning later; its name and place stay.

| Index | Entry | Bytes | Behind it | Who sends it |
|---|---|---|---|---|
| 0 | `notice.raise` | 80 | title, words, choices, at most 1,104 | the sources of an application, `watch`, `send`, `spent`, `mistaken` |
| 1 | `notice.over` | 32 | | the sources, `watch` |
| 2 | `notice.answer` | 32 | note, at most 2,040 | the tool or page of the application |
| 3 | `notice.later` | 16 | | the same |
| 4 | `notice.habits` | 24 | | the same |
| 5 | `notice.repaired` | 16 | | the same: the lead or an owner says that a held kind is right again |
| 6 | `notice.kept` | 96 | as `raise` | `keep` |
| 7 | `notice.closed` | 24 | | `keep`, `answers`, `turn` |
| 8 | `notice.refused` | 32 | | `keep`, `answers`, `mistaken` |
| 9 | `notice.answered` | 64 | note, at most 2,040 | `answers`, `turn` |
| 10 | `notice.look` | 16 | | the tool or page |
| 11 | `notice.handed` | 32 | | `turn` |
| 12 | `notice.mistaken` | 16 | | the tool or page |
| 13 | `notice.send_wanted` | 24 | | `send` |
| 14 | `notice.sent` | 24 | | the way to the phone |
| 15 | `notice.figures` | 48 | | the tool, for a program that adds up a closed day |
| 16 | `notice.report_made` | 32 | 8 a row, at most 240 | `report` |
| 17 | `notice.day_spent` | 24 | | `spent` |
| 18 | `notice.kind_held` | 24 | | `mistaken` |

`keep`, `answers`, `turn`, `send`, `report`, `spent` and `mistaken` are the modules `lib/mod/notice/NAME`, `watch` is `lib/mod/watch`. They come
after this catalog. "List" below is what draws the rows for people and agents, "sender" is whoever raised the entry.

## Rules for all entries

- **Times are UTC seconds since 1970** in 32 bits (`..._s`, good until 2106) and stand only in fields, **never in the words**: whoever draws the entry
  writes them in the time of the person. A `day` counts days since 1 January 1970 in local time, a minute of the day is 0 to 1,439, also local.
- **Title, words, choices and notes name a person by number.** They never hold a name, a mail address or the address of a page. Whoever draws or
  sends the entry puts the name in, and finds the address with `place` in the settings. **Accounts and machines stand there by number too**, "account 2",
  "machine 3", never by the name somebody gave them.
- **Kind and subject together are the cause.** One open cause is one entry. The 16 bytes of `subject` are made by the sender and only compared:
  see "What `subject` holds".
- **The number of a choice never changes its meaning within a kind.** `answered` can stand in the log of another system, which has the number without
  the text. A kind that needs another choice gives it a new number, or is a new kind.
- A person is the number of the person in the application, 0 for nobody. `kind`, `opens` and `place` have the numbers of the application's own tables.
- `number` is the number of the entry. Entries count from 1 and end at 2^32 - 1, because a row of the report has 4 bytes for it.
- `change` counts the changes of an entry from 1. An entry that reached 65,535 gets no further change: the next one is a new entry.
- `source` is the number of an event in the log of its own system (`ev_source_seq`), `source_system` the number of that system, from 1.
- Text is UTF-8. **Each choice ends with a line feed**, which is part of `choices_bytes`: five choices of 80 bytes are 405. The texts of an entry need
  981 bytes at most, and 1,061 when title and words are sealed; the rest up to 1,104 lets a range grow, because the hash of an entry holds the longest tail.
- **Not known is never 0 by accident.** A sender that does not know an end or how many wait sets the bit in `facts`; the number is then 0.
- `lib/rt/evcat` checks each range alone. It cannot check one field against another. `notice_checks.h` does it, see "The checks of two fields";
  `notice_texts_read` checks lengths and choices. A proposal above the number of choices, a proposal without an end or for what cannot be undone, and UTF-8
  are for `keep` to refuse.

## Sealed texts

`docs/architecture.md` 9.5: personal data in a log is sealed for each person, so that losing the key erases it. Each text has a seal of its own: 0 is
plain, any other number is the version of the key of that person that sealed it.

| Text | Its seal | Whose key |
|---|---|---|
| title in `raise`, `kept` | `text_seal` | `text_person` |
| words in `raise`, `kept` | `words_seal` | `text_person` too |
| note in `answer`, `answered` | `text_seal` | `person`, who wrote it |

- **A module can hand on a sealed title and add plain words.** It opens nothing. That is why title and words have two seals.
- **What the kind says never stands in the title.** "Live, only for you", "Ready for review", "Done" come from the kind and stand in the words. The title
  is the name of the thing alone, as the person wrote it, so it can stay sealed. Without such a name (a machine, a limit) the module writes a plain title.
- A seal adds 28 bytes (`NOTICE_SEAL_ADDS`): 12 random ones before the text, a sum of 16 behind it. The layout leaves room for 40 (`NOTICE_SEAL_ROOM`),
  as everywhere in this house. A sealed text has at least 29 bytes and at most its plain limit and 40. A sealed "yes" has 31.
- A plain text ends at its plain limit: a title of 97 plain bytes is refused by the checks below, although the range of the field goes to 136.
- An empty text has no seal.
- **Choices are never sealed.** They come from the table of the kind, hold nothing about a person, and their line feeds must be readable.
- A text that a person wrote, or that tells something about a person, is sealed. The edge seals and opens; no module does. Whoever cuts the texts with
  `notice_texts_read` gets the sealed bytes. The lead and silence have no key, so their notes are plain.

## What `subject` holds

Numbers are written as in the structs here, lowest byte first. What is not named is 0.

| The kind is about | 0, u64 | 8 | Opens |
|---|---|---|---|
| a question to a person: live only for you, review, examples, mockups, a question, a version for all | number of the question | cluster u32, epoch u32 | the question |
| a piece of work: done, failed, went live, priority set by an agent | number of the item | cluster u32, epoch u32 | the item |
| an act that waits for a touch | number of its `acts.asked` | 0 | the act |
| an act with an unknown end | run (`run_id`) | the request of that run (`request_seq`) u64 | the run |
| a limit of an account | account | window u32, group u32 (0: the whole account) | the account |
| a machine | machine | 0 | the machine |
| anything else | the number of the thing itself | what tells two causes of this kind at one thing apart, else 0 | as the table of kinds says |

- **A new round is a new question, so a new entry.** That is why these kinds take the question and not the piece of work: the entry of round 1 leaves
  when its question is settled, and round 2 comes as its own: "Live for you again: 3 remarks answered".
- **The whole key of 16 bytes**, never the number alone: two clusters can give the same number. `opens_number` holds the number alone.
- A limit without its group would make one entry of two weekly limits of one account.

## The state of a change and its place

`state` in `raise` and `kept` speaks of changes only. For everything else, also for mockups, examples and reviews, it is 0. The row of places of an
application has two addresses, the application itself and the copy:

| `state` | The entry opens | The words |
|---|---|---|
| 0 not known, or no change | the question or thing in `opens` | "ready for your last look", never guessed |
| 1 live for the person | the application at `place` | may say "live, only for you" |
| 2 only the copy | the copy at `place` | never say "live"; the reason stands in them |

Mockups have a place too: the page of the factory, opened at exactly this question. The address holds only the number of the question.

## What an unset field means

| Field | 0 means |
|---|---|
| `person` in `raise`, `kept` | the kind says for whom |
| `person` in `answer`, `repaired` | the lead |
| `person` in `answered` | the lead, or silence: `way` says which |
| `person` in `over`, `closed` | nobody decided it |
| `person` in `mistaken` | an agent or the lead |
| `person` in `kind_held` | the lead, or the count itself: `way` says which |
| `project` | not known, or it belongs to no project |
| `place` | there is no place to look at it |
| `until_s` in `raise`, `kept` | it has no end; with bit 8 of `facts`: the end is not known |
| `holds_up` | nothing waits; with bit 16 of `facts`: not known |
| `facts` without 1, 2 or 4 | the sender does not claim it. It is not a "no" |
| `opens`, `opens_number` | the entry opens nothing |
| `choices` | nothing is decided here. `proposal` and `can_undo` are then 0 too |
| `proposal` | silence decides nothing, the entry waits |
| `can_undo` | with choices: at least one cannot be undone. Without choices it says nothing and is always 0 |
| `state` | not known, or the entry is about no change |
| `text_seal`, `words_seal` | the text is plain |
| `text_person` | title and words are both plain |
| `choice` in `answer`, `answered` | a note alone, which asks back; the entry stays open |
| `act` | it came without a touch |
| `source`, `source_system` in `closed` | no `over` ended it |
| `number`, `subject`, `kind`, `change` in `refused` | not known, or it does not belong to the request |
| `until_s` in `handed` | no next step |
| `to_whom` in `handed` | the lead or the owners: `step` says which |
| `from_s` in `report_made` | it is the first report |

## Numbers

| Field | Numbers |
|---|---|
| `facts` | bits: 1 something that cannot be undone waits for the yes of a person, 2 real users are hurt, 4 everything stands still, 8 `until_s` is not known, 16 `holds_up` is not known |
| `state` | 0 not known, 1 live for the person, 2 only the copy |
| `level` | 1 now, 2 for you, 3 news |
| `step` | 1 agent, 2 lead, 3 owners, 4 one named person |
| `way` | 1 own sign-in, 2 own sign-in with a new touch of the passkey, 3 the lead, 4 silence. **0 is never a valid way of an answer** |
| `how` | 1 over: the thing is gone, 2 answered by a person or the lead, 3 decided without anybody, by silence or a standing yes, 4 old |
| `request` | 1 `raise`, 2 `over`, 3 `answer`, 4 `later`, 5 `habits`, 6 `repaired`, 7 `look`, 8 `mistaken` |
| `reason` | 1 no such kind, 2 bad text, 3 a proposal that is not allowed, 4 list full, 5 no such entry or gone, 6 already answered, 7 another change, 8 waits for the person, 9 not yours, 10 is decided elsewhere, 11 no such choice, 12 needs a touch, 13 time not allowed, 14 too many people, 15 kind not held, 16 two fields contradict each other |
| `sign`, `what` of `look` | 1 begins, 2 ends; 1 an entry, 2 a report |
| `result` | 1 arrived, 2 not sent, 3 unsure |
| `what`, `unit` of `figures` | 1 machine, 2 account; 1 thousandths, 2 processor seconds, 3 tokens |
| `sort` | 1 morning, 2 after being away |
| `section` | 1 needs you, 2 became ready, 3 went live, 4 failed, 5 decided without you, 6 finds, 7 accounts and machines, 8 plan for the day |

Bits 1, 2 and 4 of `facts`, `level` and `way` are those of `lib/ds/noticerule`, `step` those of `lib/ds/noticeladder`. Both come later; a test compares
them then. Bit 1 is for an act that has **not** been done yet. An act that perhaps happened already (kind "act with an unknown end") does not set it.

## Who answers

| `way` | `person` | `act` | Agent |
|---|---|---|---|
| 1 own sign-in | needed | 0 | none |
| 2 own sign-in with a new touch | needed | needed | none |
| 3 the lead | 0 | 0 | the lead itself is the agent; there is one, so it has no number here |
| 4 silence, only in `answered`, never in a request | 0 | 0 | none; `turn` writes it |

`notice_way_holds` refuses everything else. The table holds for `answer`, `answered` and `repaired`. `kind_held` has no field for an act: it follows from
`repaired` in the same log, and the act stands there. Its `way` 0 means that the count itself decided, with `person` 0.

## Fields

Each field with its place, type and range, who fills it and who reads it. Without a range it takes every value. "The same" is the line above.

### `notice.raise`

Behind it: title, words, choices.

| Field | Filled by | Read by |
|---|---|---|
| 0 `subject` u8[16] | sender: the thing it is about | `keep`, for the cause |
| 16 `source` u64, 1 to 2^63 - 1 | sender: the event that made it | `keep`: a late `over` closes no new trouble; list and report, to open it |
| 24 `opens_number` u64 | sender: number of what the entry opens, 0 for none | list; `turn`: the run of an alarm that goes to an agent first |
| 32 `person` u32 | sender: for whom; who asked, when that is known; 0 when the kind says it | list, `turn`, `send`, `answers` |
| 36 `place` u32 | sender: row of the settings where the thing can be seen, 0 for none | the tool that shows an entry |
| 40 `until_s` u32 | sender: end of the wait, or when a limit comes back; 0 for no end, and with bit 8 of `facts` for not known | `turn`, `answers`, list |
| 44 `holds_up` u32 | sender: how many pieces of work do not go on because of it now, also when they may go elsewhere; with bit 16 of `facts` not known | list, for the order |
| 48 `project` u32 | sender: the project of the thing | list: name, filter and address belong to it |
| 52 `text_person` u32 | sender: whose key sealed the title, the words or both; 0 when both are plain | the edge, to open them |
| 56 `kind` u16, not 0 | sender | all, to find the row of the kind |
| 58 `title_bytes` u16, 1 to 136 | sender; above 96 only when sealed | all who read the texts |
| 60 `words_bytes` u16, 0 to 520 | sender; above 480 only when sealed | the same |
| 62 `choices_bytes` u16, 0 to 405 | sender | the same |
| 64 `source_system` u8, 1 to 16 | sender | as `source` |
| 65 `opens` u8 | sender: sort of what the entry opens, 0 for nothing | as `opens_number` |
| 66 `facts` u8, 0 to 31 | sender: only what it knows, and which of its numbers it does not know | `keep`, for the level; list, for "not known" |
| 67 `choices` u8, 0 to 5 | sender: number of choices, 0 when it is decided elsewhere or nothing is to decide | `answers`, list |
| 68 `proposal` u8, 0 to 5 | sender: number of the choice that silence takes, 0 for none | `turn`, list |
| 69 `can_undo` u8, 0 to 1 | sender: 1 when there are choices and each can be undone | `keep`, `turn`, `answers` |
| 70 `text_seal` u8 | sender: version of the key that sealed the title, 0 for plain | the edge |
| 71 `state` u8, 0 to 2 | sender: whether a change is live for the person or stands on the copy | list and the tool that shows an entry |
| 72 `words_seal` u8 | sender: version of the key that sealed the words, 0 for plain | the edge |
| 73 `spare_bytes` u8[3], 0 | nobody | nobody |
| 76 `spare` u32, 0 | nobody | nobody; for joining several causes later |

### `notice.over`

| Field | Filled by | Read by |
|---|---|---|
| 0 `subject` u8[16] | sender | `keep`, for the cause |
| 16 `source` u64, 1 to 2^63 - 1 | sender: the event that ended it | `keep`: ignored when older than that of the last `raise` |
| 24 `person` u32 | sender: who decided it elsewhere, 0 for nobody | `keep`, for `closed` |
| 28 `kind` u16, not 0 | sender | `keep`, for the cause |
| 30 `source_system` u8, 1 to 16 | sender | as `source` |
| 31 `how` u8, 1 to 3 | sender | `keep`, for `closed` |

### `notice.answer`

Behind it: the note.

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | the tool or page | `answers` |
| 8 `act` u64, 0 to 2^63 - 1 | the tool: number of the `acts.asked` (of `lib/mod/acts`, later) whose touch belongs to the answer; never 0 with `way` 2, else 0 | `answers` |
| 16 `person` u32 | the tool, from the sign-in and never from an argument; 0 for the lead | `answers`; the edge: its key opens the note |
| 20 `change` u16, not 0 | the page: the change the person saw | `answers`: another one is refused |
| 22 `note_bytes` u16, 0 to 2,040 | the tool or page; above 2,000 only when sealed | `answers` |
| 24 `choice` u8, 0 to 5 | the person: 1 to 5, 0 for a note alone, which asks back | `answers` |
| 25 `way` u8, 1 to 3 | the tool, from the sign-in. Silence is no request | `answers` |
| 26 `text_seal` u8 | the edge: version of the key of `person` that sealed the note, 0 for plain | the edge |
| 27 `spare_byte` u8, 0 | nobody | nobody |
| 28 `spare` u32, 0 | nobody | nobody |

### `notice.later`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | the tool or page | `answers`, `keep` |
| 8 `person` u32, not 0 | the tool, from the sign-in | the same |
| 12 `until_s` u32, not 0 | the person | the same |

### `notice.habits`

A night that begins and ends at one minute is no night. Equal sending times are one.

| Field | Filled by | Read by |
|---|---|---|
| 0 `person` u32, not 0 | the tool, from the sign-in | `answers`, `send`, `report` |
| 4 `night_from` u16, 0 to 1,439 | the person: minute of the day | `send` |
| 6 `night_to` u16, 0 to 1,439 | the same | `send` |
| 8 `send_at` u16[3], 0 to 1,439 | the person: three minutes of the day for silent messages | `send` |
| 14 `report_at` u16, 0 to 1,439 | the person: minute of the day | `report` |
| 16 `sounds` u8, 0 to 1 | the person: 1 for on | `send` |
| 17 `spare` u8[7], 0 | nobody | nobody |

### `notice.repaired`

| Field | Filled by | Read by |
|---|---|---|
| 0 `person` u32 | the tool, from the sign-in; 0 for the lead | `mistaken` |
| 4 `kind` u16, not 0 | the lead or an owner | `mistaken` |
| 6 `way` u8, 1 to 3 | the tool, from the sign-in | `mistaken` |
| 7 `spare_byte` u8, 0 | nobody | nobody |
| 8 `act` u64, 0 to 2^63 - 1 | the tool: number of the `acts.asked` whose touch belongs to it; never 0 with `way` 2, else 0 | `mistaken` |

### `notice.kept`

Behind it: the texts of `raise`. From byte 16 on it is the whole `raise`, field by field, for its readers.

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | `keep`: the same as long as the cause is open | all |
| 8 `since_s` u32, not 0 | `keep`: time of the first `raise` | list, for the order; `turn` |
| 12 `change` u16, not 0 | `keep`: 1, then one more with each change | `answers`, list, `report` |
| 14 `level` u8, 1 to 3 | `keep`, by `lib/ds/noticerule` | `send`, list |
| 15 `step` u8, 1 to 4 | `keep`: the step the entry stands at | `turn`, `answers`, list |
| 16 `raise` 80 bytes | from `raise` | as there |

### `notice.closed`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | who closes | `keep`, `send`, `report` |
| 8 `source` u64, 0 to 2^63 - 1 | `keep`: the event of the `over`; else 0 | `report`, to open it |
| 16 `person` u32 | who decided it, 0 for nobody | list ("answered by"), `report` |
| 20 `source_system` u8, 0 to 16 | as `source`, 0 with it | as `source` |
| 21 `how` u8, 1 to 4 | who closes | `report`: section 5 for silence; list |
| 22 `spare` u8[2], 0 | nobody | nobody |

### `notice.refused`

What is not known or does not belong to the request is 0.

| Field | Filled by | Read by |
|---|---|---|
| 0 `subject` u8[16] | who refuses: from `raise` or `over` | the sender |
| 16 `number` u64, 0 to 2^32 - 1 | who refuses: the entry | the tool, for its answer |
| 24 `kind` u16 | who refuses | the sender, the tool |
| 26 `change` u16 | who refuses: the present change of the entry | the page, to show the new state |
| 28 `request` u8, 1 to 8 | who refuses | the sender, the tool |
| 29 `reason` u8, 1 to 16 | who refuses | the same |
| 30 `spare` u8[2], 0 | nobody | nobody |

### `notice.answered`

Behind it: the note. It names the entry so that the sender finds its own without the list.

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | who sends it | `keep`, `send`, `spent` |
| 8 `subject` u8[16] | from the entry | the sender |
| 24 `source` u64, 1 to 2^63 - 1 | from the entry | the sender |
| 32 `opens_number` u64 | from the entry | the mail of the agents: an answer goes to the run it is about, else to the lead |
| 40 `act` u64, 0 to 2^63 - 1 | from `answer`, 0 by `turn` | the sender: proof of the touch |
| 48 `person` u32 | from `answer`; 0 for the lead and for silence | `keep`, `spent`, the sender; the edge |
| 52 `kind` u16, not 0 | from the entry | the sender |
| 54 `change` u16, not 0 | the change that was answered | `keep` |
| 56 `note_bytes` u16, 0 to 2,040 | from `answer` | the sender, the lead |
| 58 `source_system` u8, 1 to 16 | from the entry | the sender |
| 59 `opens` u8 | from the entry | as `opens_number` |
| 60 `choice` u8, 0 to 5 | from `answer`, or the proposal; 0 leaves the entry open | the sender, `keep` |
| 61 `way` u8, 1 to 4 | from `answer`; 4 by `turn` | the sender, `report` |
| 62 `text_seal` u8 | from `answer` | the edge |
| 63 `spare` u8, 0 | nobody | nobody |

### `notice.look`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^63 - 1 | the page: the entry, or the event number of the `report_made` | `send`: what was looked at needs no second sound; `spent`; `report` |
| 8 `person` u32, not 0 | the tool, from the sign-in | the same |
| 12 `sign` u8, 1 to 2 | the page | `spent` |
| 13 `what` u8, 1 to 2 | the page | `report`: a page after being away covers all since the last opened report |
| 14 `spare` u8[2], 0 | nobody | nobody |

### `notice.handed`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | `turn` | `keep`, `send`, the mail of the agents |
| 8 `to_whom` u64 | `turn`: number of the run at step 1, of the person at step 4, else 0 | the same |
| 16 `until_s` u32 | `turn`: when the next step begins, 0 for never | `keep`, list |
| 20 `kind` u16, not 0 | `turn` | the mail of the agents, which has no list |
| 22 `change` u16, not 0 | `turn` | the same |
| 24 `step` u8, 1 to 4 | `turn` | as `number` |
| 25 `spare` u8[7], 0 | nobody | nobody |

### `notice.mistaken`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | the tool or page | `mistaken` |
| 8 `person` u32 | the tool, from the sign-in; 0 for an agent or the lead | `mistaken` |
| 12 `change` u16, not 0 | the change that was no alarm | `mistaken` |
| 14 `spare` u8[2], 0 | nobody | nobody |

### `notice.send_wanted`

It holds no title, no kind and no number of an entry, so that none can reach a phone.

| Field | Filled by | Read by |
|---|---|---|
| 0 `message` u64, 1 to 2^63 - 1 | `send`: counts from 1; a second try has the number of the first | the way to the phone |
| 8 `person` u32, not 0 | `send` | the same |
| 12 `count` u32, not 0 | `send`: how many entries it stands for | the same, for the text |
| 16 `level` u8, 1 to 3 | `send`: the loudest among them | the same, for the sentence |
| 17 `sound` u8, 0 to 1 | `send`: 1 with sound | the same |
| 18 `spare` u8[6], 0 | nobody | nobody |

### `notice.sent`

| Field | Filled by | Read by |
|---|---|---|
| 0 `message` u64, 1 to 2^63 - 1 | the way to the phone, from `send_wanted` | `send` |
| 8 `person` u32, not 0 | the same | `send` |
| 12 `count` u32, not 0 | the same | `send`, and who counts messages |
| 16 `result` u8, 1 to 3 | the way to the phone | `send`: unsure is never tried again |
| 17 `spare` u8[7], 0 | nobody | nobody |

### `notice.figures`

Day, `what`, `number` and `unit` name a figure; the same four again replace it. A figure that nobody knows is all ones, never 0.

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64 | who adds up the day: machine or account | `report`, list |
| 8 `had` u64 | the same: what there was | the same |
| 16 `used` u64 | the same | the same |
| 24 `goal` u64 | the same | the same |
| 32 `day` u32 | the same | the same |
| 36 `missing_minutes` u16 | the same: minutes of the day without records, 0 for a whole day | the same: they are said and never filled up |
| 38 `what` u8, 1 to 2 | the same | the same |
| 39 `unit` u8, 1 to 3 | the same | the same |
| 40 `spare` u8[8], 0 | nobody | nobody |

### `notice.report_made`

Behind it: the rows.

| Field | Filled by | Read by |
|---|---|---|
| 0 `person` u32, not 0 | `report` | list |
| 4 `from_s` u32 | `report`: end of the one before, 0 for the first | list |
| 8 `until_s` u32, not 0 | `report` | list, and the next report |
| 12 `count` u8, 0 to 240 | `report`: rows behind it | all who read the rows |
| 13 `sort` u8, 1 to 2 | `report` | list |
| 14 `spare` u8[2], 0 | nobody | nobody |
| 16 `section_counts` u16[8] | `report`: entries in each section, also those cut from the rows; 65,535 for that many or more | list: "and 17 more" |

### A row of the report

| Field | Filled by | Read by |
|---|---|---|
| 0 `entry` u32, not 0 | `report`: number of the entry | list, to find the entry and its source |
| 4 `change` u16, not 0 | `report`: the change it had then | list |
| 6 `section` u8, 1 to 8 | `report`, from the table of kinds | list |
| 7 `spare` u8, 0 | nobody | nobody |

### `notice.day_spent`

| Field | Filled by | Read by |
|---|---|---|
| 0 `day` u32 | `spent` | `report`, `spent` |
| 4 `person` u32, not 0 | `spent` | the same; only the person and the owners see it |
| 8 `seconds` u32 | `spent`: looked at entries | the same |
| 12 `decisions` u32 | `spent` | the same |
| 16 `spare` u8[8], 0 | nobody | nobody |

### `notice.kind_held`

| Field | Filled by | Read by |
|---|---|---|
| 0 `day` u32 | `mistaken` | list of the counts |
| 4 `person` u32 | `mistaken`, from `repaired`; 0 for the lead and for the count | the same |
| 8 `entries` u32 | `mistaken`: of the last 7 days | the same |
| 12 `false_alarms` u32 | `mistaken`: of the last 7 days | the same |
| 16 `kind` u16, not 0 | `mistaken` | `turn` |
| 18 `held` u8, 0 to 1 | `mistaken`: 1 on, 0 off | `turn`: a held kind ends at the lead |
| 19 `way` u8, 0 to 3 | `mistaken`, from `repaired`; 0 when the count itself decided | the counts |
| 20 `spare` u8[4], 0 | nobody | nobody |

## The checks of two fields (`notice_checks.h`, target `:checks`)

`lib/rt/evcat` looks at each field alone. Who sends an entry can ask here first; `keep`, `answers` and `mistaken` refuse what does not hold, with reason 16.

| Function | False when |
|---|---|
| `notice_raise_holds` | there are no choices and `can_undo` is 1; a number stands beside its "not known"; one of the two seals without `text_person`, or `text_person` without a seal; title or words that do not fit |
| `notice_answer_holds`, `notice_answered_holds` | the way does not fit to person and act; silence in `answer`; a sealed note without a person; a note that does not fit |
| `notice_repaired_holds` | the way does not fit to person and act; silence |
| `notice_way_holds` | see "Who answers" |
| `notice_text_fits` | a plain text is longer than its limit; a sealed one has 28 bytes or less, or more than its limit and 40 |

## Seven examples as stories

The records are invented; `notice_examples_test.c` holds their bytes. The numbers of kinds, systems, places and sorts of `opens` are those of an
application, here made up. Fields that are 0 are left out, title and words are in the test. `source` is written system/event.

1. **A review.** Person 3 asked why imports are slow. The investigation came back with remarks, was repaired, and is ready again. This is round 2, so a
   new question, 4711, and a new entry. Two pieces of work wait for the answer, for as long as it takes. `raise`: kind 2, `subject` question 4711/1/1,
   source 7/90101, opens 2/4711, person 3, project 2, holds_up 2. The answer is given at the question, so there are no choices here and `can_undo` is 0.
   Then `kept`, a silent `send_wanted`, and `over` with how 2 and person 3.
2. **A change that is live for one person.** Person 3 sees new colours in the calendar, nobody else does. `raise`: kind 1, `subject` question 4712/1/1,
   source 7/90150, opens 2/4712, person 3, project 2, place 5, state 1. It opens the application at place 5, not the copy. It has no end: without an
   answer it stays, and nobody else gets the change.
3. **An act with an unknown end.** The factory itself started run 88. The program ended before the answer to its second request, an upload, came. Nobody
   knows whether it happened. `raise`: kind 30, `subject` run 88, request 2, source 2/90202, opens 6/88, holds_up 1, choices 3. Choice 1 is "it happened",
   2 "do it again", 3 "leave it", for every entry of this kind. Doing it again cannot be undone, so `can_undo` is 0 and silence decides nothing.
   `person` is 0: nobody asked for the run, so the kind says who hears it. Then `kept`, `handed` to the owners, `answer` 2, `answered`, `closed`.
4. **Mockups.** Three drawings of a list of guests wait one day for person 3. `raise`: kind 4, `subject` question 4713/1/1, source 7/90260, opens 2/4713,
   person 3, project 3, place 6, state 0, until_s 1900086400, holds_up 1. Place 6 is the page of the factory, opened at question 4713. After the day the question is settled where it lives; `over` says how 3, and the
   report has it under "decided without you".
5. **A limit that is used up.** The weekly limit (window 2) of group 1 of account 2 is empty until a known time. Four pieces of work do not go on now;
   they wait or go to another account. `raise`: kind 12, `subject` account 2, window 2, group 1, source 8/90311, opens 5/2, person 1, until_s 1900190800,
   holds_up 4. If the time were not known, `facts` would be 8 and `until_s` 0. It is over when the account answers again, not when the time has passed.
6. **A lost machine.** Machine 3 is silent. Its work runs elsewhere already, so nothing waits: holds_up 0 is known, and `facts` is 0. `raise`: kind 20,
   `subject` machine 3, source 9/90377, opens 4/3. `person` is 0: the kind says the lead, then the owners.
7. **A finished piece of work.** Person 3 asked for the export of the calendar; everybody has it now. `raise`: kind 40, `subject` item 4690/1/1, source
   7/90415, opens 1/4690, person 3, project 2. It is news: nothing is to decide, and it is `closed` as old later.

## Left for later entries

They come at the end of the catalog, with the issue that needs them.

- **The facts of an alarm:** how many people are hurt and of how many, what changed last before it, who works on it. They change while the alarm is
  open, so they are an entry of their own, by the key of the cause (kind and subject), written again when one changes.
- **Kinds of news that a person switched off, and titles on the locked phone.** `habits` holds times and sound only.

## The book (`notice_book.h`, target `:book`)

The form of the state that `keep` writes and the others read, and pure functions over it. It lies here because a module may use only the catalog of
another module. State is not part of the lock.

| Part | Content |
|---|---|
| `last_number` | the last number given to an entry |
| `rows` | 1,024 rows of 200 bytes; a row whose `kept.number` is 0 is free. A row: the last `kept`; whom it was handed to; when it changed, when its step began and ends, when it closed; who closed it and how (0: open), with the choice and way of the answer, and the change that was answered; up to 8 people who put it off, and until when |
| `texts` | 1,104 bytes for each row, at the same place: title, words, choices as in the event |

| Function | Answer |
|---|---|
| `notice_book_next` | the first used row from `*place` on; false at the end. A walk: `for (uint32_t place = 0; notice_book_next(book, &place); place++)` |
| `notice_book_by_number` | place of the entry with this number, else `NOTICE_BOOK_NONE` |
| `notice_book_by_cause` | place of the open entry of this cause; without one, of the closed one with the highest number; else `NOTICE_BOOK_NONE` |
| `notice_book_texts` | title, words and choices of a row; false and nothing for a free row, a place outside, or lengths that do not fit |
| `notice_texts_read` | the same for the tail of a `raise` or `kept` |

**An asked question back:** a row that is open while `answered_change` is its present change waits for the next `raise`.

**1,024 rows is one constant, `NOTICE_BOOK_ROWS`, for all modules and views.** The runtime wants the size of a state and of each read as a constant of
the module (`lib/rt/evwire`, finding 9; `ev_view_state`), so an application cannot choose it. The book takes 1,335,304 bytes. A second application with
another need gets a number of its own when it exists.

## Files

`notice.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/notice/catalog`. In `tests/`: `notice_lock_test.c` checks it against the catalog,
`notice_rows_test.c` every row and size, `notice_codes_test.c` every number, `notice_payload_test.c` the smallest and largest record, each range at its
edge, each spare byte and the rows of a report, `notice_checks_test.c` the fields that belong together, `notice_texts_test.c` the title, words and choices, `notice_examples_test.c` seven written entries as
bytes, `notice_book_test.c` and `notice_book_fuzz.c` the book, also a damaged one.
