# docs library catalog

The `docs` library catalog (`EV_SCOPE_LIBRARY`): the documents of the factory, written down for ever. Plans, designs, decisions, research, reports and
runbooks, their versions, their states, what they name and what replaced them. No module and no handler is here. The state that these events make is the
library `lib/ds/docsbook`. It defines no kind numbers; an application gives them. A field never changes, a range only grows, a new entry comes at the end.

| Index | Entry | Bytes | Behind it | Who writes it | Who reads it |
|---|---|---|---|---|---|
| 0 | `docs.opened` | 112 | a text of at most 240 | `docsdesk`, `docstie` | the book, the panel, `docsout` |
| 1 | `docs.version_set` | 136 | a text of at most 552 | `docsdesk`, `docstie` | the book, `docstie`, `docsdesk`, `docsout`, `blobcopy` |
| 2 | `docs.state_set` | 72 | a text of at most 552 | `docsdesk`, `docstie` | the book, `docsout`, the panel |
| 3 | `docs.linked` | 104 | a text of at most 552 | `docsdesk`, `docstie` | the book, the page of mockups, the panel |
| 4 | `docs.checked` | 40 |  | `docsdesk` | the book, the panel |
| 5 | `docs.doubted` | 24 |  | `docstie` | the book, the panel |
| 6 | `docs.left` | 16 |  | `docstie` | the book |
| 7 | `docs.text_wanted` | 152 | a text of at most 792 | `docsdesk` | `docsdesk`, the link to the programs |
| 8 | `docs.text_taken` | 48 |  | the link to the programs | `docsdesk` |
| 9 | `docs.paper_agreed` | 120 | a text of at most 240 | the link to the items | `docstie`, the book |
| 10 | `docs.paper_waits` | 128 | a text of at most 240 | `docstie` | the book, `docsout`, notices |
| 11 | `docs.item_closed` | 40 |  | the link to the items | the book |
| 12 | `docs.folders_landed` | 88 | a text of at most 8,192 | `docsdesk` | `docsdesk`, `docstie`, the book |
| 13 | `docs.refused` | 40 |  | `docsdesk`, `docstie` | the book, `docsdesk`, the panel |
| 14 | `docs.version_wanted` | 72 |  | `docsdesk` | `docsdesk` |
| 15 | `docs.changed` | 40 | a text of at most 240 | `docsdesk` | the book, `docsout` |

`docsdesk` takes the calls, `docstie` ties documents to agreed papers, items and landings, `docsout` writes files. They come after this catalog. Whoever
reads a record calls `docs_event_fits` (`docs_read.h`, target `:read`) first: it checks every range and the rules over several fields that stand under the
entries. `docs_event_text` gives the texts behind a record, `docs_folder_next` the folders of a landing one by one.

`tests/docs_lock_test.c` holds names, places, sizes, roles and hashes, `tests/docs_rows_test.c` the table and each edge of each range,
`tests/docs_codes_test.c` the number of every choice, `tests/docs_fits_test.c` one row for each rule over several fields.

## Rules for all entries

- A library catalog (`EV_SCOPE_LIBRARY`), named `docs`. Every entry is external, as a library catalog demands, and consumed. Border and use are not in the hash and can change later. Time, number and cause stand in the head and are not repeated.
- **A document is a number from 1**, a version of it a number from 1. Both are 32 bits wide, so every limit of the book stays a number in a table. The fold takes only the last number plus 1. **One step opens documents in one call of one handler only:** a second one would see the same last number. Each paper of the link is an input of its own and so a step of its own; whoever opens several at a tick counts on by himself.
- **Numbers of events.** `call`, `agreed`, `landed`, `wanted`, `seen` and `about` are numbers of this system. `settled` is always an `ask.settled`, `ask` always an `ask.wanted`, `paper` and `closed` are of the items too, `run` is of the crew. All these write into one event file, so the bare number is enough; whoever moves the documents to a file of their own must make whole keys of them. `landing` comes from another program: it is shown and never compared.
- **Two names for a piece of work.** The link to the items knows the whole key. People, tools and the line `Item:` of a commit know only the short number. So an event carries both, and two are the same work when the keys are equal, or, where one of them has no key, when the short numbers are equal and not 0.
- **Who.** `person`, `author_kind` and `run` stand in every event that somebody caused; `version_wanted` has only `run`, because which person read which page is not kept. `author_kind` comes from the caller of the call or from the link, never from an argument. **It is 1 only for a signed-in owner's own call, or for an `ask.settled` with `how` 1, `is_owner` 2 and a yes or a choice, and with `act` not 0 where the kind of the question needs a touch**; never for silence, a standing yes or an agent. Not known is 3. **Where a text was agreed, `person` and `author_kind` are those of whoever agreed, `run` is that of whoever wrote it.** So a page says "agreed by" there and not "written by".
- **The owner's word.** A document has an *owner's mark* from the moment an owner opened it, wrote a version of it or set its state. The mark never goes off, and every kind of document can have it. **With the mark, only `author_kind` 1 may write a version, a state or a change (`version_set`, `state_set`, `changed`) of a decision, or make a decision out of another kind** (R4). Without the second half an agent could write into an owner's plan, call it a decision, and its own words would stand under the owner's mark. An owner gets the mark onto a document that is current already with a `state_set` from current to current. Links, confirmations and doubts stay open to all, since they change neither text nor state.
- **Origin is not the author.** `origin` says what went into the words, `author_kind` who stands behind them. An approval never makes `origin` better: both facts stand side by side, and `originrule` judges whether a yes to exactly this text is enough. It never comes from an argument. `docsdesk` writes 1 or 2 for a person's own text, for a run what the crew says of it, else 4; and never better than the origin of the base, whose words are still in it. A version brought back has that of the older version, what moved in has 4. **A short text** (reason, address, a title of `changed`) has no field of its own: it counts as 1 from an owner, 2 from a user, else 4. The title in `opened` has the origin of version 1.
- **Time.** The time in the head may be unknown, and it may go back. So **no record is refused because one time lies after another**, and order comes from the numbers. In `written_us`, `agreed_us` and `since_us` -1 is "not known". A time after the head stays in the record as it was said; who shows it or counts with it takes the time in the head, where that is known.
- **Digests** are SHA-256, 32 bytes, all zero is "none". `digest` and `target_digest` name stored texts. `source_digest` and `commit` never do, so a table of places leaves them out. In `text_wanted` and `text_taken` a text may not be there yet or never.
- **A list of folders** is each folder followed by one zero byte, which counts in the length: a path in git can hold a line feed but never a zero byte.
- `max` in a range is 2^63 - 1 for u64 and i64, else the largest value of the type. "any" is a field without a range. `spare` and every field with the range 0 to 0 are **plain, never reserved**: a range may grow, a role may not. Each entry but `version_wanted` has at least one free byte.
- `lib/rt/evcat` checks each range alone. Rules over two fields stand under each entry. A function of the catalog checks them (`docs_event_fits`), for whoever sends and for every fold. The fold counts a record that breaks one, and changes nothing.
- **At most 64 of a kind in one call of a handler**. What is more comes at the next tick, found again from the state and not from memory. Links out of a text cannot wait, so a text has a limit (entry 3).
- **The order in one step** when an agreed text comes in: `opened`, `version_set`, `linked` (about the item, pages), then, out of the text, `linked` (describes), and `state_set` last. With a save by call `state_set` can stand before the links. The older design about a folder gives way at a later tick.

