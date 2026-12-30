# faults.fault catalog

The catalog of the system `faults` (scope 1, kinds from 4,096): a fault, its kind, the answer to it, the proof of that answer, and how it was closed.
These events are kept for ever: a field never changes, a range only grows, a new entry comes at the end. No module writes or reads them yet.

A fault is **the number of its first `fault.opened`**. `fault.` stands in front of each entry because `lib/rt/evcat` wants the name of the part there.

## Entries, with who sends and who reads

`keep` is the module `fault_keep`, `ask` is `fault_ask`, `link` is the link of the factory between the work items, the questions and the faults. All three are
still to come. After the semicolon stand the readers in other systems; the lake is the store for later questions. `keep` folds each `fault.` entry, also its own.
From 16 on the entries come from the libraries `call`, `declare`, `caller`, `clock` and `io`. There `rows` is `declare.rows` of `lib/mod/declare`, which says what
tools there are; the front is the system that takes the calls in; the directory is the list of persons that answers who somebody is.

| Index | Entry | Bytes | Text behind it | Says | Sent by | Read by |
|---|---|---|---|---|---|---|
| 0 | `fault.opened` | 48 | | an item is a fault, or has come to its landing or its guard | link | keep, ask; lake |
| 1 | `fault.refused` | 32 | | the book does not take it, and why | keep | keep; items, lake |
| 2 | `fault.kinded` | 80 | name of the kind, 1 to 120 | which kind of fault it is, who wrote it and where | ask | keep, ask; lake |
| 3 | `fault.answered` | 56 | name of the check, 0 to 256 | what shall stand guard | ask | keep, ask; lake |
| 4 | `fault.proven` | 96 | | the table of the proof was judged, and it holds | ask | keep; lake |
| 5 | `fault.excuse_wanted` | 64 | name of the kind, 0 to 120, then the reason, 1 to 2,088 | somebody asks for an exception, or says it was no fault | ask | keep, ask, link; as a question the items |
| 6 | `fault.excused` | 40 | | an owner said yes to that question | link | keep; lake |
| 7 | `fault.control_wanted` | 104 | name of the kind, 0 to 120 | work is wanted: name the kind, or make the guard | keep | keep, link; as a find the items |
| 8 | `fault.sweep_wanted` | 112 | name of the kind, 1 to 120 | two faults of one kind: look for more in this project | keep | keep, link; as a find the items |
| 9 | `fault.work_closed` | 48 | | a piece of work is closed, and how | link | keep, ask |
| 10 | `fault.wish_lost` | 24 | | a wish became no piece of work | link | keep |
| 11 | `fault.excuse_lost` | 32 | | a question ended without the yes of an owner | link | keep, ask |
| 12 | `fault.work_undone` | 24 | | work went back, or its landing was taken back | link | keep, ask |
| 13 | `fault.closed` | 80 | | the fault is closed, how, and what it rests on | keep | keep; items, lake |
| 14 | `fault.opened_again` | 48 | | a closed fault is open again | keep | keep; lake |
| 15 | `fault.guard_failed` | 40 | | the cause came back although its guard was proven | keep | keep; lake |
| 16 | `call.asked` | 32 | the arguments | a call of one of our tools | `call.unwrap`, from the front | ask |
| 17 | `call.reply` | 16 | the answer | the answer to it | ask | the front |
| 18 | `declare.row` | 48 | what the tool is | one tool of ours | rows | rows; the front |
| 19 | `caller.ask` | 16 | who it is | who is this caller? | ask | the directory |
| 20 | `caller.known` | 16 | who it is | it is this person | the directory | ask |
| 21 | `caller.refused` | 16 | who it is | nobody we know | the directory | ask |
| 22 | `clock.tick` | 16 | | the time | the driver of the clock | keep, rows |
| 23 | `clock.wake` | 8 | | wake me then | keep, rows | the driver of the clock |
| 24 | `io.blob_part` | 24 | the piece | a piece of the words of a wish, or of the table of a proof | keep, ask | the driver of the store |
| 25 | `io.blob_close` | 32 | | that was the last piece | keep, ask | the driver of the store |
| 26 | `io.blob_stored` | 56 | | it is stored, or why not | the driver of the store | keep, ask |

## Fields

Each field with its place, type and range. "key" is 16 bytes: `seq` u64, `cluster` u32, `epoch` u32; all three are 0 or none is. "not 0" begins at 1. A u64 or
i64 ends at 2^63 - 1, but `kind`, `check`, `check_version` and `cause` take every value. "only 0" is a free byte: plain and not reserved, so it can still
get a meaning.

