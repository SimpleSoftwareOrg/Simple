# relbook library catalog

The `relbook` library catalog (`EV_SCOPE_LIBRARY`): a release of one system, from the order to the end. It defines no kind numbers. All
14 entries are external and consumed, and are kept for ever: a field never changes, a new event comes at the end.

| Index | Entry | Bytes | Fields: offset, name, type |
|---|---|---|---|
| 0 | `relbook.ordered` | 192 + text | 0 `release` u64; 8 `approval` u64; 16 `piece` u8[16]; 32 `old_digest` u8[32]; 64 `new_digest` u8[32]; 96 `mark` u8[32]; 128 `person` u32; 132 `name_bytes` u16; 134 `plan_bytes` u16; 136 `declaration_bytes` u16; 138 `replay` u8; 139 `way` u8; 140 `project` u32; 144 `commit` u8[32]; 176 `approved_by` u32; 180 `approval_what` u8; 181 `spare_byte` u8, 0; 182 `spare_code` u16, 0; 184 `spare_number` u64, 0 |
| 1 | `relbook.person_found` | 24 | 0 `release` u64; 8 `customer` u64; 16 `project` u32; 20 `spare_number` u32, 0 |
| 2 | `relbook.copy_ready` | 24 | 0 `release` u64; 8 `until_us` i64; 16 `project` u32; 20 `spare_number` u32, 0 |
| 3 | `relbook.moved` | 32 | 0 `release` u64; 8 `share` u32; 12 `value` u32; 16 `step` u16; 18 `stage` u8; 19 `by_whom` u8; 20 `property` u8; 21 `spare_byte` u8, 0; 22 `spare_code` u16, 0; 24 `project` u32; 28 `spare_number` u32, 0 |
| 4 | `relbook.yes_wanted` | 32 | 0 `release` u64; 8 `step` u16; 10 `reach` u8; 11 `now_at` u8; 12 `why` u8; 13 `spare_byte` u8, 0; 14 `spare_code` u16, 0; 16 `project` u32; 20 `round` u32; 24 `spare_number` u64, 0 |
| 5 | `relbook.agreed` | 40 | 0 `release` u64; 8 `number` u64; 16 `person` u32; 20 `step` u16; 22 `what` u8; 23 `spare_byte` u8, 0; 24 `project` u32; 28 `round` u32; 32 `spare_number` u64, 0 |
| 6 | `relbook.stop_asked` | 32 | 0 `release` u64; 8 `question` u64; 16 `person` u32; 20 `from_whom` u8; 21 `why` u8; 22 `question_what` u8; 23 `spare_byte` u8, 0; 24 `project` u32; 28 `spare_number` u32, 0 |
| 7 | `relbook.differed` | 48 | 0 `release` u64; 8 `sequence` u64; 16 `before` u64; 24 `after` u64; 32 `kind` u16; 34 `spare_code` u16, 0; 36 `field` u32; 40 `project` u32; 44 `spare_number` u32, 0 |
| 8 | `relbook.stopped` | 56 | 0 `release` u64; 8 `value` u64; 16 `limit` u64; 24 `sequence` u64; 32 `wrong_given` u64; 40 `kind` u16; 42 `reason` u8; 43 `stage` u8; 44 `spare_figure` u16, 0; 46 `spare_system` u16, 0; 48 `project` u32; 52 `spare_number` u32, 0 |
| 9 | `relbook.ended` | 48 | 0 `release` u64; 8 `compared` u64; 16 `wanted` u64; 24 `wrong` u64; 32 `line` u32; 36 `result` u8; 37 `reason` u8; 38 `reasons_of` u8; 39 `spare_byte` u8, 0; 40 `project` u32; 44 `spare_number` u32, 0 |
| 10 | `relbook.frozen` | 16 | 0 `person` u32; 4 `is_on` u8; 5 `reason` u8; 6 `spare_code` u16, 0; 8 `project` u32; 12 `spare_number` u32, 0 |
| 11 | `relbook.figures_wanted` | 32 | 0 `release` u64; 8 `answers` u32; 12 `step` u16; 14 `judge` u8; 15 `named` u8; 16 `project` u32; 20 `round` u32; 24 `spare_number` u64, 0 |
| 12 | `relbook.figures` | 128 | 0 `release` u64; 8 `compared` u64; 16 `wanted` u64; 24 `wrong` u64; 32 `due` u64; 40 `shown` u64; 48 `step` u16; 50 `ready` u8; 51 `judged` u8; 52 `named` u8; 53 `spare_byte` u8, 0; 54 `spare_code` u16, 0; 56 `figure` char[32]; 88 `before_cases` u32; 92 `before_total` u32; 96 `now_cases` u32; 100 `now_total` u32; 104 `counted` u32; 108 `needed` u32; 112 `project` u32; 116 `round` u32; 120 `spare_number` u64, 0 |
| 13 | `relbook.found_live` | 120 + text | 0 `project` u32; 4 `name_bytes` u16; 6 `by_whom` u8; 7 `spare_byte` u8, 0; 8 `journal_line` u64; 16 `digest` u8[32]; 48 `before` u8[32]; 80 `commit` u8[32]; 112 `spare_number` u64, 0 |