## The fields

"Part" says that the field is the length of a text behind the record, in the order of the fields.

### 0 `docs.opened`: 112 bytes and a text of at most 240

A document begins. It stands before its first `version_set`, in the same step, so there is never a document without a text. Text: `title`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `item.seq` | u64 | 0 to max | plain | the piece of work, a key as `nodework_key` | all three 0: none, or only `item_number` is known |
| 8 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 12 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 16 | `call` | u64 | 0 to max | plain | number of the `call.asked` that asked for it | not by a call |
| 24 | `agreed` | u64 | 0 to max | plain | the `paper_agreed` it came from | not from an agreed paper |
| 32 | `ask` | u64 | 0 to max | plain | the question whose answer it is, its `ask.wanted` | no answer to a question |
| 40 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 48 | `source_digest` | u8[32] | any | plain | digest of the old file it came from. **It names no stored text** | did not move in, or its source is not known |
| 80 | `document` | u32 | 1 to max | plain |  | refused |
| 84 | `project` | u32 | 1 to max | plain | number in the one list of projects | refused |
| 88 | `item_number` | u32 | 0 to max | plain | short number of that piece of work, as people say it | none, or not known |
| 92 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works | nobody of ours, or not known |
| 96 | `source_part` | u16 | 0 to max | plain | which part of that file, from 1 | not cut |
| 98 | `source_parts` | u16 | 0 to max | plain | how many parts the file was cut into | not cut |
| 100 | `title_bytes` | u16 | 1 to 200 | part | the title | refused |
| 102 | `kind` | u8 | 1 to 6 | plain | 1 plan, 2 design, 3 decision, 4 research, 5 report, 6 runbook | refused |
| 103 | `class` | u8 | 1 to 2 | plain | 1 team, 2 owner | refused; not known is written as 2 |
| 104 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 105 | `title_seal` | u8 | 0 to 0 | plain | later: version of the key that sealed it | plain |
| 106 | `spare` | u8[6] | 0 to 0 | plain |  |  |

`document` is the last number plus 1; any other number changes nothing. `item`, `item_number`, `run` and `person` are those of the opening and stay; those of the newest text stand in `version_set`. `source_part` and `source_parts` are 0 together, need a `source_digest`, and `source_part` is at most `source_parts`.

### 1 `docs.version_set`: 136 bytes and a text of at most 552

A version is stored and holds. The text is in the store before this record is written. Text: `why`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 0 to max | plain | number of the `call.asked` that asked for it | not by a call |
| 8 | `agreed` | u64 | 0 to max | plain | the `paper_agreed` it came from, also after waiting | not from an agreed paper |
| 16 | `settled` | u64 | 0 to max | plain | the `ask.settled` behind it | none |
| 24 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 32 | `item.seq` | u64 | 0 to max | plain | the piece of work this text came from | all three 0: none, or only `item_number` is known |
| 40 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 44 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 48 | `written_us` | i64 | -1 to max | plain | when it was written, when that was not now. -1: not now, and not known when | the time in the head |
| 56 | `digest` | u8[32] | any | plain | the text, a stored text | never; a reader refuses it |
| 88 | `document` | u32 | 1 to max | plain |  | refused |
| 92 | `version` | u32 | 1 to max | plain | from 1, without a gap | refused |
| 96 | `base` | u32 | 0 to max | plain | the version it was written on | exactly with version 1 |
| 100 | `bytes` | u32 | 1 to 65,536 | plain | length of the text | refused; there is no empty document |
| 104 | `brought_back` | u32 | 0 to max | plain | the older version whose text this is | a new text |
| 108 | `merged` | u32 | 0 to 0 | plain | later: a second version that went into it | one base only |
| 112 | `item_number` | u32 | 0 to max | plain | short number of that piece of work, as people say it | none, or not known |
| 116 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works. With `agreed`: who agreed | nobody of ours, or not known |
| 120 | `why_bytes` | u16 | 0 to 296 | part | why it changed, in a few words | no reason was given |
| 122 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 123 | `why_seal` | u8 | 0 to 255 | plain | version of the key of `person` that sealed it | plain |
| 124 | `text_seal` | u8 | 0 to 0 | plain | later: version of the key that sealed the text | plain |
| 125 | `moved_in` | u8 | 0 to 1 | plain | 1: moved in from an old place | written here |
| 126 | `source_author` | u8 | 0 to 5 | plain | who wrote it, as the old place says: 1 owner, 2 user, 3 agent, 4 program, 5 outside. **It gives no right** | the old place does not say, or it did not move in |
| 127 | `how` | u8 | 0 to 5 | plain | how it was agreed, as in `paper_agreed` | not from an agreed paper |
| 128 | `origin` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 factory, 4 foreign: the worst of all that went into the text, as in `items` | refused; not known is written as 4 |
| 129 | `spare` | u8[7] | 0 to 0 | plain |  |  |

