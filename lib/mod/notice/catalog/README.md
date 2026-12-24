# notice library catalog

The `notice` library catalog (`EV_SCOPE_LIBRARY`): everything a list of notices, its answers and its morning report keep in the log.
It defines no kind numbers; an application gives them. Every entry is external and consumed. These events are kept for ever: a field never
changes, a range only grows, a new entry comes at the end.

| Index | Entry | Bytes | Behind it | Who sends it |
|---|---|---|---|---|
| 0 | `notice.raise` | 72 | title, words, choices, at most 1,024 | the sources of an application, `watch`, `send`, `spent`, `mistaken` |
| 1 | `notice.over` | 32 | | the sources, `watch` |
| 2 | `notice.answer` | 24 | note, at most 2,000 | the tool or page of the application |
| 3 | `notice.later` | 16 | | the same |
| 4 | `notice.habits` | 24 | | the same |
| 5 | `notice.repaired` | 16 | | the same: the lead or an owner says that a held kind is right again |
| 6 | `notice.kept` | 88 | as `raise` | `keep` |
| 7 | `notice.closed` | 24 | | `keep`, `answers`, `turn` |
| 8 | `notice.refused` | 32 | | `keep`, `answers`, `mistaken` |
| 9 | `notice.answered` | 64 | note, at most 2,000 | `answers`, `turn` |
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
  sends the entry puts the name in, and finds the address with `place` in the settings.
- **Kind and subject together are the cause.** One open cause is one entry. The 16 bytes of `subject` are made by the sender and only compared.
- A person is the number of the person in the application, 0 for nobody. `kind`, `opens` and `place` have the numbers of the application's own tables.
- `number` is the number of the entry. Entries count from 1 and end at 2^32 - 1, because a row of the report has 4 bytes for it.
- `change` counts the changes of an entry from 1. An entry that reached 65,535 gets no further change: the next one is a new entry.
- `source` is the number of an event in the log of its own system (`ev_source_seq`), `source_system` the number of that system, from 1.
- Text is UTF-8. **Each choice ends with a line feed**, which is part of `choices_bytes`: five choices of 80 bytes are 405. The texts of an entry need
  981 bytes at most; the rest up to 1,024 lets a range grow, because the hash of an entry holds the longest tail.
- `lib/rt/evcat` checks each range alone. It cannot check one field against another. `notice_texts_read` checks lengths and choices; a proposal above the
  number of choices, a proposal without an end or for what cannot be undone, and UTF-8 are for `keep` to refuse.

## Numbers

| Field | Numbers |
|---|---|
| `facts` | bits: 1 something that cannot be undone waits for a person, 2 real users are hurt, 4 everything stands still |
| `level` | 1 now, 2 for you, 3 news |
| `step` | 1 agent, 2 lead, 3 owners, 4 one named person |
| `way` | 1 own sign-in, 2 own sign-in with a new touch of the passkey, 3 the lead, 4 silence. **0 is never a valid way of an answer** |
| `how` | 1 over: the thing is gone, 2 answered by a person or the lead, 3 decided without anybody, by silence or a standing yes, 4 old |
| `request` | 1 `raise`, 2 `over`, 3 `answer`, 4 `later`, 5 `habits`, 6 `repaired`, 7 `look`, 8 `mistaken` |
| `reason` | 1 no such kind, 2 bad text, 3 a proposal that is not allowed, 4 list full, 5 no such entry or gone, 6 already answered, 7 another change, 8 waits for the person, 9 not yours, 10 is decided elsewhere, 11 no such choice, 12 needs a touch, 13 time not allowed, 14 too many people, 15 kind not held |
| `sign`, `what` of `look` | 1 begins, 2 ends; 1 an entry, 2 a report |
| `result` | 1 arrived, 2 not sent, 3 unsure |
| `what`, `unit` of `figures` | 1 machine, 2 account; 1 thousandths, 2 processor seconds, 3 tokens |
| `sort` | 1 morning, 2 after being away |
| `section` | 1 needs you, 2 became ready, 3 went live, 4 failed, 5 decided without you, 6 finds, 7 accounts and machines, 8 plan for the day |

`facts`, `level` and `way` are those of `lib/ds/noticerule`, `step` those of `lib/ds/noticeladder`. Both come later; a test compares them then.

