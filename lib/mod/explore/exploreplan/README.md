# exploreplan

Pure event module over the `explore` library catalog (`lib/mod/explore/catalog`): the list of what is explored, in order. It gives the version numbers, ranks the versions, hears what the machines report, and writes `target` records. The contract is the README of the catalog and its stories.

## The tables

Static memory, no allocation. The state is about 4.4 MB, mostly history.

| Table | Limit | Holds |
|---|---|---|
| `targets[]` | 1,024 (`EXPLOREPLAN_MAX_TARGETS`) | names: `project`, `kind` and `name`, compared byte for byte, found by `nameno_cause` |
| `rows[]` | 1,024 (`EXPLOREPLAN_MAX_ROWS`) | versions that are explored, one for each program of a target, each with its `explorepick_row` |
| `stops[]` | 1,024 (`EXPLOREPLAN_MAX_STOPS`) | records with `is_on` 0 that still have to be written, whole and with their name |
| `hist[]` in a target | 64 (`EXPLOREPLAN_HISTORY`) | the last 64 programs of this target **without** a row: digest, age, last number, last `screens_first` |

## What it does

- **R11, the rank.** 1: a change landed less than 24 hours ago (`EXPLOREPLAN_DAY_S`). 2: in a step of a release. 3: live. 4: everything else. The day comes first: a version that goes live or is not live any more inside its day stays rank 1 until the day is over. `EXPLORE_TOLD_LIVE` and `EXPLORE_TOLD_NOT_LIVE` end the step of a release. A change told while the time is not known gets its day from the first `clock.tick` or `version_told` with a known time. The end of a day is a rule of time, so its record has `told` 0.
- **Off until a person says so.** Without a `switched` every row of `exploreplan_fill_pick` is paused. Only a person switches the search or a target on; a program may switch both off. While the search is off, a word that switches one target on counts for nothing, as in `explorebook`.
- **Numbers.** One counter for all targets. A new number is always larger than all before it. A program that comes back with the same side of the screen gets its old number again, as long as the history has it; its counts begin at 0. A number never stands in two rows. `app_first` is the age of the program. It is 0, not known, when the program is not in the history, the target has lost a program from it, and the word is not `EXPLORE_TOLD_CHANGED`.
- **Another side of the screen** (`EXPLORE_TOLD_SCREENS`) gives each version with a screen a new number, the older program first. The rank stays; counts and rest begin anew. The old number is told off with `why` 3. The same happens to one program that is told with a screen after it was told without one, or the other way round. The same side again changes nothing.
- **What is gone** (`EXPLORE_TOLD_GONE`) gives its place at once.
- **Reports.** `tally` goes to `explorepick_ended`; when something was new, `dull_pieces` of the record is the new count. `rested` pauses one version until `until_us`; the latest end counts.
- **A full table.** The dullest row of rank 4 goes, with `why` 7; at the same count the lower number. Rank 1 to 3 never goes. A name goes only without a row, without the hold of a person and without an open case; then the lowest target number goes, with its history.
- **Records.** A `target` is written when a version is new, or when its rank, `live` or `good_version` changed; a word that changes none of them writes nothing. At most one for each target in 10 minutes (`EXPLOREPLAN_TARGET_GAP_S`) and 64 in a step (`EXPLOREPLAN_PER_STEP`). The rest comes at later ticks from the state, the oldest word first; for one word the new versions come before the old ones that end. One end comes first: the version that gives its place in a full table (`why` 7) is told off before the new one, unless its target still has to wait for its 10 minutes. A record written while the time is not known holds the next one back until it is known. A number that was replaced before its first record was written gets no record at all.
- **One path for live and replay.** The handlers of `version_told` and `clock.tick` run the fold on a copy of the state, write from that copy, fold each record they write, and work out the wake from what is left.
- **Weight** is always 1.

## Seeds

`exploreplan_take_seeds` reads the state and changes nothing. A range is 20,000 numbers of pieces (`EXPLOREPLAN_SEED_STEP`) and holds until the full hour in `until_us`. Its place comes from the hour, the number of starts in the log and the number of the machine.

- Two machines never get the same numbers of one version, whatever the hour. There is room for 64 (`EXPLOREPLAN_SEED_NODES`); a higher number is refused.
- After a start of the system (`rt.started`) each machine gets a new range. A replay gives the same one.
- One machine gets an old range again after 781 turns (`EXPLOREPLAN_SEED_HOURS`), about 32 days; each hour and each start is one turn. It also does when its clock is set back.
- Whoever asks twice in an hour without a start gets the same range. The caller must remember how far it came: a machine that restarts alone and forgot it repeats numbers of that hour. When the range is used up, it waits for the next hour.
- Before `explorepick_next` the caller writes the next free number of its range into `next_piece`; in the state it stays 0.

## Refusals

| Reason | When |
|---|---|
| `EXPLORE_REFUSED_CONTRADICTS` | a `version_told` or `tally` that is not sound, or a name of another length |
| `EXPLORE_REFUSED_VERSION_NOT_KNOWN` | a program with a screen before any side of the screen was told; `tally` or `rested` for a version without a row, also one that has just gone |
| `EXPLORE_REFUSED_VERSIONS_FULL` | no row of rank 4 can go, no name can go, or `stops[]` has no place for the off records this word needs. That can also hit `GONE` and a new side of the screen |

A refused word changes no row, number or name. It must be told again later.

## What it does not do

- It runs no pieces, chooses no target, and touches no files, clocks or network.
- It does not know a side of the screen that comes back: it counts as a new one, with new numbers.
- It counts open cases of a target and does not compare case numbers.

## Tests

`exploreplan_stories_test` tells the 19 stories of the catalog and compares every `target`, every `refused` about `version_told` and `tally`, and every `= dull` and `= rows` line. Three things differ from the text: the records of one target come 10 minutes apart, their order is not compared, and `weight`, which the stories leave out, is 1. For the table of 256 rows in story 18 the test fills the other 768. `tests/exploreplan_stories.txt` is a copy of `lib/mod/explore/catalog/tests/explore_stories.txt`; when the stories change there, copy them again.