`base` is the newest version and `version` is `base` + 1, else the fold changes nothing (R1). `brought_back` is below `version`. `moved_in` 0 goes with `source_author` 0, `how` 0 with `agreed` 0. Whoever reads the links out of the text handles this record alone, so `how` stands here for the `cause` of the `state_set` behind it.
**`written_us` of an agreed text** is `agreed_us` where that is not 0; else, when the paper waited, the time in the head of its `paper_agreed`, and -1 when that is not known; else 0.
**The same digest as the newest version makes no new version;** then `refused` 21 stands in its place. A digest that an older version had does make one. **A replaced or withdrawn document takes no version** (reason 7), one that has left the book neither (reason 8); `lib/ds/docsbook/README.md` says where an agreed text goes then. A new version takes a doubt away, also one from a landing that its writer did not see.

### 2 `docs.state_set`: 72 bytes and a text of at most 552

What a document counts as from now on. Text: `reason`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 0 to max | plain | number of the `call.asked` that asked for it | not by a call |
| 8 | `settled` | u64 | 0 to max | plain | the `ask.settled` behind it | none |
| 16 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 24 | `item.seq` | u64 | 0 to max | plain | the piece of work it came from | all three 0: none, or only `item_number` is known |
| 32 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 36 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 40 | `document` | u32 | 1 to max | plain |  | refused |
| 44 | `by_document` | u32 | 0 to max | plain | what replaced it | exactly when `state` is not 3 |
| 48 | `version` | u32 | 1 to max | plain | the newest version when it was said | refused |
| 52 | `item_number` | u32 | 0 to max | plain | short number of that piece of work, as people say it | none, or not known |
| 56 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works | nobody of ours, or not known |
| 60 | `reason_bytes` | u16 | 0 to 296 | part | the reason | no reason was given |
| 62 | `state` | u8 | 1 to 4 | plain | 1 draft, 2 current, 3 replaced, 4 withdrawn | refused |
| 63 | `before` | u8 | 1 to 4 | plain | the state it had | refused |
| 64 | `cause` | u8 | 1 to 8 | plain | list below | refused |
| 65 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 66 | `reason_seal` | u8 | 0 to 255 | plain | version of the key of `person` that sealed it | plain |
| 67 | `spare` | u8[5] | 0 to 0 | plain |  |  |

`cause`: 1 said in a call, 2 approved with its work, 3 a person chose, 4 silence, 5 a standing yes, 6 an agent chose, 7 a newer design describes its folder, 8 moved in with this state. 2 to 6 are `how` of the paper plus 1.
**Cause 7 is for designs alone, and goes only with state 3:** only a design gives way, and only to a design; a runbook about the same folder stays. 2 and 3 never go with `author_kind` 4.
Allowed ways: draft to 2, 3, 4; current to 3, 4; withdrawn to 1, 2; replaced to 2 only when the one that replaced it is withdrawn. **Current to current is allowed only with `author_kind` 1 and only on a document without the mark:** an owner has read this version and stands behind it. It sets the mark and changes nothing else. `before` is the state in the book, else nothing changes.
**A new version keeps the state.** A new document is a draft until its first `state_set`.

### 3 `docs.linked`: 104 bytes and a text of at most 552

A link begins or ends. Text: `target`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 0 to max | plain | number of the `call.asked` that asked for it | not by a call |
| 8 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 16 | `target_item.seq` | u64 | 0 to max | plain | the key of an item | no item, or only its number is known |
| 24 | `target_item.cluster` | u32 | 0 to max | plain |  | with `target_item.seq` |
| 28 | `target_item.epoch` | u32 | 0 to max | plain |  | with `target_item.seq` |
| 32 | `target_digest` | u8[32] | any | plain | agreed pages: the stored list of files | no pages |
| 64 | `document` | u32 | 1 to max | plain |  | refused |
| 68 | `version` | u32 | 0 to max | plain | the version in whose text it was read; with `on` 0 the last one that named it | not read from a text |
| 72 | `target_number` | u32 | 0 to max | plain | number of the other document, or short number of the item | a folder, an address or pages |
| 76 | `target_version` | u32 | 0 to max | plain | one version of the other document | the document as a whole |
| 80 | `target_project` | u32 | 0 to max | plain | project of the folder | no folder |
| 84 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works | nobody of ours, or not known |
| 88 | `target_bytes` | u16 | 0 to 512 | part | folder, address, or name of the pages | a document or an item |
| 90 | `relation` | u8 | 1 to 7 | plain | 1 about, 2 describes, 3 source, 4 shows, 5 names, 6 follows, 7 would replace | refused |
| 91 | `target_kind` | u8 | 1 to 5 | plain | 1 document, 2 item, 3 folder, 4 address, 5 pages | refused |
| 92 | `is_on` | u8 | 0 to 1 | plain | 1: this maker wants the link | this maker wants it no more |
| 93 | `made_by` | u8 | 1 to 3 | plain | whose link it is: 1 a call, 2 read from the text, 3 an approval | refused |
| 94 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 95 | `target_seal` | u8 | 0 to 0 | plain | later | plain |
| 96 | `spare` | u8[8] | 0 to 0 | plain |  |  |