## Fields

Each field with its place, type and range, who fills it and who reads it. Without a range it takes every value. "The same" is the line above.

### `notice.raise`

Behind it: title, words, choices.

| Field | Filled by | Read by |
|---|---|---|
| 0 `subject` u8[16] | sender: the thing it is about | `keep`, for the cause |
| 16 `source` u64, 1 to 2^63 - 1 | sender: the event that made it | `keep`: a late `over` closes no new trouble; list and report, to open it |
| 24 `opens_number` u64 | sender: number of what the entry opens, 0 for none | list; `turn`: the run of an alarm that goes to an agent first |
| 32 `person` u32 | sender: for whom, 0 when the kind says it | list, `turn`, `send`, `answers` |
| 36 `place` u32 | sender: row of the settings where the thing can be seen, 0 for none | the tool that shows an entry |
| 40 `until_s` u32 | sender: end of the wait, or when a limit comes back; 0 for no end or not known | `turn`, `answers`, list |
| 44 `holds_up` u32 | sender: how many pieces of work wait for it | list, for the order |
| 48 `kind` u16, not 0 | sender | all, to find the row of the kind |
| 50 `title_bytes` u16, 1 to 96 | sender | all who read the texts |
| 52 `words_bytes` u16, 0 to 480 | sender | the same |
| 54 `choices_bytes` u16, 0 to 405 | sender | the same |
| 56 `source_system` u8, 1 to 16 | sender | as `source` |
| 57 `opens` u8 | sender: sort of what the entry opens, 0 for nothing | as `opens_number` |
| 58 `facts` u8, 0 to 7 | sender: only what it knows | `keep`, for the level |
| 59 `choices` u8, 0 to 5 | sender: number of choices, 0 when it is decided elsewhere or nothing is to decide | `answers`, list |
| 60 `proposal` u8, 0 to 5 | sender: number of the choice that silence takes, 0 for none | `turn`, list |
| 61 `can_undo` u8, 0 to 1 | sender: 1 when each choice can be undone | `keep`, `turn`, `answers` |
| 62 `reserved` u8[10] | nobody | nobody; for joining several causes later |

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
| 8 `person` u32 | the tool, from the sign-in and never from an argument; 0 for the lead | `answers` |
| 12 `change` u16, not 0 | the page: the change the person saw | `answers`: another one is refused |
| 14 `note_bytes` u16, 0 to 2,000 | the tool or page | `answers` |
| 16 `choice` u8, 0 to 5 | the person: 1 to 5, 0 for a note alone, which asks back | `answers` |
| 17 `way` u8, 1 to 3 | the tool, from the sign-in. Silence is no request | `answers` |
| 18 `reserved` u8[6] | nobody | nobody |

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
| 17 `reserved` u8[7] | nobody | nobody |

### `notice.repaired`

| Field | Filled by | Read by |
|---|---|---|
| 0 `person` u32 | the tool, from the sign-in; 0 for the lead | `mistaken` |
| 4 `kind` u16, not 0 | the lead or an owner | `mistaken` |
| 6 `way` u8, 1 to 3 | the tool, from the sign-in | `mistaken` |
| 7 `reserved` u8[9] | nobody | nobody |

### `notice.kept`

Behind it: the texts of `raise`. From byte 16 on it is the whole `raise`, field by field, for its readers.

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | `keep`: the same as long as the cause is open | all |
| 8 `since_s` u32, not 0 | `keep`: time of the first `raise` | list, for the order; `turn` |
| 12 `change` u16, not 0 | `keep`: 1, then one more with each change | `answers`, list, `report` |
| 14 `level` u8, 1 to 3 | `keep`, by `lib/ds/noticerule` | `send`, list |
| 15 `step` u8, 1 to 4 | `keep`: the step the entry stands at | `turn`, `answers`, list |
| 16 `raise` 72 bytes | from `raise` | as there |

### `notice.closed`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | who closes | `keep`, `send`, `report` |
| 8 `source` u64, 0 to 2^63 - 1 | `keep`: the event of the `over`; else 0 | `report`, to open it |
| 16 `person` u32 | who decided it, 0 for nobody | list ("answered by"), `report` |
| 20 `source_system` u8, 0 to 16 | as `source`, 0 with it | as `source` |
| 21 `how` u8, 1 to 4 | who closes | `report`: section 5 for silence; list |
| 22 `reserved` u8[2] | nobody | nobody |