Fields named `spare_...` are plain fields with the range 0 to 0: a later version may widen the range.

`stage`, `property` and `share` of `moved` are written again from what is stored. So before one of these ranges is widened, a version that takes
the new values must be live already (docs/architecture.md, 6.4): an older one would write them, and the runtime would refuse its step.

A release is named by its project and its number: each project counts its own releases, from 1 and without a gap. So every entry about a release
has `project` (1 to 4,294,967,295) beside `release`. `round` says above which version a running release stands: 0 at the beginning, one more each
time `found_live` puts another version below it. `yes_wanted` and `figures_wanted` give it, `agreed` and `figures` give it back, and an answer
from an earlier round counts for no step.

The other ranges:

| Entry | Ranges |
|---|---|
| `ordered` | `name_bytes` 1 to 47, `plan_bytes` 0 to 4,096, `declaration_bytes` 0 to 8,192, all three together at most 12,288: the largest plan, the largest declaration and a name do not fit together. The text behind it is the name, the plan, the declaration, without a gap. `replay` 1 green, 2 not proven; `way` 1 a system as a file, 2 a feature switch, 3 the whole program; `project` 1 to 4,294,967,295. `commit` is the commit on the good line from which the new version was built: 20 bytes and 12 zeros, or all 32; all zero: not known. `approval` is the number of the yes that allows this order, `approval_what` its kind: 0 none, then as `what` in `agreed`; a number without a kind is refused. `approved_by` is the person who gave this yes, 0: not known. `person` and `mark` are the person who asked for the change and gets it first |
| `moved` | `share` 0 to 10,000; `step` 1 to 16; `stage` 1 shadow, 2 on a copy, 3 one person, 4 a share, 5 all, 6 attached; `by_whom` 1 the plan, 2 a person; `property` 0 to 3, the place in the application's list |
| `yes_wanted` | `reach` 0 nobody real, the coming step is the copy, 1 one person, 2 a share, 3 all users; `now_at` a stage, 0 before the first; `why` 0 this step always waits, 1 the plan says so, 2 the replay is not proven, 3 the person is not known here, 4 a figure got worse, 5 too little use, 6 another version was put below the release |
| `agreed` | `what` the number is: 1 a question, 2 an act, 3 a press on the page of the release. The number of a press is the number of the stored call or line that carried it |
| `stop_asked` | `from_whom` 1 a person, 2 the factory; `why` 1 stop, 2 send back; `question` is the number of the question, act or press that the stop came with, `question_what` its kind as `what` in `agreed`, 0: none. A number with the kind 0 is not noted; the stop works all the same |
| `stopped` | `reason` 1 to 8, the numbers of `relguard_reason`; `stage` 0 to 6. `spare_figure` is kept for the figure that got worse (its place in the table of the application, plus one), `spare_system` for the system of a whole program in which it was seen |
| `differed` | `spare_code` is kept for the system of a whole program in which it was seen. In `differed` and in `stopped`, `spare_number` is kept for the round in which it was seen, plus one; 0: not told |
| `ended` | `result` 1 live, 2 taken back, 3 sent back, 4 the way back failed, 5 refused, 6 nothing to release, 7 this order is known already, 8 nothing was stopped; `reasons_of` says whose number `reason` is: 0 the list below, 1 `relplan_reason`, 2 `reldecl_reason` |
| `frozen` | `is_on` 0 or 1; `reason` 1 a person, 2 the factory, 3 a test: three separate switches, for each project and for all; `project` 0: all projects. This is the only entry in which 0 stands |
| `figures_wanted` | `judge` and `named` 0 or 1 |
| `figures` | `ready` and `named` 0 or 1; `judged` 0 not judged, 1 too few, 2 not worse, 3 worse: `relguard_fact` and one more |
| `found_live` | `project` 1 to 4,294,967,295; `name_bytes` 1 to 47, the name of the system is the text behind it; `by_whom` 1 a release, 2 the starter went back by itself, 3 a person by hand, 4 not known; `journal_line` is the number of the line in the journal of the version store, 0: not known; `digest` is what really runs, `before` what ran before it, `commit` as in `ordered`; in `before` and `commit` all zero means: not known |