What belongs to `target_kind`: 1 `target_number`; 2 the key, `target_number` or both; 3 `target_project` and `target`; 4 `target`; 5 `target_digest` and `target`. Everything else is 0. A folder has no `/` at either end; an empty text is not a folder. An address above 512 bytes is refused in words (reason 14): it can stand in the text.
**One link is** `document`, `relation`, `target_kind` and the target, `target_version` with it. **The fold keeps the set of its makers** (three bits). `on` 1 adds the maker of the record, `on` 0 takes out this one and no other, and the link ends with its last maker. A maker that is there already, or is not there, changes nothing. When a new version no longer names a folder, `docstie` takes out maker 2; if a person linked the folder too, the link stays.
**A text names at most 32 folders**. A form names one; a runbook written by hand could name more. A new version can take away 32 and bring 32, and that is the 64 of one call. The text is open only to the handler of its `version_set`, so nothing can follow at a tick. For the folders above 32 stands `refused` 10 with `held` 1 and the first such `line`.
Who takes a link away by call stands in `person`, whose link it was in `made_by`: `docsdesk` writes one record for maker 1 and one for maker 3, whichever are there. Maker 2 it never takes out: the text still names the folder, and the answer says so.
`names` is a link in the text to another document, `follows` ties the parts of a cut text, `would replace` is a proposal.

### 4 `docs.checked`: 40 bytes

Somebody found a version still right.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 0 to max | plain | number of the `call.asked` that asked for it | not by a call |
| 8 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 16 | `seen` | u64 | 0 to max | plain | the last event that was folded when the reader got the text | not known: counts as up to now |
| 24 | `document` | u32 | 1 to max | plain |  | refused |
| 28 | `version` | u32 | 1 to max | plain | the version found still right | refused |
| 32 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works | nobody of ours, or not known |
| 36 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 37 | `spare` | u8[3] | 0 to 0 | plain |  |  |

Holds only for the newest version. **It takes away a doubt only when `seen` is 0 or not below the number of the last `folders_landed` that hit this document.** That is not the landing in `doubted`: a document that is marked already gets no second record, so the fold of `folders_landed` notes the number at each marked document it hits, by the same function as `docstie`. Who read the text before the last change has not looked at that change.

### 5 `docs.doubted`: 24 bytes

The code below a text has changed. Only a mark: neither text nor state change.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `landed` | u64 | 1 to max | plain | number of the `folders_landed` | refused |
| 8 | `document` | u32 | 1 to max | plain |  | refused |
| 12 | `version` | u32 | 1 to max | plain | the newest one | refused |
| 16 | `folder` | u16 | 1 to max | plain | which folder of that report hit it, the first one, from 1 | refused |
| 18 | `spare` | u16 | 0 to 0 | plain |  |  |
| 20 | `left_out` | u32 | 0 to max | plain | only in the last record of a landing: documents that got no mark | all are marked, or more records follow |

At most 64 for one landing, in the order of the document numbers. None for a document that is marked already; its later landings stand only in the book (entry 4). Which folder it was stands in the text of `folders_landed`, at place `folder`.

### 6 `docs.left`: 16 bytes

A document leaves the first part of the book. Its line in the list of all stays.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `since_us` | i64 | -1 to max | plain | when its reason began. -1: not known, only with `early` 1 | refused, by the rule below |
| 8 | `document` | u32 | 1 to max | plain |  | refused |
| 12 | `why` | u8 | 1 to 4 | plain | 1 replaced, 2 withdrawn, 3 a decision whose item is closed, or that came with `agreed` and without an item, 4 a design without a folder whose item is closed | refused |
| 13 | `early` | u8 | 0 to 1 | plain | 1: a place was needed, and the seven days were not over or cannot be counted | seven days had passed |
| 14 | `spare` | u16 | 0 to 0 | plain |  |  |

Only `docs_book_leaver` names who may leave. The reason began at the time in the head of the `state_set` or `item_closed`. The answer to a question without an item (`agreed` is there, no item) counts as closed from its `version_set`: nobody will send a closing for it. **What a call wrote without an item, or for one that was closed already, stays until it is replaced or withdrawn,** a decision too, also when a place is needed. When the time was not known, or the head of `left` has none, the seven days cannot be counted: then the document stays until a place is needed, and goes before all whose time is known. A wrong clock moves this day and nothing else. For `why` 3 and 4 the item is the last one that `opened` or a `version_set` named: the edit of a person without an item does not take it away, a version from another item does. That holds for the answer to a question too: once a later version names an open item, it waits for the closing of that one.
**What a document that has left still takes.** The list of all has its newest digest and version, state, project, kind, class, mark, `origin` and what replaced it, and neither length nor title.

| Event | |
|---|---|
| `state_set` | yes, with R2 and R4 from the list. It does not come back into the book, so no landing marks it and no newer design replaces it. The README says: who wants a withdrawn design back after that writes it as a new document |
| `changed` | yes, R4 too. `title_bytes` is 0 when no new title was asked for: not known, the old one stays |
| `version_wanted` | the newest version, with `bytes` 0. An older one stands only in the log |
| `version_set`, `linked`, `checked` | no, `refused` 8. Its links stay as they were; a link of another document to it is allowed |
| `doubted`, `left` | never written |

### 7 `docs.text_wanted`: 152 bytes and a text of at most 792

