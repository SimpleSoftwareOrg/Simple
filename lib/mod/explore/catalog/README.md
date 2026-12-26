# explore library catalog

The `explore` library catalog (`EV_SCOPE_LIBRARY`): what a program that uses our apps by itself has explored, what it found, and what
became of it. It defines no kind numbers. Every entry is external and consumed. Time, number and cause of a record stand in its head.

| Index | Entry | Bytes | Content |
|---|---|---|---|
| 0 | `explore.target` | 128 + name, at most 128 | one version of one target, and how it is explored from now on |
| 1 | `explore.tally` | 72 | what one machine did for one version since the last `tally` |
| 2 | `explore.judged` | 24 + 16 a rule, 1 to 256 | how often each rule looked |
| 3 | `explore.found` | 192 + rule, at most 64 | a piece saw a rule broken |
| 4 | `explore.checked` | 72 | a re-check of a find has ended on one machine |
| 5 | `explore.case_opened` | 144 + name and rule, at most 192 | a cause that comes back every time, or a simulation that does not repeat |
| 6 | `explore.case_seen` | 40 | an open case was found again: 10, 100 and 1,000 times |
| 7 | `explore.case_closed` | 88 | a case has ended |
| 8 | `explore.rule_changed` | 48 | a rule is on trial, waits for a person, is live or off |
| 9 | `explore.paused` | 40 | one reason to stand still comes or goes |
| 10 | `explore.limit_set` | 24 | a person allows so many cases from now on |
| 11 | `explore.version_told` | 96 + name, at most 128 | something is known about a program |
| 12 | `explore.found_again` | 32 | a known cause came again, counted for an hour |
| 13 | `explore.rule_named` | 32 + rule and sentence, at most 1,088 | the words that belong to a rule |
| 14 | `explore.rule_said` | 80 | the word of a person about a rule or a find |
| 15 | `explore.switched` | 24 | the search goes on or off |
| 16 | `explore.refused` | 40 | a record was stored, but the books could not use it |
| 17 | `explore.rested` | 32 | a version is left alone for a while, because its pieces fail |

## Who writes and who reads

`exploreplan` keeps what is explored, `explorebook` the finds, cases and rules, `idlework` runs the pieces, `caselink` ties a case to its
piece of work. None of them exists yet.

| Event | Written by | Read by |
|---|---|---|
| `version_told` | the link from landing and release | `exploreplan` |
| `target` | `exploreplan` | `exploreplan`, `explorebook`, `caselink`; `idlework`, screens |
| `tally`, `rested` | `idlework` | `exploreplan`; screens |
| `judged`, `found`, `found_again`, `checked`, `rule_named` | `idlework` | `explorebook`; screens |
| `case_opened` | `explorebook` | `exploreplan`, `caselink`, the items; notices, screens |
| `case_seen`, `rule_changed`, `paused` | `explorebook` | `explorebook`; screens |
| `case_closed` | `caselink`, `explorebook` after `rule_said` | `exploreplan`, `explorebook`, `caselink`, the items; screens |
| `limit_set`, `switched`, `rule_said` | the call of a person | `explorebook`; `switched` also `exploreplan` |
| `refused` | `explorebook`, `exploreplan` | the one who waits for the answer, screens |

## Meaning of the fields

- **One log.** `find`, `case_number`, `checked`, `said`, `told`, `before` are numbers of events of this system. A reader in another system
  names a case by `project` and `cause` and never by such a number.
- **A target** is `project`, `kind` and `name`, compared byte for byte. Its number never changes and is never given again.
- **`version`** is one counter for all targets and stands for one pair of `app_digest` and `screens_digest` of one target. It does not say
  which program is newer. That say the ages: `app_first`, the first version of this target with this app program (0: not known), and
  `screens_first`, the first version of any target with this side of the screen (0: no screen). `good_version` is a number of the good
  line of the project and is never compared with `version`.