`ended` is also the answer to an order and to a stop that end nothing. An order with a number that was ordered before gets `result` 7, with reason
17 when the book still knows that it was live and 4 otherwise: it speaks of the order, not of the release. An order with reason 12 or 13 has
not used its number, so a real release with this number can follow in the log. A stop of a release that runs no
more gets `result` 8: with reason 1 or 2 its version is barred from now on, with 15 or 16 nothing happened. These answers change nothing in the list
of ended releases.

Reasons of its own in `ended`: 1 the guard, 2 a word, 3 the plan is over, 4 an old number, 5 this version was stopped, 6 the book is full, 7 no
place for one more system, 8 an unknown property, 9 the order starts from another version than the one that is served, 10 this way
is not served yet, 11 the number of a yes without its kind, 12 not the next number
of the project, 13 no place for one more project, 14 the version below was stopped, 15 the book knows no version of this release, 16 a stop
by a person without a name, 17 it was live.

## Where it differs from the plan (issue 1610)

- The entries are called `relbook.*`, not `release.*`: a library is named like its folder. The C types keep `release_`.
- `now`, `by` and `from` are called `now_at`, `by_whom` and `from_whom`, because no name here has under three letters or is a word of others.
- `ended` has the byte `reasons_of`; two libraries number the reasons of a refusal, each for itself. One spare byte is left there.
- `figures_wanted` and `figures` are new. The plan says that summed figures are events once a step, but names no event for them, and a pure module
  cannot ask the checker by itself.
- Every entry about a release has its project, and four have the round; `moved`, `yes_wanted`, `agreed`, `stop_asked`, `differed`, `stopped`,
  `ended`, `figures_wanted` and `figures` are 8 or 16 bytes larger for it.
- `ordered` is 48 bytes larger than in the plan: project, commit, who gave the yes and of which kind it is, and spare bytes. `copy_ready` has 8 spare
  bytes more, `stopped` two spare fields for one; `frozen` has the project in its spare bytes; `agreed` knows a
  press; `way` knows the whole program; `found_live` is new. The other sizes of the plan's table are as written there.

## Who writes what

| Entry | Written by |
|---|---|
| `ordered`, `stop_asked`, `frozen` | the application, for the factory or a person whose right it has checked |
| `agreed` | the application, from an answered question, an `acts.accepted` or a press on the signed-in page; never from `acts.agreed`, which is only the note of a touch |
| `person_found` | the application, for an address that its own sign-in has checked |
| `copy_ready` | the application: the copy of the data stands until `until_us` |
| `found_live` | the application, at every start, for each system of which it knows the version that really runs |
| `figures`, `differed`, `stopped` | the checker of the application |
| `moved`, `yes_wanted`, `figures_wanted`, `ended` | the module `relbook`; the application adds an `ended` with 4 when the way back failed |

Rules for the checker: every `figures_wanted` gets one `figures` with `ready` 1 when it is ready, has compared `answers` more answers, has judged (`judge`)
and has seen the named figures (`named`). An answer with `ready` 0 only adds counts. `compared`, `wanted` and `wrong` are what came since the last
`figures`, never the whole sum; `due` and `shown` are masks of the declared changes. It writes no more `differed` than `relbook_differed_left` says.

## The book (`relbook_book.h`, target `:book`)

The state, its folds and all readings, as plain functions. They lie here because a module may use only the catalog of another module. State types are
not part of the lock.

| Reading | Answer |
|---|---|
| `relbook_share` | for one system of one project both digests and what `relroute` needs. False when no release of it runs or is live: the application goes on with the version it has, after a way back `old_digest` of the ended release |
| `relbook_for` | for one customer the new versions that this person has: project, digest, commit, mark, how far the next step goes, sentence and places of the declaration, and the declared changes that were due and never seen (`not_seen`) |
| `relbook_may_agree` | whether a yes would count, and if not, why |
| `relbook_may_freeze` | whether a freeze would count; `relbook_held` says whether a project is held back |
| `relbook_next_of` | what a release does next at a time |
| `relbook_end_of` | one of the last 32 that ended, with project, commit, both digests, the stop and the facts of the guard |