Somebody wants to save. It holds the whole wish until the text is stored. Nothing holds yet. Text: `title`, `why`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 1 to max | plain | number of the `call.asked` | refused |
| 8 | `answer_to` | u64 | any | plain | the connection that waits, `conn` of the call | nobody waits |
| 16 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 24 | `item.seq` | u64 | 0 to max | plain | the piece of work, a key as `nodework_key` | all three 0: none, or only `item_number` is known |
| 32 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 36 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 40 | `written_us` | i64 | -1 to max | plain | when it was written, when that was not now. -1: not now, and not known when | the time in the head |
| 48 | `digest` | u8[32] | any | plain | the text. With `way` 1 not known yet | exactly with `way` 1 |
| 80 | `source_digest` | u8[32] | any | plain | digest of the old file it came from. **It names no stored text** | did not move in, or its source is not known |
| 112 | `document` | u32 | 0 to max | plain | the document to save | a new one |
| 116 | `base` | u32 | 0 to max | plain | the version it was written on | exactly with `document` 0 |
| 120 | `project` | u32 | 0 to max | plain | of a new one | exactly with a document that exists |
| 124 | `item_number` | u32 | 0 to max | plain | short number of that piece of work, as people say it | none, or not known |
| 128 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works | nobody of ours, or not known |
| 132 | `source_part` | u16 | 0 to max | plain | which part of that file, from 1 | not cut |
| 134 | `source_parts` | u16 | 0 to max | plain | how many parts the file was cut into | not cut |
| 136 | `title_bytes` | u16 | 0 to 200 | part | the title | no title said |
| 138 | `why_bytes` | u16 | 0 to 296 | part | why it changed, in a few words | no reason was given |
| 140 | `way` | u8 | 1 to 2 | plain | 1 the text came in the call and goes to the store, 2 a program has laid it down as a file | refused |
| 141 | `kind` | u8 | 0 to 6 | plain | of a new one, as in `opened` | exactly with a document that exists |
| 142 | `class` | u8 | 0 to 2 | plain | of a new one, as in `opened` | exactly with a document that exists |
| 143 | `state` | u8 | 0 to 2 | plain | 1 draft, 2 current | not said: a new one is a draft, another one keeps its state |
| 144 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 145 | `why_seal` | u8 | 0 to 255 | plain | version of the key of `person` that sealed it | plain |
| 146 | `title_seal` | u8 | 0 to 0 | plain | later: version of the key that sealed it | plain |
| 147 | `moved_in` | u8 | 0 to 1 | plain | 1: moved in from an old place | written here |
| 148 | `source_author` | u8 | 0 to 5 | plain | who wrote it, as the old place says: 1 owner, 2 user, 3 agent, 4 program, 5 outside. **It gives no right** | the old place does not say, or it did not move in |
| 149 | `origin` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 factory, 4 foreign: the worst of all that went into the text, as in `items` | refused; not known is written as 4 |
| 150 | `spare` | u8[2] | 0 to 0 | plain |  |  |

**The wish ends** with the `version_set` or `refused` of the same call, with a `text_taken` whose `result` is not 1, or with the next `rt.started`; nothing else, and each wish has one of them. A text that is there already ends it with `refused` 21. With `way` 1 the text goes to the store as `io.blob_part` with `stream` = `call`, and `io.blob_stored` is the answer. **This answer can be lost, so `docsdesk` waits 60 seconds,** counted on `clock.tick` with `clockwake_end` and `clockwake_left`; then it writes `refused` 13. A wait whose start has no known time, or whose clock was set back, is over at the next tick that has a time. An answer after that changes nothing. **Only `way` 2 may start a program**. With a new document `title_bytes` is at least 1; for one that exists it is 0, a new title comes with `changed`.

### 8 `docs.text_taken`: 48 bytes

What became of a text that a program had laid down (`way` 2).

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `wanted` | u64 | 1 to max | plain | number of the `text_wanted` | refused |
| 8 | `digest` | u8[32] | any | plain | from the `text_wanted`. A stored text only with `result` 1 | never; a reader refuses it |
| 40 | `bytes` | u32 | 0 to 65,536 | plain | length | exactly when `result` is not 1 |
| 44 | `result` | u8 | 1 to 8 | plain | list below | refused |
| 45 | `spare` | u8[3] | 0 to 0 | plain |  |  |

`result`: 1 taken, 2 a key stands in it, 3 could not be looked at, 4 no such file, 5 too long or no plain file, 6 another digest: the exit code of `factory-take` plus 1. 7 the program gave no answer, 8 the store took nothing.

### 9 `docs.paper_agreed`: 120 bytes and a text of at most 240

The report of the link to the work items: this was agreed there. Text: `title`, "Number 14" where the item has none.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `item.seq` | u64 | 0 to max | plain | the piece of work it was agreed in | all three 0: the answer to a question without a piece of work |
| 8 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 12 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 16 | `settled` | u64 | 1 to max | plain | the `ask.settled` | refused |
| 24 | `ask` | u64 | 0 to max | plain | the question itself, its `ask.wanted` | an approval, no choice between ways |
| 32 | `paper` | u64 | 0 to max | plain | number of its `paper.added` | the text was made by the link |
| 40 | `run` | u64 | 0 to max | plain | run of the agent that wrote it | not by an agent, or not known |
| 48 | `agreed_us` | i64 | -1 to max | plain | the time in the head of the `ask.settled`, when it is another one than here. -1: not known | the time in the head |
| 56 | `digest` | u8[32] | any | plain | the text, or the list of files of the pages | never; a reader refuses it |
| 88 | `bytes` | u32 | 1 to max | plain | its length. Above 65,536 only for pages | refused |
| 92 | `project` | u32 | 1 to max | plain |  | refused |
| 96 | `item_number` | u32 | 0 to max | plain | short number of that piece of work | exactly without a piece of work |
| 100 | `person` | u32 | 0 to max | plain | who approved or answered | nobody: silence, a standing yes or an agent |
| 104 | `title_bytes` | u16 | 1 to 200 | part | the title | refused |
| 106 | `place` | u16 | 1 to max | plain | which one of the papers of this approval, from 1 | refused |
| 108 | `papers` | u16 | 1 to max | plain | how many papers this approval hands over | refused |
| 110 | `kind` | u8 | 1 to 3 | plain | 1 design, 2 decision, 3 pages | refused |
| 111 | `class` | u8 | 1 to 2 | plain | 1 team, 2 owner | refused; not known is written as 2 |
| 112 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 113 | `how` | u8 | 1 to 5 | plain | 1 approved with its work, 2 a person chose, 3 silence, 4 a standing yes, 5 an agent chose | refused |
| 114 | `variant` | u8 | 0 to max | plain | which proposal was taken, from 1 | there was only one |
| 115 | `title_seal` | u8 | 0 to 0 | plain | later: version of the key that sealed it | plain |
| 116 | `origin` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 factory, 4 foreign: the worst of all that went into the text, as in `items` | refused; not known is written as 4 |
| 117 | `spare` | u8[3] | 0 to 0 | plain |  |  |

