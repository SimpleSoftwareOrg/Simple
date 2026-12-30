# lib/ds/relline

The line of releases of one app: which changes each release holds, and who agreed to them. One `relline` for each app, at most
16 apps. Pure: the caller hands in what landed on the good line, and stores nothing here but this memory (581,648 bytes,
always `static`). All zero is the empty line of app 0. A call that is refused changes no byte of the line.

## What a release holds

A release has a **place**, a version of the good line. It holds all changes that touch the app and landed at or before its
place, and its **open repairs**: single changes from behind its place. It always holds everything that the release it was cut
from holds. Its list names what it has and that one has not, in the order of the caller's rows, each with its approval.

## The calls

| Call | What it does | Refused when |
|---|---|---|
| `relline_begin` | an empty line for an app | app 16 or above (`false`) |
| `relline_cut` | freezes the next release: changes, digest of the program and of each system | see below, in this order |
| `relline_forget` | drops the oldest kept release | `LAST_ONE`: only one or none is left |
| `relline_find` | a kept release, or `NULL` | |
| `relline_unapproved` | the first, second, ... change of the list without approval, or `NULL` | |
| `relline_between` | what one gains and loses from one release to another, also going back | `NO_SUCH_RELEASE`: one of the two is not kept. `NOT_KEPT`: one on the way is not. `NO_ROOM`: a list of the caller is too small. Then both lists are empty |

A cut is refused with

- `RELEASES_FULL`: 64 are kept, forget one first; or the numbers are used up,
- `NO_SUCH_RELEASE`: `from` is not kept. Only the very first cut has `from` 0, and it cannot be a repair,
- `OLDER_PLACE`: the place is before that of `from`, or the first place is 0,
- `REPAIRS_FULL`: a repair, and `from` has 16 open ones already. An ordinary cut is not refused for this and closes those up to
  its place,
- `SYSTEMS_FULL`, `NO_DIGEST`: more than 16 systems, or a digest that is all zero,
- `BAD_ROW`: a row with number 0, version 0 or an app above 15, also when it is not for this app,
- `CHANGES_FULL`: more than 512 changes for the list,
- `TWICE`: two rows of one number for the list,
- `NO_REPAIR`: the repair has no row for this app, or `from` holds it already.

`CHANGES_FULL` and `TWICE` are found in one pass over the rows: the one met first is named.

## Rules

- **`from` is the release that runs**, not simply the last number. So a cut that never went live does no harm.
- **Frozen.** Nothing changes a release after its cut. Approvals that come later are given by a new cut from the same `from`.
- **Not complete is an answer, not a refusal.** A change with approval 0 is named and the release is stored like any other. The
  answer speaks only of this list, not of the lists before.
- **A repair** is one change that landed on the good line, on the same place as `from`; `version` is not read. Two repairs are
  two cuts. A repair stays open until an ordinary cut has a place at or behind it, and is not listed a second time.
- **Apps.** Bit N of `apps` says that a change touches app N. When nobody knows, set all bits (`RELLINE_ALL_APPS`).
- **A change is its number and its version.** One that was taken back and landed again is a new row and is listed again. Two
  such rows for one list are refused: cut once at a place between them, then again from that release. For a repair hand in
  only the row that is meant.
- **Between** leaves out what both hold. Newest release first, in it the order of the cut. The release where the two ways meet
  may be forgotten already.
- **Forget** is for the caller to call. A release that runs must stay: the next cut needs it.

**What it cannot see.** A row that the caller left out. So hand in all changes behind the place of `from`; older ones do no harm.
Never cut at a place that the good line has not reached: a row that lands there later counts as held. The first release lists
all rows up to its place; with a long history hand in none.

Not here: git, builds, sending, the text of approvals, and which version runs (`lib/ds/verbook`).

## Tests

`relline_cut_test`, `relline_repair_test`, `relline_between_test`, `relline_limits_test` and `relline_refusal_test` are named after
the rules above. `relline_fuzz` plays 24 steps from any bytes on a growing good line and compares every answer, list and
difference with plain sets of rows.
