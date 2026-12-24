# lib/ds/landowed

Breaks that were agreed before, and who still has to follow. A change may break folders that use it when it named them
and a reader said yes to that. It lands, and each red check in such a folder becomes a row: owed. The state is a fold over
facts: the same facts give the same bytes again. Pure, no clock. The caller owns the state (one `landowed`), all zero is
the empty table. The caller may read the rows and the offers.

`landowed_apply` enters one fact. A fact that does not fit changes no byte and gets a named refusal. The fields a kind does
not name are not read; lists are read during the call and not kept.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| breaks named | change, folders | remembers which folders this version will break; an older version and its yes go | no folder, 33 folders, a version not above the one that is there, 64 offers |
| breaks agreed | change | the yes of a reader for this list | no offer of exactly this version, agreed already |
| offer gone | change number | its names and its yes go | no such offer |
| landed | landing, time, build | opens a row for each red that is not owed yet; the names of the landed changes go | a number not above the last landing, a red that nobody answers for, a 257th row |
| task opened | red, task | writes the number of the repairing task into the row; a later number replaces it | not owed, task 0 |
| check green | red, landing | the row goes | not owed, not newer than the last landing with this red, a landing that is not known yet |

- **A red** is a check and its folder. Both numbers come from the caller. Only the same pair is the same red.
- **A build** is the stack of changes that lands together, front first, and its reds.
- **`landowed_look(table, build, red)`** says who answers for one red: `LANDOWED_OWED` (with the change and the landing that
  opened the row), `LANDOWED_AGREED` (with the first change of the stack that named the folder and has its yes),
  `LANDOWED_NOT_AGREED` or `LANDOWED_NOT_NAMED`. The last two hold the build back. An owed check is no new mark on latest.
- **`landowed_may_land(table, build)`** gives the answer `landed` would get for these reds. A landing enters all its rows
  or none.
- **`landowed_holds_good(table, landing)`** is true for the landing that opened a row and all after it, as long as the
  row is there: the tree of that landing is red already.
- **`landowed_overdue(row, now_s)`** is true from 24:00:00 on. A clock before `since_s` is not overdue.
- **Red again.** When an owed check is red in a later landing, the row stays with its change and its time, and
  `red_landing` moves. A green must come from a landing after that one.

What the caller must do:

- Enter every landing, also one without a red. Leave out reds that were cleared as unsteady.
- Enter no other fact between the yes of `landowed_may_land` and `landed`. Otherwise `landed` can be refused although the
  branch has moved.

What it cannot see: a named folder whose red shows only after the landing opens no row, because the names are used up. And
while a check is owed, a second fault in the same check stays hidden until the first one is repaired.

Opening or giving out the task, judging whether a break is wise, repairing: not here.

`tests/landowed_test.c` covers what may land, `tests/landowed_row_test.c` the life of a row, `tests/landowed_limits_test.c`
limits and refusals. `tests/landowed_fuzz.c` enters random facts on 0 to 256 rows: a refused fact changes no byte, no row
goes without its own green, each red of a landing was owed or agreed to, and the accepted facts give the same bytes again.