**When it comes.** The link collects what was agreed and hands it over at `item.closed` with `how` 1 or 2: what holds then, and of two approvals the last. After that nothing can be taken back. An item that is closed otherwise hands over nothing, so a design that nobody built never becomes a document. The answer to a question without an item comes at its `ask.settled`, because it cannot be taken back; it is always of kind 2. It can still be replaced: after silence, the limit or an agent a person may answer the same question later. Then a second paper comes with the same `ask` and a larger `settled`, and its document replaces the first one .
**One approval is item and `settled` together,** its papers come one after another, `place` from 1 to `papers`. An item can hand over several: each answered question is one of its own. **The link sends them by `settled`, the smallest first, then by `place`.** At the approval the newest design of each part is agreed too. The link hands it over when the item above closes, with that item as `item` and with the places behind its own papers, because the question belongs to that item and only its closing follows. `how` 1 and 2 need a `person`, and `author_kind` 1, 2 or 3. **3 says here: it came under the number of this person, and nobody can tell whether a person or a program sent it.** That is the case for all until ACCESS-39, and it gives the fewest rights. `how` 3 is silence and also a question that was ended by its limit (`ask.settled` has a number of its own for that; a sixth one here could not follow "`cause` is `how` plus 1"). `how` 3 and 4 have `author_kind` 4, 5 has 3, all without a `person`. `ask` is there exactly with kind 2. Pages and designs have `paper`; the files of one design have the same. One design has `paper` 0: the short text that the link to the items makes for an item with pages and no design. `docs_event_fits` lets it through.
**A paper that comes twice is known by the largest `settled`, and with it `place`, that its item has handed over** (decided: for each item, not for the whole book) (without an item: by `settled` itself). The book keeps this for the last 4,096 hand-overs, 128 KiB, about 11 days at 350 a day; an item that hands over again is the newest one then. It looks at each item alone: item 14 can close after item 15 and bring an older answer. The link says something twice only after a start, so older ones need no row.

### 10 `docs.paper_waits`: 128 bytes and a text of at most 240

The same paper has no place yet. All its fields again, so that it can come in without a look into the log. Text: `title`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `agreed` | u64 | 1 to max | plain | number of the `paper_agreed` | refused |
| 8 | `item.seq` | u64 | 0 to max | plain | the piece of work it was agreed in | all three 0: the answer to a question without a piece of work |
| 16 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 20 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 24 | `settled` | u64 | 1 to max | plain | the `ask.settled` | refused |
| 32 | `ask` | u64 | 0 to max | plain | the question itself, its `ask.wanted` | an approval, no choice between ways |
| 40 | `paper` | u64 | 0 to max | plain | number of its `paper.added` | the text was made by the link |
| 48 | `run` | u64 | 0 to max | plain | run of the agent that wrote it | not by an agent, or not known |
| 56 | `agreed_us` | i64 | -1 to max | plain | the time in the head of the `ask.settled`, when it is another one than here. -1: not known | the time in the head |
| 64 | `digest` | u8[32] | any | plain | the text, or the list of files of the pages | never; a reader refuses it |
| 96 | `bytes` | u32 | 1 to max | plain | its length. Above 65,536 only for pages | refused |
| 100 | `project` | u32 | 1 to max | plain |  | refused |
| 104 | `item_number` | u32 | 0 to max | plain | short number of that piece of work | exactly without a piece of work |
| 108 | `person` | u32 | 0 to max | plain | who approved or answered | nobody: silence, a standing yes or an agent |
| 112 | `title_bytes` | u16 | 1 to 200 | part | the title | refused |
| 114 | `place` | u16 | 1 to max | plain | which one of the papers of this approval, from 1 | refused |
| 116 | `papers` | u16 | 1 to max | plain | how many papers this approval hands over | refused |
| 118 | `kind` | u8 | 1 to 3 | plain | 1 design, 2 decision, 3 pages | refused |
| 119 | `class` | u8 | 1 to 2 | plain | 1 team, 2 owner | refused; not known is written as 2 |
| 120 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 121 | `how` | u8 | 1 to 5 | plain | 1 approved with its work, 2 a person chose, 3 silence, 4 a standing yes, 5 an agent chose | refused |
| 122 | `variant` | u8 | 0 to max | plain | which proposal was taken, from 1 | there was only one |
| 123 | `title_seal` | u8 | 0 to 0 | plain | later: version of the key that sealed it | plain |
| 124 | `origin` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 factory, 4 foreign: the worst of all that went into the text, as in `items` | refused; not known is written as 4 |
| 125 | `why` | u8 | 1 to 3 | plain | 1 the book is full, 2 pages whose design is not here yet, 3 the waiting list is full too: only the log has it | refused |
| 126 | `spare` | u8[2] | 0 to 0 | plain |  |  |

The first 1,024 wait in memory; at a tick, while there is room, up to 8 come in, the oldest first. Those above (`why` 3) stand only in the log, where no module can read them: `docsout` names them first, and a person brings them in with `write_document`; the README says so. **The waiting ends** with the `version_set` that names it in `agreed`, with a `refused` whose `about` it is, or for pages with the `linked` that holds their digest. **When its item is closed while it waits, the row notes that** and hands it to the document. So a paper that waited long can leave soon after it came in; its line in the list of all stays.