| Entry | Fields |
|---|---|
| `fault.opened` | 0 `item` key, not 0; 16 `back` key; 32 `project` u32, not 0; 36 `item_number` u32, not 0; 40 `when` u8, 1 to 8; 41 `seen` u8, 0 to 16; 42 `origin` u8, 1 to 4; 43 `public` u8, 0 to 1; 44 `later_1` u32, only 0 |
| `fault.refused` | 0 `opened` u64, not 0; 8 `item` key, not 0; 24 `project` u32, not 0; 28 `reason` u8, 1 to 16; 29 `when` u8, 1 to 8; 30 `public` u8, 0 to 1; 31 `later_1` u8, only 0 |
| `fault.kinded` | 0 `fault` u64, not 0; 8 `kind` u64; 16 `writer` u64; 24 `run` u64; 32 `tree` u8[32]; 64 `person` u32; 68 `name_bytes` u16, 1 to 120; 70 `tree_form` u8, 0 to 3; 71 `written_by` u8, 1 to 8; 72 `said_by` u8, 1 to 3; 73 `origin` u8, 1 to 4; 74 `later_1` u16, only 0; 76 `later_2` u32, only 0 |
| `fault.answered` | 0 `fault` u64, not 0; 8 `item` key, not 0; 24 `check` u64; 32 `run` u64; 40 `person` u32; 44 `check_name_bytes` u16, 0 to 256; 46 `answer` u8, 1 to 16; 47 `sees` u8, 0 to 8; 48 `said_by` u8, 1 to 3; 49 `origin` u8, 1 to 4; 50 `later_1` u16, only 0; 52 `later_2` u32, only 0 |
| `fault.proven` | 0 `fault` u64, not 0; 8 `answered` u64, not 0; 16 `check` u64; 24 `check_version` u64; 32 `proof_bytes` u64, not 0; 40 `proof_hash` u8[32]; 72 `good` u32; 76 `good_wanted` u32; 80 `person` u32; 84 `repeats` u16; 86 `real_finds` u16; 88 `parts_wanted` u16, not 0; 90 `parts_held` u16, not 0; 92 `said_by` u8, 1 to 3; 93 `later_1` u8, only 0; 94 `later_2` u16, only 0 |
| `fault.excuse_wanted` | 0 `fault` u64, not 0; 8 `item` key; 24 `run` u64; 32 `until_us` i64; 40 `person` u32; 44 `project` u32, not 0; 48 `item_number` u32, not 0; 52 `name_bytes` u16, 0 to 120; 54 `reason_bytes` u16, 1 to 2,088; 56 `reason_seal` u8, 0 to 255; 57 `said_by` u8, 1 to 3; 58 `origin` u8, 1 to 4; 59 `public` u8, 0 to 1; 60 `asks` u8, 1 to 8; 61 `later_1` u8, only 0; 62 `later_2` u16, only 0 |
| `fault.excused` | 0 `fault` u64, not 0; 8 `ask` key, not 0; 24 `until_us` i64; 32 `person` u32, not 0; 36 `asks` u8, 1 to 8; 37 `later_1` u8, only 0; 38 `later_2` u16, only 0 |
| `fault.control_wanted` | 0 `fault` u64, not 0; 8 `item` key, not 0; 24 `kind` u64; 32 `writer` u64; 40 `words_bytes` u64, not 0; 48 `words_hash` u8[32]; 80 `project` u32, not 0; 84 `item_number` u32, not 0; 88 `round` u16, not 0; 90 `name_bytes` u16, 0 to 120; 92 `what` u8, 1 to 8; 93 `why` u8, 1 to 16; 94 `origin` u8, 1 to 4; 95 `public` u8, 0 to 1; 96 `later_1` u32, only 0; 100 `later_2` u32, only 0 |
| `fault.sweep_wanted` | 0 `kind` u64; 8 `first` u64, not 0; 16 `second` u64, not 0; 24 `writer_first` u64; 32 `writer_second` u64; 40 `item` key, not 0; 56 `words_bytes` u64, not 0; 64 `words_hash` u8[32]; 96 `project` u32, not 0; 100 `round` u16, not 0; 102 `name_bytes` u16, 1 to 120; 104 `origin` u8, 1 to 4; 105 `public` u8, 0 to 1; 106 `later_1` u16, only 0; 108 `later_2` u32, only 0 |
| `fault.work_closed` | 0 `item` key, not 0; 16 `other` key; 32 `cause` u64; 40 `project` u32, not 0; 44 `cause_kind` u8, 0 to 32; 45 `item_how` u8, 1 to 16; 46 `item_kind` u8, 1 to 32; 47 `later_1` u8, only 0 |
| `fault.wish_lost` | 0 `cause` u64; 8 `project` u32, not 0; 12 `cause_kind` u8, 1 to 32; 13 `lost_by` u8, 1 to 8; 14 `code` u8, 1 to 64; 15 `later_1` u8, only 0; 16 `later_2` u64, only 0 |
| `fault.excuse_lost` | 0 `fault` u64, not 0; 8 `until_us` i64; 16 `own` u32; 20 `project` u32, not 0; 24 `asks` u8, 1 to 8; 25 `lost_by` u8, 1 to 8; 26 `code` u8, 1 to 64; 27 `later_1` u8, only 0; 28 `later_2` u32, only 0 |
| `fault.work_undone` | 0 `item` key, not 0; 16 `undone_why` u8, 1 to 16; 17 `later_1` u8, only 0; 18 `later_2` u16, only 0; 20 `later_3` u32, only 0 |
| `fault.closed` | 0 `fault` u64, not 0; 8 `item` key, not 0; 24 `because` u64, not 0; 32 `check` u64; 40 `other` u64; 48 `until_us` i64; 56 `kind` u64; 64 `project` u32, not 0; 68 `how` u8, 1 to 16; 69 `how_before` u8, 0 to 16; 70 `seen` u8, 0 to 16; 71 `answer` u8, 0 to 16; 72 `sees` u8, 0 to 8; 73 `public` u8, 0 to 1; 74 `later_1` u16, only 0; 76 `later_2` u32, only 0 |
| `fault.opened_again` | 0 `fault` u64, not 0; 8 `item` key, not 0; 24 `closed` u64, not 0; 32 `until_us` i64; 40 `project` u32, not 0; 44 `reopened_by` u8, 1 to 16; 45 `public` u8, 0 to 1; 46 `later_1` u16, only 0 |
| `fault.guard_failed` | 0 `fault` u64, not 0; 8 `again` u64, not 0; 16 `check` u64; 24 `check_version` u64; 32 `project` u32, not 0; 36 `answer` u8, 1 to 16; 37 `sees` u8, 0 to 8; 38 `public` u8, 0 to 1; 39 `later_1` u8, only 0 |

