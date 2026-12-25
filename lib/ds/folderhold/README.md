# lib/ds/folderhold

Who has reserved which folders, so that no other piece of work starts in them, above them or below them. Folders that a
piece of work only expects to change are written down too, but they refuse nothing. Pure: no clock, no file system, a
path is only a text. The memory belongs to the caller: 2,359,304 bytes, and all zero is the empty book.

| Function | What it does |
|---|---|
| `folderhold_ask` | says what `folderhold_take` would say, and changes nothing |
| `folderhold_take` | takes all paths of a wish for one owner in one kind, or none |
| `folderhold_meets` | counts the other owners that expect this folder, one above or one below, each once; 0 for a path that is not sound |
| `folderhold_free` | frees everything of an owner; gives the number of rows that went |
| `folderhold_free_kind` | frees only what an owner has reserved, or only what he expects; gives the number of paths |

The answers in the order in which they are looked for; the first fault counts:

| Answer | When |
|---|---|
| `FOLDERHOLD_NO_OWNER`, `FOLDERHOLD_UNKNOWN_KIND`, `FOLDERHOLD_BAD_COUNT` | owner 0; neither reserved nor expected; no path or more than 32 |
| `FOLDERHOLD_BAD_PATH` | empty, more than 128 bytes, an empty part, `.` or `..` as a part, a byte below 0x20; `index` names the path |
| `FOLDERHOLD_HELD` | only for a reservation: another owner has reserved this folder, one above or one below. `index` is the path of the wish, `owner` and `path` are the other owner and the folder he has |
| `FOLDERHOLD_FULL` | the new rows do not fit |
| `FOLDERHOLD_TAKEN` | everything is written |

- **A path covers everything below it, by whole parts.** `lib/ds/item` covers `lib/ds/item/src` and not
  `lib/ds/itembook`. Capital letters count. The whole tree cannot be reserved with one path.
- **All or nothing.** A refused wish changes no byte.
- **An owner is never in his own way.** He may take a folder above or below one that he has.
- **An expectation is never refused because of a folder of somebody else,** also not below a reserved one. Whoever wants
  to build asks for a reservation.
- **One row for an owner and a path.** The row knows both kinds. After `folderhold_free_kind` with reserved, what was
  expected still stands there. Expected folders are reserved without a new row, so also in a full book.
- **Full means "wait", never "free".** Nothing was written, so this wish stops nobody. For a reservation the answer also
  says that nobody else has reserved a folder in its way. For an expectation it says nothing about that: somebody may
  have reserved the very same folder. An expectation that did not fit is not counted by `folderhold_meets`.
- **How many are enough.** 16,384 rows are 4 folders for each of 4,096 open items, the most that `itembook` keeps open,
  or 512 items with 32 folders each.
- **Slices.** `path` of an answer points into the book and is good until the book changes. The paths of a wish must not
  point into the book.

How long a folder may be held, rights on files and conflicts in texts: not here.

`tests/folderhold_take_test.c` covers taking and refusing, `tests/folderhold_free_test.c` freeing and the two kinds of
one owner, `tests/folderhold_expect_test.c` what is expected, `tests/folderhold_path_test.c` the paths, and
`tests/folderhold_limit_test.c` the limits. `tests/folderhold_fuzz.c` compares every answer and every row with a plain
list, in an empty book and in one with 3 free rows.