- **A find comes from two programs**, the app and the side of the screen (runner, chooser, generator). `target` and `found` hold a digest of
  each; zeros in `screens_digest` when the work has no screen. `old_digest` is the older program it was compared with.
- **`cause`** is `nameno_cause` of four parts with one line feed between them: `project` and `kind` in decimal, `name`, text of the cause.
  So it belongs to one target and is the same in each version. The number of a name is the first 8 bytes of its SHA-256, smallest byte
  first; 0 becomes 1 (`lib/fmt/nameno`).
- **Lists.** `list_digest` and `list_bytes` name a text in the store of blobs with the files of a folder: the raw one in `found`, the
  shortened one in `checked` and `case_opened`. The blobs are stored before the event. No event holds text from a screen.
- `checked`: at most one with `end` 1 counts for a find. `steps` are those a person or an agent gets; the long ones stand in `found`.
- **`case_opened` alone is enough for a piece of work**, and `case_closed` alone to find that piece again.
- `quiet` in `case_closed` says how long the cause rests: 0 until the app is newer, or the side of the screen with that same app;
  1 until the app is newer; 2 until a person puts the rule on trial again or makes it live.
- `tally` and `judged` add up; none replaces another. `dull_pieces` counts the last pieces in a row that saw nothing new.
- `caller` is 1 a person who is signed in, 2 a program or an agent. Not known counts as 2. `limit_set` takes only a person.
- `answer_to` is the connection of the call, 0 when nobody waits. `node` is the number of a machine, from 1.
- The reason in `rule_said` is a blob sealed with the key of `person`. Length and digest are those of the sealed bytes.
- A figure that is not known has all bits set: `processor_ms`, `spent_ms`, `screens_seen`, `screens_all`. `times` of a row in `judged` with
  all bits set means "so often or more".

## How a reader finds the sentence of a rule

A rule is named by `rule_family` (1 platform, 2 never allowed, 3 comparison, 4 rule of an app), `rule_part` and `rule_number` (0: none). In
family 4 the target belongs to the name, because two apps may have a part of the same name. `rule_part` is `nameno_cause` of the whole name of
the part, or of the rule for the platform; the text `rule` is that name, cut after a whole letter at 64 bytes.

The sentence stands in the `rule_named` with the same name of the rule. When there are several, the words of the newest program count: in
family 4 the largest `app_first` of its `version`, else the largest `screens_first`; at the same age the later record. For families 1 to 3
a version without a screen is older than each one with a screen, and between two of them the larger `app_first` is newer. `ended` 1 says that
the rule was given up. Without a sentence, `rule` is shown.

## Codes

Where a book decides by a code, its range ends at the last known one: `rank`, `state`, `end`, `about`, `quiet`, `what` of `version_told`,
`say`, `caller`. Where a code is only shown, there is room above it: `kind`, `why`, `way`, `how`, `reason`, `rule_family`, `source_system`.
`explore_code_shown` gives `EXPLORE_OTHER` for one that is not known. `what` of `refused` is the index of an entry.

`spare`, `aim` and `users` are plain fields that must be 0. The lock keeps role and range apart, so a later version can widen the range.

## The reader (`explore_read.h`, target `:read`)

`lib/rt/evcat` checks each range alone. `explore_*_sound` checks fields against each other. A writer asks it before it writes, a reader
before it believes. `limit_set`, `switched`, `refused` and `rested` have no such rule. It refuses:

- a missing `cause`, `rule_part`, `app_digest` or `list_digest` where the record is nothing without it;
- an age above `version`; `screens_first` without `screens_digest`, or the other way round;
- in `tally` more `dull_pieces` than `pieces`, or as many although something was new, or fewer although nothing was;
- in `judged` a rule with `times` that did not look, or one that looked and has none;
- a `found` that cannot be played again: old against new without `old_digest`, use of a screen (`way` 1 to 6) without `generator` or without
  `screens_digest`;