### 11 `docs.item_closed`: 40 bytes

The report of the link to the work items: this item is closed.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `item.seq` | u64 | 1 to max | plain | the item | refused |
| 8 | `item.cluster` | u32 | 1 to max | plain |  | with `item.seq` |
| 12 | `item.epoch` | u32 | 1 to max | plain |  | with `item.seq` |
| 16 | `closed` | u64 | 1 to max | plain | number of its `item.closed` | refused |
| 24 | `item_number` | u32 | 1 to max | plain | short number of the item | refused |
| 28 | `project` | u32 | 1 to max | plain |  | refused |
| 32 | `person` | u32 | 0 to max | plain | who said so | no person |
| 36 | `how` | u8 | 1 to 16 | plain | the numbers of `item.closed`: 1 approved, 2 done, 3 dropped, 4 double, 5 replaced, 6 already done | refused |
| 37 | `spare` | u8[3] | 0 to 0 | plain |  |  |

It comes for every item, because a document written by a call can name one too. `how` 3 to 6: nothing was handed over from it. The fold keeps `how` with the time at each document whose item this is, and at each waiting paper of it. Where there is neither, it keeps nothing: there is no list of closed items. **So the link sends `item_closed` only after the last `paper_agreed` of the item,** which may have to wait until the text of a decision is stored. Pages that wait for a design (`why` 2) end here with `refused` 18, but not while a design of the item is waiting too.

### 12 `docs.folders_landed`: 88 bytes and a text of at most 8,192

The report about one landing. Text: `folders`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 0 to max | plain | the `call.asked` of `report_landing` | from the landing order |
| 8 | `landed_us` | i64 | 0 to max | plain | when it landed | not known |
| 16 | `landing` | u64 | 0 to max | plain | number of the landing, in the log of the landing order | not known |
| 24 | `item.seq` | u64 | 0 to max | plain | the item, when the landing order knows the key | all three 0: none, or only `item_number` is known |
| 32 | `item.cluster` | u32 | 0 to max | plain |  | with `item.seq` |
| 36 | `item.epoch` | u32 | 0 to max | plain |  | with `item.seq` |
| 40 | `commit` | u8[32] | any | plain | id of the commit, left in the field, the rest 0 | never; a reader refuses it |
| 72 | `project` | u32 | 1 to max | plain |  | refused |
| 76 | `item_number` | u32 | 0 to max | plain | the `NUMBER` of the line `Item:` | none, or not known |
| 80 | `folders_bytes` | u16 | 1 to 8,192 | part | the folders, each with a zero byte behind it | refused |
| 82 | `folders` | u16 | 1 to max | plain | how many | refused |
| 84 | `id_bytes` | u8 | 20 to 32 | plain | 20 or 32 | refused |
| 85 | `joined` | u8 | 0 to 1 | plain | 1: too many, some are named by the folder above | each folder stands there itself |
| 86 | `source` | u8 | 1 to 2 | plain | 1 the program that reads git, 2 the landing order | refused |
| 87 | `spare` | u8 | 0 to 0 | plain |  |  |

A commit counts once for each project. **The folder with an empty name is the root:** files that lie directly there. It hits only a text about the root, except with `joined` 1, then everything below it.

### 13 `docs.refused`: 40 bytes

Something was not done, and why. It changes no document. It ends the open save or the waiting paper that `about` names.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `about` | u64 | 1 to max | plain | number of what was refused: a `call.asked`, `paper_agreed`, `version_set` or `folders_landed` | refused |
| 8 | `document` | u32 | 0 to max | plain | the document as it was asked for. With reason 21 the one that holds the text, with `held` 1 the one that keeps the part that was done | a new one, or none |
| 12 | `newest` | u32 | 0 to max | plain | newest version | there is no document, or it may not be seen |
| 16 | `other` | u32 | 0 to max | plain | the document in the way | none |
| 20 | `line` | u32 | 0 to max | plain | with reason 10 or 15: line of the text, from 1 | no line |
| 24 | `reason` | u8 | 1 to 21 | plain | list below | refused |
| 25 | `form_reason` | u8 | 0 to 63 | plain | with reason 15: what `designform` said, its numbers | not asked |
| 26 | `what` | u8 | 1 to 8 | plain | 1 write, 2 state, 3 link, 4 confirm, 5 change, 6 agreed paper, 7 form of a text, 8 landing | refused |
| 27 | `held` | u8 | 0 to 1 | plain | 1: a part of it was done all the same (the text is kept, or the state was set) | nothing was done |
| 28 | `version` | u32 | 0 to max | plain | with reason 21: the version that holds this text | another reason |
| 32 | `spare` | u8[8] | 0 to 0 | plain |  |  |

`reason`: 1 there is a newer version (R1), 2 not there, 3 there, but may not be seen: **the answer to the caller says 2**, 4 an owner decides (R4), 5 it would be a circle (R2), 6 the other document is not there, 7 its state does not allow it, 8 the document, or this version of it, stands no more in the book (entries 6 and 14), 9 the book is full, 10 too many links, 11 no room for texts of links, 12 the list of all is full, 13 the store did not take the text, or did not answer within 60 seconds, 14 bad text, or a heading of a decision is missing, 15 the form cannot be read, 16 too many saves at once, 17 fields that contradict each other, 18 pages whose item was closed without a design, 19 this caller may not do it, 20 a newer paper is here already (only after a fault of the link), 21 the same text is there already, in a document that is a draft or current. **21 is no fault:** the caller is told "it is there, as version N". A call that only reads writes no `refused`, the caller gets the answer alone.

### 14 `docs.version_wanted`: 72 bytes

