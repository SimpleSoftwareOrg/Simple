# resilience library catalog

What is known about machines, lists and copies, and what is dangerous about it: 19 permanent entries, for screens, notices and reports.

**`resilience.act_unknown` is an act on the outside world of which nobody knows whether it was done: it may be done, or may still happen.** It is
never done again by itself. A person looks and decides.

**Only changes are stored, never signs of life.** On a quiet day only `outside_seen` comes, once an hour for each set. A "list" is one application with
all its systems, a "copy" is that list on one machine, and the witness, which votes and holds nothing, is a machine here too.

This folder holds the entries, their numbers and the checks. The modules and drivers named below come with the issues that stand beside them; the
subsystem that takes the entries is `systems/resilience/watch`, with the modules `sight` (#1340), `restarts` (#1341) and `outside` (#1342).

## Who sends, who reads, how often

| Index | Entry | Bytes | Who sends it | Who reads it | How often at most |
|---|---|---|---|---|---|
| 0 | `resilience.machine_seen` | 24 | the reporter, from the signs of life (#1233) and the answers of the witness | `sight`, `restarts` | at a change; for a machine that flaps, about twice in 5 s, because `silent` takes 5 s |
| 1 | `resilience.list_seen` | 72 | the reporter, and the program that leads the list, from `listhost_changes` (#1528) | `sight`, `restarts` | at a change of writer, sets or reason; the place alone is no change |
| 2 | `resilience.copy_seen` | 40 | the same, from `listhost_changes` and `listcopy` (#1516) | `sight`, `restarts` | at a change of state, disk or reason |
| 3 | `resilience.tail_aside` | 40 | the same | `sight` | once for each return with a tail that nobody else has |
| 4 | `resilience.act_unknown` | 56 | the application that acts, in the step in which `outact` ends a wish as unknown (#1505) | notices, the factory | once for each act |
| 5 | `resilience.event_aside` | 40 | the program whose host did it (#1542, #1545). With state 2 nobody can write its list, so the reporter, from the signs of life (#1233) | `sight`, notices, the factory | once for each event and state |
| 6 | `resilience.file_missing` | 64 | the program that leads the list, from `blobcopy` (#1337) | `sight` | once missing, once there again; at most 64 open at a time, the next one is told when one has ended |
| 7 | `resilience.files_seen` | 40 | the program on the machine `from`, from `tailcopy` (#1338, #1549) | `sight` | at a change of state, place or `left_out`; `drops` when it leaves 0 and when it reaches 0, in between once a minute |
| 8 | `resilience.way_seen` | 24 | the reporter, from the driver `buslink` (#1527, #1549) | `sight` | at a change; `lost` comes after 60 s without a sign |
| 9 | `resilience.outside_seen` | 56 | `tools/outsidemark`, through the reporter (#1342) | `outside` | when the line of the set changed: one an hour for each set. **The only entry of a quiet day** |
| 10 | `resilience.restart_asked` | 24 | the reporter, from bit 0 of `marks` (#1552); later a person | `restarts` | once for each key, once more when it is taken back |
| 11 | `resilience.machine_busy` | 16 | the reporter, from `jobs` and `marks` | `restarts` | only while the machine is being emptied: once at its begin, then at a change |
| 12 | `resilience.hold_restart` | 32 | the reporter, from bit 1 of `marks`; later others | `restarts` | twice for each step of a release |
| 13 | `resilience.empty_machine` | 24 | `restarts` (#1341) | the program on each machine (#1552), `sight`, notices, the factory | twice for each try, with a pause between two tries (entry 13) |
| 14 | `resilience.restart_now` | 24 | `restarts` | the program on that machine (#1552), `sight` | once for each `empty_machine` 1 |
| 15 | `resilience.restart_done` | 32 | `restarts` | `sight` | once for each open wish: one restart ends all wishes of that machine |
| 16 | `resilience.hand_over` | 24 | `sight` (#1340): home. `restarts`: away from a machine that is emptied | the program that leads the list, then `leadrule` (#1392); `sight`, `restarts` | one for each list in 10 minutes |
| 17 | `resilience.warned` | 48 | `sight`, `restarts`, `outside` (#1342) | the module that warned, notices, the factory, the report of the morning | once for each cause, as long as it lasts |
| 18 | `resilience.over` | 48 | the module that warned | the same | once for each `warned` |

## Rules for all entries

- Every entry is external and consumed, and none has a tail. Below, the prefix `resilience.` is left out.
- `systems/resilience/watch/catalog` gives the entries their numbers and adds `clock.tick` and `clock.wake`: nothing can happen "after 60 s" without them.
- Time, number and cause stand in the head and are not repeated. A time in a field is a time that differs from that of the head: microseconds since 1970, like the head.
- **`machine` is 1 to 31**, the one number that a machine has everywhere (#1543). Node 0 of `nodework` stays unused, and a machine that runs jobs has 1 to 23. The witness is a machine here and has a number.
- **A set of machines** is a u64 in which bit n is machine n. Bit 0 is never set, and the check refuses it.
- **`boot`** is any 64 bits, so it has no range. `evcat` cannot hold a range above 2^63 - 1.
- **`set`** is a word from the settings, `[a-z][a-z0-9-]*`, at most 16 bytes, the rest zeros. A longer one is refused when the settings are read (#1549), not here. It never holds a name of a person, a customer or a machine.
- **A count or a length of time that does not fit** is written as the largest value of its field, and that value means "that much or more". It is never cut to its lower bits.
- **The whole name of an event or act** is `cluster`, `list`, `writer`, `system`, `seq` (#1238). `writer` is the number under which it was **written.**
- `max` is 2^63 - 1 for u64 and i64, 4,294,967,295 for u32. "any" is a field without a range. All fields are plain, none is reserved: the hash holds the role and not the range, so a range may grow and a role may not.
- **What crosses into another program has room.** Five entries go to the factory (#1760): `act_unknown`, `event_aside`, `warned`, `over`, `empty_machine`. Eight can come from the program `fleet` on another machine ("Who tells", below): `list_seen`, `copy_seen`, `tail_aside`, `act_unknown`, `event_aside`, `file_missing`, `files_seen`, `way_seen`. The other side may be older, and one number outside its range would stop the whole way. So their codes and bits have the range to 255 from the first day. **Unknown: shown as not known, never as good.** It ends no warning, a copy with it is not whole, and the record is never dropped.
- `evcat` checks each range alone. The rules under "Two fields", "refused by the check" and the form of `set` stand in `resilience_checks.h` (target `:checks`), one `resilience_NAME_sound` for each entry that has such a rule. `machine_seen`, `tail_aside`, `act_unknown` and `way_seen` have none. The checks judge only numbers that they know, and never whether one time lies after another. **A driver asks before it pushes**: a value outside its range closes the host, and with it everything on this machine.

**Reporter** below is the program that holds the list with the system `resilience` as its writer. Only it can store something there. So while its own machine is lost, nothing is stored at all: **no `machine_seen` 2 or 3 names the machine of the last `rt.writer`, and no `list_seen` says that nobody writes this list.** The next writer tells it afterwards, with `gap_from_us` (story 5; the stories lie in `tests/resilience_stories.txt`).

**Who tells.** Of a list that another machine writes, the reporter sees only this: who writes it with which number, the votes and the place (`known` 1 and 8); its own copy; a copy that gives no sign (state 4); and, while nobody writes, the reason and an event that holds the list (`event_aside` 2). All else only the writer of that list knows: `reason`, `whole`, `asides`, the gap, its copies, its files, an act with an unknown end, an event put aside. Its program stores that in its own list, as the entry of this catalog, and it comes over a `way` of `buslink` (#1549). The same holds for `files_seen` from another machine. `by_itself` is a setting that both know. **The reporter never guesses the rest:** it leaves out the bit and says `reason` 0. So one fact can have two tellers:
- What comes over a way is not compared with the state first. A repeat changes nothing, and `since` stays.
- **Of a list that the reporter leads itself** it tells all but the acts directly: one program holds both lists. It does not store that in the other list too, else it would come twice. Over the way (inside one program a wire in memory, #1527) come only an act, which the step of `outact` stores there, and what the writer before had stored and list 1 did not have yet.
- When list 1 moves away and the old reporter goes on writing its other list, it stores its whole picture of that list there once: what it had told directly may be lost with the tail of list 1.
- Such a late word is put right. A `list_seen` with a lower `number` than the state has changes nothing. A new writer tells its whole picture once when it begins; when it is the reporter, its next comparison with the state does it ("Repeats").
- `reason` 0 says nothing: the fold keeps the last reason of the same `writer` and `number`.

## The fields

### 0 `resilience.machine_seen`: 24 bytes

What the reporter knows about one machine. Key: `machine`.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `boot` u64 | any | start number of the machine | not known: the witness does not tell it |
| 8 | `heard_us` i64 | 0 to max | the last sign from it before this change | never heard |
| 16 | `disk` u32 | any | number of its disk, drawn anew with an empty one | not known |
| 20 | `machine` u8 | 1 to 31 | which one | refused |
| 21 | `state` u8 | 1 to 4 | 1 there, 2 silent (5 s), 3 away (60 s), 4 taken out of the settings | refused |
| 22 | `spare_bytes` u8[2] | 0 to 0 | for later | not told |

### 1 `resilience.list_seen`: 72 bytes

One list, that is one application with all its systems. Key: `list`. A part whose bit in `known` is missing is 0 and says nothing; the fold keeps what it had.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `place` u64 | 0 to max | end of the list at this moment | with bit 8: empty |
| 8 | `whole` u64 | 0 to 4,294,967,294 | the set of whole copies **as the voters agreed** | with bit 2: no vote about it yet |
| 16 | `voters` u64 | 0 to 4,294,967,294 | who has a vote for this list | with bit 1: one machine without votes |
| 24 | `votes` u64 | 0 to 4,294,967,294 | of these, who answers and remembers | with bit 1: none |
| 32 | `forgot` u64 | 0 to 4,294,967,294 | of these, who answers but has lost its memory (empty disk) | none |
| 40 | `gap_from_us` i64 | 0 to max | from here until this event nobody could write | with bit 4: no gap |
| 48 | `list` u32 | 1 to max | number of the list | refused |
| 52 | `number` u32 | 0 to max | number of the writer (`rt.writer`); without one now, that of the last | never had one |
| 56 | `asides` u32 | 0 to max | events put aside in this list since its begin | with bit 16: none |
| 60 | `writer` u8 | 0 to 31 | the machine that writes | nobody writes |
| 61 | `reason` u8 | 0 to 255 | see below | not told |
| 62 | `by_itself` u8 | 0 to 255 | 1 a silent writer waits for a person, 2 it is replaced by itself | not told |
| 63 | `state` u8 | 1 to 255 | 1 in use, 2 taken out of the settings | refused |
| 64 | `known` u8 | 0 to 255 | bits: 1 votes, 2 `whole`, 4 gap, 8 `place`, 16 `asides` | nothing but writer and reason is known |
| 65 | `gap_because` u8 | 0 to 255 | the reason during the gap | not told |
| 66 | `spare_bytes` u8[6] | 0 to 0 | for later | not told |

`reason` has the numbers of `leadrule` (#1392): 1 writes, 2 follows, 3 waits, 4 no majority, 5 no whole copy here, 6 only one copy, 7 held by an event, 8 hands over, 9 waits for a person. `leadrule` gives a reason for one list **on one machine.** Here it is that of the writer; without a writer it is what keeps the list as a whole: 7 before 9 before 5 before 4 before 3. "Follows" belongs to a copy and is refused here. With a writer on another machine the reporter does not see it and says 0 ("Who tells").

**State 2: the list is gone,** whatever `known` says. In all three modules its rows end: votes, copies, missing files, ways from and into it. Its warnings end with `how` 2, it counts for no warning and no restart, and what is told about it later changes nothing until a `list_seen` with state 1. The fold forgets the `number` too: a list that comes back with new files begins with 1. No old word can come after it, because its ways end with it. The same holds for a machine with `machine_seen` 4 and its rows: copies, files `from` or `into` it, wishes, holds.

Two fields: a writer goes with 0, 1, 6 or 8, nobody with 0, 3, 4, 5, 7 or 9; a writer has a `number`; `votes` and `forgot` lie inside `voters` and share no machine; what `known` does not name is 0.

### 2 `resilience.copy_seen`: 40 bytes

One list on one machine, the writer's own copy too. Key: `list`, `machine`.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `place` u64 | 0 to max | up to here everything is synced there | with bit 1: it has nothing yet |
| 8 | `differs_at` u64 | 0 to max | place at which the states were compared, only with state 3 | it does not differ |
| 16 | `list` u32 | 1 to max | the list | refused |
| 20 | `disk` u32 | any | number of the disk it lies on | not known |
| 24 | `behind_ms` u32 | 0 to max | how long ago the writer had what this copy has now; 4,294,967,295 (49.7 days) is that much or more | with bit 2: up to date |
| 28 | `differs_system` u16 | 0 to 16 | the first system whose sum differs, from 1 | it does not differ |
| 30 | `machine` u8 | 1 to 31 | where | refused |
| 31 | `state` u8 | 1 to 255 | 1 whole, 2 behind, 3 differs, 4 no sign for 5 s, 5 not compared for 60 s although events came, 6 taken out of the settings | refused |
| 32 | `reason` u8 | 0 to 255 | what `leadrule` says on that machine | not told |
| 33 | `known` u8 | 0 to 255 | bits: 1 `place`, 2 `behind_ms` | neither is known |
| 34 | `spare_bytes` u8[6] | 0 to 0 | for later | not told |

Two fields: `differs_system` is not 0 exactly with state 3, and `differs_at` is 0 without it.

### 3 `resilience.tail_aside`: 40 bytes

The end of a list that only this machine had was put aside, because the others went on without it. These events were "stored here" and no more; nothing that was called done is among them. Key: all of `list`, `machine`, `writer`, `place`.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `place` u64 | 0 to max | where the tail began | the whole list was another one |
| 8 | `bytes` u64 | 1 to max | length | refused |
| 16 | `list` u32 | 1 to max | the list | refused |
| 20 | `writer` u32 | 0 to max | number under which its first event was written | the file had no numbers yet |
| 24 | `records` u32 | 0 to max | events in it | groups without an event |
| 28 | `disk` u32 | any | the disk on which it still lies | not known |
| 32 | `machine` u8 | 1 to 31 | where | refused |
| 33 | `spare_bytes` u8[7] | 0 to 0 | for later | not told |

### 4 `resilience.act_unknown`: 56 bytes

An act on the outside world of which nobody knows whether it was done. **It may be done, or may still happen.** It is never done again by itself. Key: the whole name of its wish (#1505). `outact` ends each wish once, so each act comes once and `sight` keeps no row of it. In `fleet` it is an outlet: it goes on to the factory.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `seq` u64 | 1 to max | number of the `want` in its system | refused |
| 8 | `asked` u64 | 0 to max | the number that the asker gave to its wish. It belongs to his log, so it is shown and never compared | he gave none |
| 16 | `sent_us` i64 | 0 to max | the last moment at which it may have gone out | not known |
| 24 | `cluster` u32 | 0 to max | from `rt.writer` | the file has no numbers of writers |
| 28 | `list` u32 | 1 to max | the application | refused |
| 32 | `writer` u32 | 0 to max | number under which the wish was written | as `cluster` |
| 36 | `service` u32 | any | the service, number of that application | the service with the number 0 |
| 40 | `system` u16 | 1 to 16 | the system | refused |
| 42 | `tries` u16 | any | how often it was sent or asked for; 65,535 is that many or more | not known |
| 44 | `kind` u8 | 1 to 255 | as in `outact`: 1 again, 2 guard, 3 ask, 4 never | refused |
| 45 | `why` u8 | 0 to 255 | 1 the program ended or the writer changed after it left, 2 no answer in time, 3 the service itself does not know | not told |
| 46 | `machine` u8 | 0 to 31 | the machine from which it went out | not known |
| 47 | `spare_byte` u8 | 0 to 0 | for later | not told |
| 48 | `project` u32 | 0 to max | the project of the act, number in the settings of the factory. A notice is filtered by project, and the factory cannot look up an act of another program | none, or not known |
| 52 | `spare` u32 | 0 to 0 | for later | not told |

### 5 `resilience.event_aside`: 40 bytes

An event that ended the program. Key: its whole name and `state`.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `seq` u64 | 1 to max | its number in its system | refused |
| 8 | `machines` u64 | 0 to 4,294,967,294 | the set of machines on which it ended the program | not known |
| 16 | `cluster` u32 | 0 to max | from `rt.writer` | the file has no numbers of writers |
| 20 | `list` u32 | 1 to max | the application | refused |
| 24 | `writer` u32 | 0 to max | number under which it was written | as `cluster` |
| 28 | `deaths` u16 | 1 to 65,535 | how often it ended a program; 65,535 is that many or more | refused |
| 30 | `system` u16 | 1 to 16 | the system | refused |
| 32 | `kind` u16 | any | its kind in that system | the kind 0, `rt.step_refused` |
| 34 | `state` u8 | 1 to 255 | 1 put aside and folded nowhere, the rest goes on; 2 it cannot be put aside, because it was folded well by another version: the list stands still (`EVHOST_FOLD_CRASHED`, #1542) | refused |
| 35 | `spare_byte` u8 | 0 to 0 | for later | not told |
| 36 | `spare` u32 | 0 to 0 | for later | not told |

Two fields: state 1 needs at least 2 deaths.

### 6 `resilience.file_missing`: 64 bytes

A finished file that an event names and that the writer itself no longer has (#1337). As long as it is missing, **no later answer that needs a copy goes out.** Key: the whole name of the event and `digest`, because numbers are counted for each system and one event may name two files. **The own number of the entry with state 1 is the `about` of its warning.**

Who says state 2: the program that leads the list. #1337 tells only `missing`, and a new writer that has the file never missed it. So the program compares the open rows of its list with the full set of files that it misses now, and gives state 2 to a row that is not in the set. **It always reads these rows in the state of `sight`, in its own live copy of list 1,** which every machine holds (#1340), and never in its own list: what the reporter told directly stands only there (story 6). It compares again when a row of its list arrives there late. The set counts only when it has looked at every file that its list names; before that nothing is told. Another `machine` alone is no change. A file that nobody can find any more ends with a later number.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `digest` u8[32] | any | SHA-256, the name of the file | all zeros are refused by the check |
| 32 | `seq` u64 | 1 to max | the first event that names it | refused |
| 40 | `cluster` u32 | 0 to max | from `rt.writer` | the file has no numbers of writers |
| 44 | `list` u32 | 1 to max | the application | refused |
| 48 | `writer` u32 | 0 to max | number under which that event was written | as `cluster` |
| 52 | `system` u16 | 1 to 16 | the system | refused |
| 54 | `kind` u16 | any | the kind of that event | a kind that no such event has |
| 56 | `machine` u8 | 1 to 31 | the writer that looked for it; with state 2 the one that has it | refused |
| 57 | `state` u8 | 1 to 255 | 1 missing, 2 there again | refused |
| 58 | `spare_bytes` u8[6] | 0 to 0 | for later | not told |

### 7 `resilience.files_seen`: 40 bytes

A followed folder with files that grow (`follow NAME`, #1549), and one place where its copies lie. Key: `set`, `from`, `into`. No name of a file stands here: it can name a person or a project.

**A drop goes to every machine in `roles`, also to one that keeps no copy (any more) or never had one, and to the one with the original.** Each of them that has not answered has a row with `drops` above 0. When no copy is kept in this place the row has state 4; the fold keeps it, and it warns, until `drops` is 0. Then the row is gone. A state 4 without `drops` is told only when there is a row that it ends.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `set` char[16] | any | NAME of the line `follow` | refused by the check |
| 16 | `behind_bytes` u64 | 0 to max | bytes that are not there yet | none |
| 24 | `left_out` u32 | 0 to max | files that match and are not followed, because there is room for 128 | none |
| 28 | `drops` u32 | 0 to max | files that must be deleted on the machine `into` and are not yet, copy or original | none |
| 32 | `from` u8 | 1 to 31 | the machine on which they grow | refused |
| 33 | `into` u8 | 0 to 31 | the machine this is about: with the copy, or with a drop that waits; the same as `from` for a second folder and for the original | no machine; with `place` 0 there is no place for a copy |
| 34 | `place` u8 | 0 to 255 | as `tailcopy_place`: 1 another machine, 2 another disk, 3 only another folder; and 4 the machine of the original itself, where no copy is kept | there is no copy |
| 35 | `state` u8 | 1 to 255 | 1 in time, 2 late (more than 10 s), 3 no place: the files have no copy, 4 no copy is kept here (any more) | refused |
| 36 | `spare` u32 | 0 to 0 | for later | not told |

**The row without a place (state 3) has `into` 0.** It ends with the first state 1 or 2 of the same `set` and `from` that has a known `place`: the fold takes it away, because that row has another key. When the line `follow` is taken out, each row of the set gets state 4, and this one too.

Two fields: with a `place` up to 4, `into` 0 goes with `place` 0 and with state 3 or 4. State 3 goes only with `into` 0. `place` is 1 when `into` is another machine than `from`; when it is the same one, `place` is 4 with state 4 and else 2 or 3. So two tellers send the same row. `behind_bytes` is 0 with states 3 and 4, `drops` with state 3 and with `place` 0, `left_out` with 4.

**A `place` above 4 is not known here and may lie on no machine,** so `into` 0 goes with it in every state, also with 1 and 2, and with `drops` except in state 3. A reader shows it as not known: it is no good copy. What such a row begins and ends stands under the table of warnings.

### 8 `resilience.way_seen`: 24 bytes

A way of events from one list into another (`way FROM INTO`, #1549). Key: both lists.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `heard_us` i64 | 0 to max | the last sign on it before this change | never |
| 8 | `from_list` u32 | 1 to max | the sending list | refused |
| 12 | `into_list` u32 | 1 to max | the receiving list | refused |
| 16 | `state` u8 | 1 to 255 | 1 joined, 2 lost, 3 taken out of the settings | refused |
| 17 | `spare_bytes` u8[7] | 0 to 0 | for later | not told |

### 9 `resilience.outside_seen`: 56 bytes

The line `outside1 SET OUTCOME TAKEN BYTES OLDEST RESTORED EQUAL` of the status file. Key: `set`.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `set` char[16] | any | SET | refused by the check |
| 16 | `taken_us` i64 | 0 to max | the newest **good** copy, also when the last try failed | there is none |
| 24 | `bytes` u64 | 0 to max | size of what that copy holds, not of what was sent | empty, or not told |
| 32 | `oldest_us` i64 | 0 to max | the oldest state that is still kept | not told |
| 40 | `restored_us` i64 | 0 to max | the last restore, good or not | never restored |
| 48 | `outcome` u8 | 1 to 3 | the last try: 1 ok, 2 failed, 3 open: known and not filled yet | refused |
| 49 | `equal` u8 | 0 to 2 | result of that restore: 1 equal, 2 not equal | never restored |
| 50 | `spare_bytes` u8[6] | 0 to 0 | for later | not told |

Two fields: `open` has neither a copy nor a restore; `ok` has a copy; `equal` goes with `restored_us`.

The start value of `outside` names every set with its limits, 32 at most. A line for another set is refused by the reporter, which says its name; it is never stored, because nothing would watch it. A set that the start value does not name any more is taken out: the next tick ends its warnings.

### 10 `resilience.restart_asked`: 24 bytes

A machine shall be restarted, or need not any more. Key: `machine`, `boot`, `why` and `person`. **Its own number in the log is the number of the asking.**

`why` and `person` belong to the key, so nobody takes back the wish of another. The reporter tells and takes back only wishes with `why` 1; it never compares bit 0 of `marks` with the wish of a person. At most 16 wishes are open; a further one is not stored, and its sender is told. All wishes of a machine are served by one restart. `restarts` empties it for the one whose latest time comes first, and with the same time for the older one.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `boot` u64 | any | the start that shall end | refused by the check |
| 8 | `latest_us` i64 | 0 to max | at the latest then; may lie in the future | not said: 7 days after the head |
| 16 | `person` u32 | 0 to max | who asked, number of the person in the application factory | no person |
| 20 | `machine` u8 | 1 to 31 | which one | refused |
| 21 | `why` u8 | 0 to 3 | 1 updates wait for it, 2 a person wants it, 3 a fault | not told |
| 22 | `wish` u8 | 1 to 2 | 1 asked, 2 taken back | refused |
| 23 | `spare_byte` u8 | 0 to 0 | for later | not told |

### 11 `resilience.machine_busy`: 16 bytes

Key: `machine`. `refuses` is bit 2 of `marks`, "takes no new work" (#1233).

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `boot` u64 | any | the start this is about | refused by the check |
| 8 | `jobs` u32 | 0 to max | jobs that run there | none; it counts only with `refuses` 1 |
| 12 | `machine` u8 | 1 to 31 | which one | refused |
| 13 | `refuses` u8 | 0 to 1 | 1 it takes no new work since before these jobs were counted | it still takes work, or does not say so |
| 14 | `spare_bytes` u8[2] | 0 to 0 | for later | not told |

### 12 `resilience.hold_restart`: 32 bytes

Something runs there that a restart would hurt. Key: `machine`, `boot`, `hold`.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `boot` u64 | any | the start it holds | refused by the check |
| 8 | `hold` u64 | 1 to max | number that the sender chooses, the same at begin and end. The hold that comes from the signs of life is 1: one for each machine | refused |
| 16 | `since_us` i64 | 0 to max | when it began | not known |
| 24 | `machine` u8 | 1 to 31 | which one | refused |
| 25 | `sign` u8 | 1 to 2 | 1 begins, 2 ends | refused |
| 26 | `why` u8 | 0 to 1 | 1 a release is in one of its steps | not told |
| 27 | `spare_bytes` u8[5] | 0 to 0 | for later | not told |

### 13 `resilience.empty_machine`: 24 bytes

From now on no new work goes there, or it may again. Key: `machine`; there is at most one at a time.

**What must hold, before it begins and again before `restart_now`:** every machine is there, none silent or away; every voter of every list votes; every list with a second place has two whole copies on machines that are there; no `hold_restart` of this machine is open, unless the latest time is over. A list with one place only does not count and is not handed over: its machine could never be restarted.

**Between two tries on one machine:** after a failed one (`why` 3) the next begins a day after that one began; after one that was taken back (`why` 2), 60 s after its end. By then no sign of life from the first emptying is on its way, which could be taken for "it is empty".

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `asked` u64 | 1 to max | number of the `restart_asked` | refused |
| 8 | `boot` u64 | any | the start it is for; for another one it means nothing | refused by the check |
| 16 | `machine` u8 | 1 to 31 | which one | refused |
| 17 | `sign` u8 | 1 to 255 | 1 begins, 2 ends | refused |
| 18 | `why` u8 | 0 to 255 | why it ends: 1 it is back with a new start, 2 the wish `asked` was taken back, or the machine out of the settings, 3 20 minutes after `restart_now` it has no new start: it is away, or it never went | it begins |
| 19 | `spare_bytes` u8[5] | 0 to 0 | for later | not told |

Two fields: `sign` 1 goes with `why` 0, `sign` 2 with another one. A `why` above 3 is not known here and goes with both.

### 14 `resilience.restart_now`: 24 bytes

**It holds only as long as the `empty_machine` 1 with the same `asked` is open, and for 10 minutes after its head.** The machine checks both, its own `boot`, and that the order lies before the place that all copies have ("Two writers at once"). The first is for a machine that was cut off, is given up and comes back: it finds the end of the emptying and does not restart. The second is for one that wakes up and has not read this end yet. `restarts` gives up after 20 minutes, so no order is obeyed at that moment any more.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `asked` u64 | 1 to max | number of the `restart_asked` | refused |
| 8 | `boot` u64 | any | the start that shall end; a machine with another one does nothing | refused by the check |
| 16 | `jobs` u32 | 0 to max | jobs that this will end, as last told | none known |
| 20 | `machine` u8 | 1 to 31 | which one | refused |
| 21 | `why` u8 | 1 to 3 | 1 it is empty, 2 two hours are over, 3 the latest time is reached | refused |
| 22 | `spare_bytes` u8[2] | 0 to 0 | for later | not told |

### 15 `resilience.restart_done`: 32 bytes

The machine was seen with another boot number, and a wish was open: one entry for each open wish of the start before. It says nothing about what runs there.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `asked` u64 | 1 to max | number of the `restart_asked` | refused |
| 8 | `boot_before` u64 | any | the start that ended | refused by the check |
| 16 | `boot_after` u64 | any | the start that was seen | refused by the check |
| 24 | `machine` u8 | 1 to 31 | which one | refused |
| 25 | `how` u8 | 1 to 2 | 1 after a `restart_now` for the start before: less than 20 minutes after it, also when its wish was taken back meanwhile (story 22), or later when it was given up and the machine stayed away until now; 2 by itself: power, crash, or the old automatic restart | refused |
| 26 | `spare_bytes` u8[6] | 0 to 0 | for later | not told |

Two fields: the two starts differ.

### 16 `resilience.hand_over`: 24 bytes

A wish. `leadrule` decides whether it is safe.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `asked` u64 | 0 to max | number of the `restart_asked` it serves | none: it goes home, or a person wants it |
| 8 | `list` u32 | 1 to max | the list | refused |
| 12 | `writer` u32 | 1 to max | number of the writer to whom it is said. **When the list has another number, the wish is over** | refused |
| 16 | `from` u8 | 1 to 31 | who writes now | refused |
| 17 | `into` u8 | 1 to 31 | who shall | refused |
| 18 | `why` u8 | 1 to 3 | 1 it goes home, 2 its machine is emptied, 3 a person wants it | refused |
| 19 | `spare_byte` u8 | 0 to 0 | for later | not told |
| 20 | `spare` u32 | 0 to 0 | for later | not told |

Two fields: `from` and `into` differ, and `asked` is there exactly with `why` 2.

### 17 `resilience.warned`: 48 bytes

A danger. Key: `what`, `list`, `machine`, `set`, `about`. The table below says which of them a warning uses; the others are 0.

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `set` char[16] | any | the set of `outside_seen` or `files_seen` | it is about no set |
| 16 | `about` u64 | 0 to max | a number that belongs to the key, see the table | none |
| 24 | `since_us` i64 | 0 to max | since when it is so, not since when it is a warning; see the table | not known |
| 32 | `list` u32 | 0 to max | the list | it is about no single list |
| 36 | `machine` u8 | 0 to 31 | the machine | it is about no single machine |
| 37 | `what` u8 | 1 to 255 | see the table | refused |
| 38 | `because` u8 | 0 to 255 | see the table | not told |
| 39 | `spare_byte` u8 | 0 to 0 | for later | not told |
| 40 | `spare` u64 | 0 to 0 | for later | not told |

Two fields: exactly the parts of the key are there that the table below names. With a `what` that is not known, only the form of `set` is checked.

### 18 `resilience.over`: 48 bytes

| At | Field | Range | Meaning | 0 means |
|---|---|---|---|---|
| 0 | `set` char[16] | any | key of the `warned` | as there |
| 16 | `about` u64 | 0 to max | key | as there |
| 24 | `since_us` i64 | 0 to max | that of the `warned`: a late `over` ends no newer trouble | as there |
| 32 | `until_us` i64 | 0 to max | when it really ended, only with `how` 3 | at the time of the head |
| 40 | `list` u32 | 0 to max | key | as there |
| 44 | `machine` u8 | 0 to 31 | key | as there |
| 45 | `what` u8 | 1 to 255 | key | refused |
| 46 | `how` u8 | 1 to 255 | 1 it is well again, 2 the machine, the list, the set or the second place was taken out of the settings, 3 it was over before anybody could store it, 4 it goes on with another `because` and is warned anew | refused |
| 47 | `spare_byte` u8 | 0 to 0 | for later | not told |

Two fields: the key as in `warned`, and `until_us` is there exactly with `how` 3.

## What can be warned about, and what ends it

`warnings.tsv` holds the same rows for programs, and `every_warning_has_an_end` is red when one has no end. Each number belongs to one module, so two modules never write the same key. A time that is reached counts: "60 s" is 60 s or longer.

- **Every row also ends with `how` 2,** when its machine, list or set is taken out, or the second place that 4 and 15 need.
- **Away as planned** is a machine from its `restart_now` until it is seen there with another `boot`, for 20 minutes at most. It excuses this one machine and nothing else.
- **A second place** for a list: the table of lists in the start value (#1340) names two machines for it that are not taken out. A second place for files: it names, for any list, a machine other than `from` that is not taken out and not away as planned. A new table begins with a start, and a fold cannot see what the table was before: it begins at the start value. So **the 60 s of 4 and 15 begin at the last `rt.started` at the earliest**, and a machine that joins has a minute to get its copy. The table never names a witness, which votes and holds no copy (#1233), nor a machine that only runs jobs.
- **`since_us` is when the trouble began,** never when it became a warning (#1236). "Head" is the time of the event with which the row began; an excuse, a start or a new table does not move it. `over` repeats it.

| `what` | Key | Module | Begins | Ends with | `since_us` |
|---|---|---|---|---|---|
| 1 `machine_away` | machine | sight | `machine_seen` 3, and it is not away as planned | `machine_seen` 1 | its `heard_us` |
| 2 `vote_missing` | machine | sight | 60 s in `voters` of any list and neither in `votes` nor in `forgot`, and not away as planned. **One more, and nothing can be written** | `list_seen` with its vote, in every list | head of the first `list_seen` without its vote |
| 3 `vote_forgotten` | machine | sight | 60 s in `forgot` of any list | the same | head, in the same way |
| 4 `one_copy` | list | sight | 60 s fewer than two `copy_seen` 1 on machines that are there, and the list has a second place. Excused as long as every other machine of this list has a whole copy and is there, and only the one that is away as planned is missing. When another one is lost or falls behind, the 60 s begin | a second `copy_seen` 1 | head of the event that left fewer than two; for a list that never had two, of the first one about it |
| 5 `nobody_writes` | list | sight | `writer` 0: with `reason` 4, 5, 7 or 9 at once, with another one after 2 minutes; `because` is that reason. Or a gap of 2 minutes or longer that is told afterwards; it counts once for each `number` of the writer, and not when a 5 of this list was open in it (story 14). When the reason of an open warning changes to 4, 5, 7 or 9, it ends with `how` 4 and is warned anew; another change leaves it | `list_seen` with a writer | head of the first `list_seen` with `writer` 0; of a gap told afterwards its `gap_from_us` |
| 6 `copy_differs` | list machine | sight | `copy_seen` 3, at once | any other `copy_seen` of it | head |
| 7 `copy_late` | list machine | sight | 60 s `copy_seen` 2, 4 or 5 on a machine that is not away. 4 there means: the machine is well, and its program with this list is not | `copy_seen` 1 or 3, or `machine_seen` 3: then 1 speaks for it | head of the first of them, or of a later `machine_seen` 1 |
| 8 `restart_late` | machine about | restarts | the latest time is over and no order is under way. `about`: number of the asking. `because`: 1 a list has one copy, 2 a vote is missing, 3 a machine is silent, away or restarts, 4 the last try failed; 0 nothing hinders, it begins now | `restart_now` for this machine, `restart_done`, or the wish is taken back | the latest time |
| 9 `not_back` | machine about | restarts | 20 minutes after `restart_now` the machine is not there. `about`: its `asked` | `restart_done`; `machine_seen` 1 with the same `boot`; or the wish is taken back | head of `restart_now` |
| 10 `outside_late` | set | outside | newest good copy older than its limit, also when no line ever came | `outside_seen` with a newer one | its `taken_us` |
| 11 `outside_failed` | set | outside | `outcome` 2 | `outcome` 1 | head of the first failed one |
| 12 `restore_late` | set | outside | last equal restore older than its limit | `outside_seen` with an equal one | `restored_us` of that last equal one |
| 13 `restore_differs` | set | outside | `equal` 2 | `equal` 1 | `restored_us` of the first unequal one |
| 14 `set_smaller` | set | outside | more than a tenth smaller than the largest of the last 8 days | it has nine tenths again; after 8 days at the latest, so a wanted clean-up is no warning for ever | `taken_us` of the first smaller one |
| 15 `one_place` | set machine | sight | 60 s a row with `place` 2 or 3, or with state 3, although the files have a second place. The machine is `from` | no such row any more | head |
| 16 `files_late` | set machine about | sight | 60 s `files_seen` 2 with `into` above 0. The machine is `from`, `about` is `into` | any other state of this row | head |
| 17 `drop_waits` | set machine about | sight | 24 hours `drops` above 0 with `into` above 0, in any state. The machine is `into`, `about` is `from` | `drops` 0 in this row | head of the first with `drops` |
| 18 `files_left_out` | set machine | sight | `left_out` above 0, at once. The machine is `from` | `left_out` 0 in every row of this set and `from` | head |
| 19 `file_missing` | list about | sight | `file_missing` 1, at once. `about`: the own number of this `file_missing` | `file_missing` 2 with the same key | head |
| 20 `way_lost` | list about | sight | `way_seen` 2, at once: it has waited 60 s already. `list` sends, `about` is the list that receives | `way_seen` 1 or 3 | its `heard_us` |
| 21 `no_room` | list machine set | sight | a 25th machine, a 65th list, a 257th copy or a set of files too many: it is in no state and nothing else can be said about it | it is taken out, or finds room | head |
| 22 `history_short` | set | outside | the oldest kept state is younger than the limit of the set asks for, and an older one was there in the line before: something deletes too early. Or a good copy whose `oldest_us` is 0 while the set has this limit | `oldest_us` is as old as the limit, is an earlier one again, or has not moved for 8 days | head of the first line that says so |

- **An act with an unknown end and an event put aside are no warnings.** Nothing that this system hears ends them: a person decides, in the notices. They stay events of their own. An event that *holds* a list is 5 with `because` 7.
- **An order is under way** from `restart_now` until `restart_done`, until its wish is taken back, or until it is 20 minutes old and the machine is there with the same `boot`. A machine that is there and ignores the order is no `not_back`: `empty_machine` ends with `why` 3, the wish stays open, a new try begins a day later, and at the latest time 8 warns with `because` 4.
- **16 and 17 need two machines.** A `files_seen` with `into` 0 and a `place` above 4 names only one. So it begins no 16 with state 2 and no 17 with `drops`: their keys would lack a part, and the check refuses that. The row is only shown as not known. With state 1 or 2 it ends no 15, as nothing unknown ends a warning. 18 needs only `from`, so its `left_out` counts as in every row.
- 21 is the only one whose key varies: one of the three, or list and machine for a copy.
- 22 asks for the line before, because a new set is always too short at first. "8 days" is one more than a week, so a clean-up once a week keeps it open.
- When a time that is named here is 0, as with a set that never spoke, `since_us` is 0: not known.
- `sight` says one thing for one lost machine that has a vote: 1 at once and 2 after it, because the second has another consequence. Notices join them by `machine` and time.
- An older reader shows a `what` that it does not know as "another danger, number N", with its key.

## The `subject` of a notice

A notice has 16 bytes for what it is about, and none of these keys fits: the name of an act has 22 bytes, a set and a machine 17, an emptying 17. So the `subject` is the first 16 bytes of a SHA-256 over the key, numbers with the lowest byte first:

- `warned` and `over`, 32 bytes: `set` (16), `about` (8), `list` (4), `machine` (1), `what` (1), two zeros. The same 16 bytes for both, so the end finds its beginning. `since_us` and `because` are not in it.
- `act_unknown` and `event_aside`, 24 bytes: `cluster` (4), `list` (4), `writer` (4), `system` (2), then 1 byte with the `state` of `event_aside`, or 0 for an act, one zero, `seq` (8). So an act and an event with the same name differ, and so do the two states of one event.
- `empty_machine`, 17 bytes: `asked` (8), `boot` (8), `machine` (1). The same for its begin and its end. `sign` and `why` are not in it.

Six examples:

```text
36465f2713ef9c58213cf67696dc83ea warned what=2 machine=2
8741a06903e013f24f7806468e461763 warned what=17 set=sessions machine=3 about=1
ac8c46bc24efa733b7adc402b8b1678e over what=17 set=sessions machine=3 about=2
fb83e4f40f280bc98ff8ae47d13cb704 act_unknown cluster=1 list=2 writer=3 system=1 seq=812
c15eb433ad896fa362f6b87bb3b1a229 event_aside cluster=1 list=2 writer=3 system=1 seq=1207 state=1
15b76ce467c8b89b1a6c2ff69964f13a empty_machine asked=20 boot=103 machine=3 sign=1
```

No code here makes a `subject`; the notices do (#1760).

## People, silence, repeats, two writers

**No text, so no seal here.** No entry has a tail. `set` is a word from the settings. The only thing about a person is `person` in `restart_asked`, a number of the factory's list of people, where the name stands sealed with that person's key; when the key is destroyed, a number is left that leads to nobody. The words of a person who wants a restart need an entry of their own, with a seal. Two fields count as content wherever these events are copied: `person`, and `digest` in `file_missing`, because whoever has the document of an erased person could prove with it that it was here. All other fields are harmless.

**No secret.** Machines are numbers. No address, no host name, no path, no name of a file.

**Who caused it.** For everything the reporter tells: nobody, `cause` in the head is 0. For what the three modules write: the input or tick of their step. **No project,** but for `act_unknown`: machines, lists and copies serve all of them. The rights to look are those for machines.

**Until when it holds.** Each `..._seen` holds until the next one with its key. `empty_machine` 1 until 2, or until the machine has another `boot`. `restart_now` as long as its `empty_machine` is open, and 10 minutes at most. `hold_restart` until its end, another `boot`, or the latest time of the wish. A `restart_asked` until `restart_done` or 2. A `file_missing` 1 until 2. A `hand_over` until the list has another `number`, or 10 minutes. `warned` until `over`. What is taken out ends all of its rows (entry 1). **A time alone ends nothing in a fold;** a step of `clock.tick` does, and it writes the end down.

**What silence means.**

- No event: nothing changed. It never means "all is well", because a system that does not run says nothing too.
- **While the list with the system `resilience` cannot be written, it cannot warn.** "No majority" is mostly this case: all lists share the same three voters. So nobody hears it from here while it lasts. It is written down afterwards, by `gap_from_us`, as `warned` and `over` in one step (story 5). In that hour the place that still lives says it: `buslink.peer` in the factory, when no sign comes any more (#1760), and the watcher outside the house.
- No `machine_seen` for a machine of the settings: never heard. It is no lost machine, but its lists show it.
- No `copy_seen` 1 on a second machine is one copy, whatever `whole` says.
- No line for an outside set: too old, counted from the first `rt.started` of this system. So a set that is named later is late at once, until its first line; `open` is enough.
- No `machine_busy` after `empty_machine`: busy.
- A machine that hears nothing does nothing: without a `restart_now` that holds, for its own number and boot, it does not restart.

**Repeats.** A sign of life comes twice a second, so the same thing is told again and again.
- **The reporter compares with the state, not with its own memory.** Before it pushes a `..._seen`, it reads the state of `sight`, `restarts` or `outside` and pushes only what differs. A field that it cannot see is no difference. **The program that leads another list compares in the same way,** with the state of `sight` in its own live copy of list 1, and again when a row of its list changes there. So it ends a `copy_seen` 4 that only the reporter saw, and a `file_missing` of the writer before. So a new reporter, or the old one after a start, writes nothing when nothing changed (story 9).
- `heard_us`, `place` (in `list_seen` and `copy_seen`), `behind_ms` and `behind_bytes` alone are no change. Neither is `machine` in `file_missing`, nor `drops` before its minute is over (the first table).
- `event_aside` and `tail_aside` have a key. The reporter keeps none of its own: `sight` holds the last 256 keys of the two. A second one would open an entry again that a person has closed. A reader that gets one twice anyway ignores the second.
- `hand_over`, `empty_machine` and `restart_now` are read from the state of the live copy. A machine that reads them ten times does them once, because `writer` or `boot` no longer fits afterwards. One that did **not** do a `restart_now` finds it over by its two ends (entry 14).
- `hold_restart` 2 without its 1, `over` without its `warned`: nothing changes.

**A new start.** `rt.started` changes two things: in `sight` the 60 s of 4 and 15 begin again ("A second place" above), and `outside` keeps the time of the first one, for sets that never spoke. All other waiting times go on over a start, and the first tick makes good what was due.

**Two writers at once.**
- An old reporter that stands still and wakes up writes into a tail that nobody takes. When it comes back, this tail is a `tail_aside` of list 1, with its warnings in it.
- **An order in such a tail must not be obeyed.** A live copy may already have folded a `restart_now` that is on two machines and not on the third. When the writer is then lost, the order may vanish while machine 2 restarts because of it: two machines away at once. So a machine obeys `empty_machine`, `restart_now` and `hand_over` only when they lie before the place that **all** machines of the set have, as an act does.
- `sight` and `restarts` may both write `hand_over`. `sight` sends no list to a machine with an open wish or while a machine is being emptied, and both wait 10 minutes after the last one of this list.
- The number in `hand_over` is that of the writer to whom it is said. One that comes late finds a higher number and is over.
- Two programs that see one list differently: there is one reporter, and his picture counts. It can be wrong for some seconds; no rule of safety hangs on it.

**The clock.** Times come from several machines. `since_us`, `heard_us` and `gap_from_us` may lie some milliseconds after the head. No fact is refused for it; a reader takes the head then. A tick whose time is not known is passed over, as everywhere.

## What is written on what

`evplan` refuses an application in which a kind can lead back to itself through handlers of one system; it looks at kinds and not at values. **Here no handler stands on what the three modules write:** `empty_machine`, `restart_now`, `restart_done`, `hand_over`, `warned` and `over` are only folded. So there is no ring, and #1340, #1341 and #1342 must keep it so. The number is the most in one step, planned for those issues.

| On | Handler | Writes |
|---|---|---|
| `machine_seen`, `list_seen`, `copy_seen`, `file_missing`, `files_seen`, `way_seen` | `sight` | `warned` 64, `over` 64, `clock.wake` 1 |
| `clock.tick` | `sight` | `warned` 64, `over` 64, `hand_over` 64, `clock.wake` 1 |
| `machine_seen` | `restarts` | `restart_done` 16, `empty_machine` 1, `warned` 17, `over` 17, `clock.wake` 1 |
| `list_seen` | `restarts` | `restart_now` 1, `over` 17, `clock.wake` 1 |
| `restart_asked` | `restarts` | `empty_machine` 1, `over` 2, `clock.wake` 1 |
| `machine_busy` | `restarts` | `restart_now` 1, `over` 17, `clock.wake` 1 |
| `hold_restart` | `restarts` | `clock.wake` 1 |
| `clock.tick` | `restarts` | `empty_machine` 2, `hand_over` 64, `restart_now` 1, `warned` 17, `over` 17, `clock.wake` 1 |
| `outside_seen` | `outside` | `warned` 6, `over` 6, `clock.wake` 1 |
| `clock.tick` | `outside` | `warned` 64, `over` 64, `clock.wake` 1 |

- **64 in a step, the rest at the next tick, found again from the state and not from memory.** One list that is taken out can end more than 64 warnings: its rows are gone at once, and an open warning whose reason is gone is ended at the next tick.
- `restarts` begins a try only at `clock.tick`. A `restart_now` comes on the sign or the `list_seen` that was still missing, or at the next tick.

## Fields that can grow later

| Field | Later |
|---|---|
| `machine` and all sets | 32 to 63 machines: the sets have 64 bits already |
| `spare_bytes` of `machine_seen` | what a machine does: holds lists, runs jobs, listens, votes |
| `spare_bytes` of `list_seen` | which list is its home |
| `spare_bytes` of `copy_seen` | which half of a saved state it has |
| `reason`, `gap_because`, `because` | new numbers of `leadrule`; for 8 a new hindrance |
| `known` | more bits |
| `state` of `files_seen`, `place` | a copy outside the house |
| `state` of `file_missing` | 3: given up, a person decided |
| `spare_bytes` of `outside_seen` | where this copy lies: house, outside, other provider; why it failed |
| `why`, `how` everywhere | new reasons |
| `spare` of `hand_over` | the person, with `why` 3. Nobody sends 3 today |
| `spare` of `warned` | how much: hours late, bytes behind, jobs that wait |
| `spare` of `event_aside` | the version of the program that it ended |

Readers first: a range grows in one release, the value is written in a later one. For what crosses into another program, that program comes first everywhere: the factory for its five entries, and every `fleet` for the eight that come over a way. That holds for spare fields, `machine` and `system`; the codes have room already.

## What differs from the issue

Issue #1236 began with 15 entries in two catalogs. The layout decided later wins:

| In the issue | Here | Why |
|---|---|---|
| names `res.*` | `resilience.*` | an entry carries the name of its folder |
| four entries in the library, the others in the system | all in the library | drivers tell most of these facts, and a driver may use a library only |
| 15 entries | and `tail_aside`, `files_seen`, `way_seen`, `file_missing` | #1516, #1549 and #1337 hand these facts over, and no entry took them |
| the votes of a machine in `machine_seen` | in `list_seen`, as sets of machines | a machine votes for each list by itself, and "one vote is missing" must say whose |
| `restart_asked` with 200 bytes of words | without text, and with `boot` and `wish` | nobody has words to send yet, and no key to seal them; an old wish must not restart a fresh machine |
| 13 dangers | 22 | an act with an unknown end and an event put aside are no warnings any more, see above; the others came with their issues |

## Files

`resilience.lock` is made by `python3 -I -B tools/evlock.py --root . write lib/mod/resilience/catalog`. In `tests/`:

| File | Holds |
|---|---|
| `resilience_lock_test.c` | the lock against the catalog |
| `resilience_layout.txt`, `resilience_rows_test.c` | every entry, field, place and range against a list that was not made from the code; no entry has a tail |
| `resilience_payload_test.c` | each part of each field at both ends of its range and one beyond, each `spare` byte, each length one too short and too long |
| `resilience_codes_test.c` | every number of a code |
| `resilience_checks_test.c` | each rule of `resilience_checks.h` with good and bad records; `resilience_reader_is_calm`: the number 200 in each code that crosses into another program is taken |
| `resilience_warnings_test.c` | `warnings.tsv`: each warning has its number, one module, a beginning, an end and a time; the check takes the key of its row and no other |
| `resilience_readme_test.c` | the first lines of this file; each entry with its size, who sends it, who reads it and how often at most; each row of the warnings, with no empty cell; the two warnings about two machines begin only with both |
| `resilience_stories.txt`, `resilience_stories_test.c` | 23 invented stories, 447 records: each passes its ranges and the checks. The end of warning 12 is the only one that no story shows |
| `resilience_checks_fuzz.c` | any bytes, brought into the ranges: the checks say the same as a second set of rules, written as a table |

**The stories.** `NUMBER @SECOND ENTRY FIELD=VALUE ...`. Fields that are 0 are left out, `600s` is a time in seconds, `1+2+4` a set of machines. For the
tests of the three modules there are more lines: `!` says how a story is set up (`! start`: the block "start" comes first; `! list 2 2,1,3`: the machines on which
list 2 may lie, its home first; `! set`: a set with its limits in seconds) or, with `! way`, that the next event came from another list; `=` says what is known then; `#` begins a remark.
The targets `:resilience_stories` and `:resilience_warnings` give both files to other tests.