### `notice.refused`

What is not known or does not belong to the request is 0.

| Field | Filled by | Read by |
|---|---|---|
| 0 `subject` u8[16] | who refuses: from `raise` or `over` | the sender |
| 16 `number` u64, 0 to 2^32 - 1 | who refuses: the entry | the tool, for its answer |
| 24 `kind` u16 | who refuses | the sender, the tool |
| 26 `change` u16 | who refuses: the present change of the entry | the page, to show the new state |
| 28 `request` u8, 1 to 8 | who refuses | the sender, the tool |
| 29 `reason` u8, 1 to 15 | who refuses | the same |
| 30 `reserved` u8[2] | nobody | nobody |

### `notice.answered`

Behind it: the note. It names the entry so that the sender finds its own without the list.

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | who sends it | `keep`, `send`, `spent` |
| 8 `subject` u8[16] | from the entry | the sender |
| 24 `source` u64, 1 to 2^63 - 1 | from the entry | the sender |
| 32 `opens_number` u64 | from the entry | the mail of the agents: an answer goes to the run it is about, else to the lead |
| 40 `person` u32 | from `answer`; 0 for the lead and for silence | `keep`, `spent`, the sender |
| 44 `kind` u16, not 0 | from the entry | the sender |
| 46 `change` u16, not 0 | the change that was answered | `keep` |
| 48 `note_bytes` u16, 0 to 2,000 | from `answer` | the sender, the lead |
| 50 `source_system` u8, 1 to 16 | from the entry | the sender |
| 51 `opens` u8 | from the entry | as `opens_number` |
| 52 `choice` u8, 0 to 5 | from `answer`, or the proposal; 0 leaves the entry open | the sender, `keep` |
| 53 `way` u8, 1 to 4 | from `answer`; 4 by `turn` | the sender, `report` |
| 54 `reserved` u8[10] | nobody | nobody |

### `notice.look`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^63 - 1 | the page: the entry, or the event number of the `report_made` | `send`: what was looked at needs no second sound; `spent`; `report` |
| 8 `person` u32, not 0 | the tool, from the sign-in | the same |
| 12 `sign` u8, 1 to 2 | the page | `spent` |
| 13 `what` u8, 1 to 2 | the page | `report`: a page after being away covers all since the last opened report |
| 14 `reserved` u8[2] | nobody | nobody |

### `notice.handed`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | `turn` | `keep`, `send`, the mail of the agents |
| 8 `to_whom` u64 | `turn`: number of the run at step 1, of the person at step 4, else 0 | the same |
| 16 `until_s` u32 | `turn`: when the next step begins, 0 for never | `keep`, list |
| 20 `kind` u16, not 0 | `turn` | the mail of the agents, which has no list |
| 22 `change` u16, not 0 | `turn` | the same |
| 24 `step` u8, 1 to 4 | `turn` | as `number` |
| 25 `reserved` u8[7] | nobody | nobody |

### `notice.mistaken`

| Field | Filled by | Read by |
|---|---|---|
| 0 `number` u64, 1 to 2^32 - 1 | the tool or page | `mistaken` |
| 8 `person` u32 | the tool, from the sign-in; 0 for an agent or the lead | `mistaken` |
| 12 `change` u16, not 0 | the change that was no alarm | `mistaken` |
| 14 `reserved` u8[2] | nobody | nobody |

### `notice.send_wanted`

It holds no title, no kind and no number of an entry, so that none can reach a phone.

| Field | Filled by | Read by |
|---|---|---|
| 0 `message` u64, 1 to 2^63 - 1 | `send`: counts from 1; a second try has the number of the first | the way to the phone |
| 8 `person` u32, not 0 | `send` | the same |
| 12 `count` u32, not 0 | `send`: how many entries it stands for | the same, for the text |
| 16 `level` u8, 1 to 3 | `send`: the loudest among them | the same, for the sentence |
| 17 `sound` u8, 0 to 1 | `send`: 1 with sound | the same |
| 18 `reserved` u8[6] | nobody | nobody |

### `notice.sent`