- a `checked` with `end` 1 without list, cause, steps or runs, and one with another `end` that has one of them;
- `came_back` above `runs`; a case about the product that did not come back in every run, or one about the simulation that did;
- a `case_closed` with both a piece of work and a `said`, or with neither; `quiet` or `person` that does not fit `how`; `good_version` without
  a repair;
- a rule of family 4 without a target, or another one with a target; a `rule_changed` whose state is the old one, or whose `find`, `said` and
  `person` do not fit `why`;
- a `paused` with `said` but no `person`, or the other way round; one by a person without them; one because of the simulation with them or
  without `case_number`; another one with `case_number`;
- a `version_told` that names only a part of a program, or a program together with a new side of the screen;
- a `rule_said` with a reason that is not whole (length, digest, seal), and "right as it is" without a case or a reason.

## What silence means

No `switched`: the search is off. No `limit_set`: the limit is 20. No `rule_changed`: the rule is on trial. No row in `judged`: this app does not
have the rule, or nobody ran it. A `found` without `checked` waits. `paused` holds until a record with `is_on` 0; `rested` ends by itself.

## What is written on what

`evplan` refuses an application in which a kind can lead back to itself through handlers. This table is a promise of `exploreplan`,
`explorebook` and `caselink`. The number is the most for one event.

| On | Handler | Writes |
|---|---|---|
| `version_told` | `exploreplan` | `target` 64, `refused` 1, `clock.wake` 1 |
| `clock.tick` | `exploreplan` | `target` 64, `clock.wake` 1 |
| `tally`, `rested` | `exploreplan` | `refused` 1 |
| `target` | `explorebook` | `rule_changed` 64, `clock.wake` 1 |
| `judged` | `explorebook` | `rule_changed` 64, `refused` 1, `clock.wake` 1 |
| `clock.tick` | `explorebook` | `rule_changed` 64, `clock.wake` 1 |
| `found` | `explorebook` | `rule_changed` 1, `case_opened` 1, `case_seen` 1, `paused` 1, `refused` 1 |
| `found_again` | `explorebook` | `rule_changed` 1, `case_opened` 1, `case_seen` 1, `paused` 1, `refused` 1 |
| `checked` | `explorebook` | `case_opened` 1, `paused` 2, `refused` 1 |
| `rule_named` | `explorebook` | `refused` 1 |
| `rule_said` | `explorebook` | `case_closed` 1, `rule_changed` 1, `refused` 1 |
| `case_closed` | `explorebook` | `paused` 1, `refused` 1 |
| `limit_set` | `explorebook` | `paused` 1 |
| `switched` | `explorebook` | `paused` 1, `refused` 1 |
| `item.closed` | `caselink` | `case_closed` 1 |
| `rt.started` | `exploreplan`, `explorebook` | `clock.wake` 1 |

64 of a kind in a step, the rest at the next tick, found again from the state and not from memory. The table is a plan until the handlers
exist. No test here holds it.

## Files

`explore.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/explore/catalog`.

| Test | Holds |
|---|---|
| `explore_lock_test` | the lock against the catalog |
| `explore_rows_test` | every field, size and range against a table; `spare` is plain and can grow |
| `explore_payload_test` | the smallest and largest record of each entry, each range at its edges and one beyond, each spare byte |
| `explore_codes_test` | known codes as themselves, others as "other" |
| `explore_alone_test` | a find can be played again from its record, a case alone makes a piece of work: each field by name |
| `explore_read_test` | both sides of each rule of the reader |
| `explore_stories_test` | 1,546 records of 19 stories in `tests/explore_stories.txt`: ranges and rules |
| `explore_read_fuzz` | changed and free records: no reader leaves its bytes, and a sound record keeps the rules of its fields |

In the stories a line `= ...` is what the books must show after the record above it, for the tests of the modules to come.
`x64 300 found cause=91##` stands for 64 records from 300 on, with 00, 01 and so on for `##`; `(19+#)` counts up from 19.