## What the fields say

- The number, the cause and the time of an event stand in its head and are not repeated. `until_us` counts like that time.
- `fault`, `answered`, `because`, `closed`, `opened`, `again`, `first`, `second` are numbers of events of this log. `writer`, `writer_first`, `writer_second`, `run`: numbers of
  runs. `item`, `back`, `other` are pieces of work, `ask` is a question; each with its whole key.
- `kind` and `check` are the numbers of the names behind the record, from `lib/fmt/nameno`: the first 8 bytes of the SHA-256, the smallest first. The number 0
  of a kind becomes 1; a check with the number 0 is refused. The name of a check is `project:name`.
- `project`: the number of the project in the settings. `item_number`: the short number of the item.
- `back`: the older item whose cause came back. `again`: the new fault that it became.
- `person` is a number, never a name. In `excused` it is the owner who signed.
- `words_bytes` and `words_hash`: the words for the agent, stored outside. `proof_bytes` and `proof_hash`: the table of the proof.
- `good` of `good_wanted` older versions stayed quiet; `real_finds` more had a real old fault and count neither way. `repeats`: runs with the same answer.
- `round`: how often this was asked, from 1. `own`: the low 32 bits of the number of `excuse_wanted`.
- `public` 1: everybody may see it. 0 is the careful side.

What 0 means, where it is allowed:

| Field | 0 |
|---|---|
| `writer` | no run, and `written_by` says why. In a wish: nobody is barred |
| `tree`, `tree_form` | the tree was not found, both together |
| `kind` | none yet, or it never got one. In `kinded` and `sweep_wanted` it is refused |
| `check` | what stands guard has no name: only with `answer` 1, or in `closed` with another `how` than 1 |
| `check_version` | what stands guard is no test and no check |
| `item` in `excuse_wanted` | the piece of work is closed or lost |
| `until_us` | no end, and `asks`, `how` or `reopened_by` says why. A forgotten end is refused, so it never becomes an exception for ever. Only in `excuse_lost` with `lost_by` 3 it means "not said here": the wish can have an end, and `own` finds the wish |
| `own` | `lost_by` is 4 or 5, where the number is not said; `asks` and `until_us` find the wish |
| `person`, `run` | no person of ours, no agent. Never "the owner" |
| `seen` | not said |
| `how_before` | it was open |
| `answer` and `sees` in `closed` | nobody chose an answer; it is no test |
| `reason_seal` | the reason is plain |

### Numbers of the choices

A number never changes its meaning. `fault_codes.h` has them, `fault_codes_test` pins them. The ranges leave room.

| Field | Numbers |
|---|---|
| `when` | 1 the item was opened, 2 it waits at its guard, 3 it goes to its landing |
| `seen` | 1 production, 2 end-to-end test, 3 explorer, 4 reader, 5 alarm, 6 red main, 7 test run |
| `origin` | 1 owner, 2 user, 3 factory, 4 foreign: the worst of all it was made from. Not known is 4 |
| `written_by` | 1 looked for and not found, 2 a run, 3 a person of ours, 4 nobody of ours, 5 before runs were recorded |
| `tree_form` | 1 a tree of git with 20 bytes and the rest 0, 2 one with 32 bytes, 3 the digest of `lib/ds/treerows` |
| `answer` | 1 impossible by design, 2 a line in a test, 3 a smaller test, 4 a new check, 5 a limit, 6 an alarm, 7 a rehearsal |
| `sees` | 1 from one module, 2 from several together, 3 only from outside |
| `said_by` | 1 a person, 2 an agent, 3 a program |
| `what` | 1 find and name the kind, 2 make the guard |
| `why` | 1 the item waits at its guard, 2 no kind for 24 hours, 3 the work ended without it, 4 an exception is over, 5 at once, 6 the wish before was not taken |
| `how`, `how_before` | 1 a proven guard, 2 an exception, 3 a double, 4 an owner said it was no fault |
| `reopened_by` | 1 the exception is over, 2 the guard is out of the tree again |
| `reason` | 1 the book is full, 2 the record contradicts itself |
| `asks` | 1 stay without a guard for a time, 2 it was no fault |
| `lost_by` | 1 the items counted it, 2 the items refused it, 3 the question was refused, 4 sent back by a person, 5 withdrawn |
| `code` | the number in that word of the items or the questions, only to be read |
| `cause_kind` | the list of the items: 3 guard wanted, 4 sweep, 14 name of a kind |
| `item_how` | the list of the items: 1 approved, 2 done, 3 dropped, 4 double, 5 replaced, 6 already done |
| `item_kind` | the list of `lib/ds/itembook`, 1 to 10 |
| `undone_why` | 1 a figure got worse, 2 a landing was taken back, 3 a person sent it back, 4 the answer of the build was withdrawn, 16 it goes back before its landing |

`parts_wanted` and `parts_held` are bits: 1 red before the repair, 2 green after it, 4 red again without it, 8 the same answer in 20 runs, 16 quiet on the good
versions, 32 the mistake cannot be built any more, 64 the fault was played and the answer came. What was asked for stands in the record, so a later rule never makes an old proof wrong.

## Rules over several fields

The catalog looks at one field at a time. `fault_sound.h` has the rest: `fault_sound` says whether a whole record holds together. Who sends asks it first; who folds
refuses the record. **What it takes once it must take for ever.**

It refuses:

- a key of which only a part is 0; an unknown number in `when`, `answer`, `asks`, `what`, `how`, `item_how`, `lost_by` and `parts_wanted`, because something is decided by it.
  New numbers in `seen`, `why`, `reason`, `reopened_by`, `undone_why`, `written_by`, `sees`, `how_before`, `item_kind` and in `cause_kind` of `work_closed` pass; they are
  shown as "other";
- a `kind` or `check` that is not the number of the name behind it; a name of a kind with anything but `a` to `z`, `0` to `9`, `-` and single blanks inside; a name of
  a check with `//`, with a control byte, or that is no UTF-8;