| Field | Filled by | Read by |
|---|---|---|
| 0 `message` u64, 1 to 2^63 - 1 | the way to the phone, from `send_wanted` | `send` |
| 8 `person` u32, not 0 | the same | `send` |
| 12 `count` u32, not 0 | the same | `send`, and who counts messages |
| 16 `result` u8, 1 to 3 | the way to the phone | `send`: unsure is never tried again |
| 17 `reserved` u8[7] | nobody | nobody |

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
| 40 `reserved` u8[8] | nobody | nobody |

### `notice.report_made`

Behind it: the rows.

| Field | Filled by | Read by |
|---|---|---|
| 0 `person` u32, not 0 | `report` | list |
| 4 `from_s` u32 | `report`: end of the one before, 0 for the first | list |
| 8 `until_s` u32, not 0 | `report` | list, and the next report |
| 12 `count` u8, 0 to 240 | `report`: rows behind it | all who read the rows |
| 13 `sort` u8, 1 to 2 | `report` | list |
| 14 `reserved` u8[2] | nobody | nobody |
| 16 `section_counts` u16[8] | `report`: entries in each section, also those cut from the rows; 65,535 for that many or more | list: "and 17 more" |

### A row of the report

| Field | Filled by | Read by |
|---|---|---|
| 0 `entry` u32, not 0 | `report`: number of the entry | list, to find the entry and its source |
| 4 `change` u16, not 0 | `report`: the change it had then | list |
| 6 `section` u8, 1 to 8 | `report`, from the table of kinds | list |
| 7 `reserved` u8 | nobody | nobody |

### `notice.day_spent`

| Field | Filled by | Read by |
|---|---|---|
| 0 `day` u32 | `spent` | `report`, `spent` |
| 4 `person` u32, not 0 | `spent` | the same; only the person and the owners see it |
| 8 `seconds` u32 | `spent`: looked at entries | the same |
| 12 `decisions` u32 | `spent` | the same |
| 16 `reserved` u8[8] | nobody | nobody |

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
| 20 `reserved` u8[4] | nobody | nobody |

## The book (`notice_book.h`, target `:book`)

The form of the state that `keep` writes and the others read, and pure functions over it. It lies here because a module may use only the catalog of
another module. State is not part of the lock.

| Part | Content |
|---|---|
| `last_number` | the last number given to an entry |
| `rows` | 1,024 rows of 192 bytes; a row whose `kept.number` is 0 is free. A row: the last `kept`; whom it was handed to; when it changed, when its step began and ends, when it closed; who closed it and how (0: open), with the choice and way of the answer, and the change that was answered; up to 8 people who put it off, and until when |
| `texts` | 1,024 bytes for each row, at the same place: title, words, choices as in the event |

| Function | Answer |
|---|---|
| `notice_book_next` | the first used row from `*place` on; false at the end. A walk: `for (uint32_t place = 0; notice_book_next(book, &place); place++)` |
| `notice_book_by_number` | place of the entry with this number, else `NOTICE_BOOK_NONE` |
| `notice_book_by_cause` | place of the open entry of this cause; without one, of the closed one with the highest number; else `NOTICE_BOOK_NONE` |
| `notice_book_texts` | title, words and choices of a row; false and nothing for a free row, a place outside, or lengths that do not fit |
| `notice_texts_read` | the same for the tail of a `raise` or `kept` |

**An asked question back:** a row that is open while `answered_change` is its present change waits for the next `raise`.

**1,024 rows is one constant, `NOTICE_BOOK_ROWS`, for all modules and views.** The runtime wants the size of a state and of each read as a constant of
the module (`lib/rt/evwire`, finding 9; `ev_view_state`), so an application cannot choose it. The book takes 1,245,192 bytes. A second application with
another need gets a number of its own when it exists.

## Files

`notice.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/notice/catalog`. In `tests/`: `notice_lock_test.c` checks it against the catalog,
`notice_rows_test.c` every row and size, `notice_codes_test.c` every number, `notice_payload_test.c` the smallest and largest record, each range at its
edge, each spare byte and the rows of a report, `notice_texts_test.c` the title, words and choices, `notice_examples_test.c` seven written entries as
bytes, `notice_book_test.c` and `notice_book_fuzz.c` the book, also a damaged one.