A step of `read_document`: the text of this version is to be read. A handler can open a stored text only when the record it handles holds the digest.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 1 to max | plain | number of the `call.asked` | refused |
| 8 | `answer_to` | u64 | any | plain | the connection that waits | nobody waits |
| 16 | `digest` | u8[32] | any | plain | the text of that version, a stored text | never; a reader refuses it |
| 48 | `document` | u32 | 1 to max | plain |  | refused |
| 52 | `version` | u32 | 1 to max | plain |  | refused |
| 56 | `offset` | u32 | 0 to 65,535 | plain | where the page begins | at the beginning |
| 60 | `bytes` | u32 | 0 to 65,536 | plain | length of the whole text | not known: the document has left the book |
| 64 | `run` | u64 | 0 to max | plain | the run that gets the text, its `seat_given` | no agent, or not known which run |

The right to read was asked before it was written. `offset` is below `bytes` where that is known; else the text itself says it, and an `offset` behind its end gives an empty page. The book has the digests of the last 8 versions; an older one can be neither read nor brought back by a call (reason 8). **`run` stands here because this is the only record that says what a run was given**: `document` and `version` lead to the `origin`. Until the application says which run calls it is 0; then nothing here says what a run was given, and the crew has to take the worst origin, 4.

### 15 `docs.changed`: 40 bytes and a text of at most 240

Title, project, kind or class of a document are other ones. **It says the whole new state of the four,** as far as it is known. Text: `title`.

| At | Field | Type | Range | Role | Meaning | 0, and not known |
|---:|---|---|---|---|---|---|
| 0 | `call` | u64 | 0 to max | plain | number of the `call.asked` that asked for it | not by a call |
| 8 | `run` | u64 | 0 to max | plain | run of the agent that wrote or said it, its `seat_given` | no agent, or not known which run |
| 16 | `document` | u32 | 1 to max | plain |  | refused |
| 20 | `project` | u32 | 1 to max | plain | as it holds from now on | refused |
| 24 | `person` | u32 | 0 to max | plain | who; for an agent, for whom it works | nobody of ours, or not known |
| 28 | `title_bytes` | u16 | 0 to 200 | part | the title | not known, the old one stays: exactly for a document that has left the book, without the bit 1 in `said` |
| 30 | `kind` | u8 | 1 to 6 | plain | the same | refused |
| 31 | `class` | u8 | 1 to 2 | plain | the same | refused |
| 32 | `author_kind` | u8 | 1 to 4 | plain | 1 owner, 2 user, 3 agent, 4 program | refused; not known is written as 3 |
| 33 | `said` | u8 | 1 to 15 | plain | what was asked for, bits added up: 1 title, 2 project, 4 kind, 8 class | refused |
| 34 | `title_seal` | u8 | 0 to 0 | plain | later: version of the key that sealed it | plain |
| 35 | `spare` | u8[5] | 0 to 0 | plain |  |  |

At least one of the four is another one than before, and `said` has its bit. From class owner to team only an owner may change it: it shows the text to more people. Another project does that too; who may, says the row of the call. R4 holds for a decision and for what is to become one.

## What 0 and "not known" mean over all entries

| Sort of field | 0 | Not known |
|---|---|---|
| `person` | nobody of ours | the same. It never means "the owner" |
| `author_kind` | cannot be | 3, agent, in every entry, the papers too: it has the fewest rights |
| `origin` | cannot be | 4, foreign: the safe side |
| `class` | cannot be, but in `text_wanted` for a document that exists | 2, owner: hidden is the safe side |
| `project` | cannot be, but in `text_wanted` for a document that exists | the call is refused. Whose project it is decides who sees it |
| key of an item | no item, or only the short number is known: look at `item_number` | the same |
| `run`, `call`, `agreed`, `settled`, `ask`, `landing` | there was none | the same. Without `agreed`, `author_kind` says whether an agent wrote it; with it only `run` can |
| `written_us`, `agreed_us` | the time in the head is right, also when that one is not known | -1 |
| `since_us` | refused: a forgotten field | -1, only with `early` 1 |
| `landed_us` | not known | |
| digest | none | cannot happen where a text is meant |
| `bytes` | in `text_taken`: nothing was taken | in `version_wanted`: 0 |
| `title_bytes` in `changed` | not known, the old title stays | the same |
| `seen` | the caller did not say it | counts as "up to now" |
| `state` in `text_wanted`, `how` in `version_set` | not said; not from an approval | |
| choices that begin at 1 | outside the range, so a forgotten field is refused | |
| `spare`, `merged`, the seals of 0 to 0 | the only value | |

## Fields that can grow later

The hash holds name, place, type, size and role of each field and the longest tail, not the range. So these can get a meaning without a new entry. **A wider range goes out to the readers first** (`docs/architecture.md` 6.4).

| Field | Could become |
|---|---|
| `merged` in `version_set` | the second text that went into a joined version (Automerge). `base` stays the first one |
| `text_seal`, `title_seal`, `target_seal` | the version of the key of `person`. Tails have 40 bytes of room for title and target already |
| `spare`, 6 bytes, in `opened` | a language, a day to look again as days since 1970 |
| `spare`, 5 bytes, in `state_set` and in `changed` | another reason in numbers |
| `spare` in `text_wanted`, `paper_agreed`, `item_closed` | small choices |
| `spare`, 7 bytes, in `version_set`; 8 in `linked` and in `refused` | small choices, such as the kind of whoever wrote an agreed text. An `origin` of the short text in `linked`, `state_set` or `changed`: 0 would keep today's rule |
| `kind`, `relation`, `target_kind`, `cause`, `reason`, `how`, `why`, `result`, `what` | new numbers at the end |
| `version_wanted` | nothing, all 72 bytes are used. The version to compare with would be an entry of its own |
| `why_bytes`, `reason_bytes` | up to 552, the tail has the room. The longest tail itself can never grow |