- `written_by` 2 without `writer` or the other way round; `tree` without `tree_form` or the other way round; `tree_form` 1 with something behind 20 bytes;
- `said_by` 1 without `person`, 2 without `run`, and 2 in `proven`: an agent hands in no proof;
- in `answered`, `guard_failed` and `closed` with `how` 1: an `answer` but 1 without `check`;
- `sees` with an answer that is no test (0, 1, 5, 6, 7), or a test (2, 3, 4) without it;
- in `proven`: a hash of zeros, a wanted part that is not held, a held bit 16 with less `good` than `good_wanted` or with a `good_wanted` below 30, a held bit 8
  with fewer than 20 `repeats` (both also when the part was not wanted), a `check_version` without `check`. It cannot know the answer; who folds compares with the book;
- in `excuse_wanted`, `excused` and `excuse_lost` with `lost_by` 4 or 5: `until_us` 0 when `asks` is 1, or not 0 when it is 2;
- in `excuse_wanted`: a `reason_seal` without `person`; a plain reason above 2,048 bytes;
- in both wishes a `words_hash` of zeros; `what` 2 without a kind;
- in `work_closed`: only one of `cause` and `cause_kind`; `item_how` 4 without `other`;
- in `wish_lost`: a `cause` of 0; a `cause_kind` other than 3, 4 and 14; a `lost_by` other than 1 and 2; a `code` that means "it still waits" or "is open already"
  (1, 2 and 5 with `lost_by` 1, 7 with `lost_by` 2);
- in `excuse_lost`: a `lost_by` other than 3, 4 and 5.

It asks for the following, and refuses a record that has it otherwise:

| In | When | Then | Else |
|---|---|---|---|
| `guard_failed` | `answer` is 2, 3 or 4 | `check_version` is not 0 | it is 0 |
| `closed` | `how` is 2 | `until_us` is not 0 | it is 0 |
| `closed` | `how` is 3 | `other` is not 0 | it is 0 |
| `closed` | `how` is 1 | `answer` is not 0, and `check` is not 0 unless `answer` is 1 | `check` is 0; `answer` is free |
| `opened_again` | `reopened_by` is 1 | `until_us` is not 0 | it is 0 |
| `excuse_lost` | `lost_by` is 3 | `own` is not 0, `until_us` is 0, and `code` is not 5 ("is open already") | `own` is 0; `code` is free |

## Texts of people

The name of a kind and of a check is always plain. It goes into titles that can become public, so **it holds no fact about a person, no customer and no name of a
machine**; no program can check that. The reason of an exception is plain, or sealed with the key of `person`: at most 2,048 bytes and 40 for the seal. The edge seals, no
module here opens anything. The words of a wish quote nothing of the incident. `written_by` 3 names nobody.

For a copy without content the two names, the reason, `words_hash`, `words_bytes` and the lengths of the texts are content; the numbers are not.

## Who writes what on what

This is the plan for the two modules. No test here holds it. It leaves out what they write of the libraries, from entry 16 on.

| On | Module | Writes |
|---|---|---|
| `fault.opened` | keep | `refused`, `guard_failed`, `closed` |
| `fault.proven`, `fault.excused`, `fault.work_closed` | keep | `closed` |
| `fault.work_undone`, `clock.tick` | keep | `opened_again`, `closed` |
| `io.blob_stored` | keep | `control_wanted`, `sweep_wanted` |
| `call.asked`, `caller.known`, `caller.refused` | ask | `kinded`, `answered`, `excuse_wanted` |
| `io.blob_stored` | ask | `proven` |

Nothing is written on `answered`, `excuse_wanted`, `wish_lost`, `excuse_lost` and on what keep sends itself, so there is no ring.

## Files

`fault.lock` is the output of `python3 -I -B tools/evlock.py write systems/factory_faults/fault/catalog`. Tests, all in `tests/`:

- `fault_lock_test`, `fault_rows_test`, `fault_codes_test`: the lock, every field against a table of the plan, the numbers above.
- `fault_payload_test`: the smallest and the largest record, each range at its edges and one beyond, each free byte, each text at its longest and one byte more.
- `fault_names_test`, `fault_sound_test`, `fault_sound_wishes_test`: the numbers of names, and each rule above from both sides.
- `fault_wish_test`: a wish alone is enough for a piece of work, an excuse alone for a question. What stands there is no layout of the items.
- `fault_stories_test`: the 375 records of the 18 invented stories in `fault_stories.txt`. The lines with `=` say what the book holds then; they are for `fault_keep`, no test reads them yet.
- `fault_sound_fuzz`: changed good records and any bytes; what `fault_sound` takes is looked at again with rules written a second time.
