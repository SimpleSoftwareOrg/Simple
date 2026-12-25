# apps/club/face

The pages of the club: what their blocks are built from. Only the skeleton is here.

## Layout

- `face_hours.h`: the hours, in venue time, at which a phase of the day starts, and at which "tonight" changes.
  Day 12, evening 18, night 23, close 4, morning 7. "Tonight" changes at 07:00; which day that is, is told by `words_shown_day` of `lib/view/words`.
- `addresses.c`: the one table of addresses, for the server and, as one expression, for the script of the page: `/`, `/nights`, `/night/{night}`,
  `/shifts`, `/menu`. `thing` says which links of a list lead to a page, `parent` where Back leads. A new page is a new row, and the line `ADDRESS` in
  `apps/club/clubd/page/club.js` with it; `page_addresses_test` in `apps/club/clubd` compares them.
- `screens.list`: the lock, that is, the numbers and names of blocks, pages, settings and sources that are kept for ever.
- `tests/screens.list.held`: the second copy of the lock that the test compares with.
- `tests/lockrules.*`: the reader and checker of the lock, used by the test only.
- `tests/invented/`: the invented club of the tests: people, words and family files.

## `screens.list`

It is the screens lock. It does not end in `.lock` because the repository keeps that ending for the lock file of a catalog.

Each line has four words parted by one space and ends with a line feed. There are no empty lines.

| Line | Meaning |
|---|---|
| `family NAME FIRST LAST` | the family `NAME` owns the numbers `FIRST` to `LAST`, for each kind; a further line with the same `NAME` gives it one more range |
| `KIND FAMILY NUMBER NAME` | one entry; `KIND` is `block`, `page`, `setting` or `source` |

A name is 1 to 24 bytes, a lower-case letter and then lower-case letters, digits or `_`, without `__`. The name of a `source` may be
several such names parted by dots (`pos.list_products`), at most 24 bytes together. No block and no page is named `new`, `first`,
`all` or `list`, or begins with `my_`, `list_`, `all_` or `club_`; no block is named `menu`, which is a page, and no block ends in `_` and a
digit, which marks a copy. A number is 1 to 65,535 without
a leading zero. At most 16 `family` lines and 512 entries; the file is at most 32,768 bytes. Ranges of two `family` lines never overlap, also those
of one family. Within one kind, a number and a name stand once. A number lies in one of the ranges of its family.

A family that has used up its numbers, or a new family, gets a new `family` line with a free range; no number moves. The next free
number is 121.

The limit of 24 bytes for a source name may be raised, never lowered. An instruction reads up to 48 bytes; a longer name finds no
source.

A new block is one new line, the same in `screens.list` and in `tests/screens.list.held`.

## What the test sees, and what it does not

The test is red when a line of the held copy is not in the lock (removed or renumbered), when the lock has a line that
the held copy does not have, when the same lines stand in another order, and when a line breaks a rule above. The order
counts because the place of a block line in the list is the number a build knows it by.

It cannot see a change made in both files at once: the test has no older version to compare with. A reader of the pull
request has to look for removed or changed lines in the two files. It does not
check that a name of the lock is used by a block or a page.

The ranges may be changed until a stored sheet can name a block.

## What a page may do (`deeds_all.h`, target `deeds`)

`club_deeds` has one row (`face_deed`, see `lib/view/face`) for each action of the club that changes something: its verb, how dangerous
it is, what a second press would do, the read with the state before, and for a grave one the warning and the word to type.

- A row without a button (`served` 0) has a whole sentence in `ask` that says how to ask Claude, with an invented example.
- 25 rows are never offered (`FACE_NOT_OFFERED`); each has its reason, which a page may show.
- `deeds_rest.c` holds the rows of all families whose own file does not exist yet. Whoever writes the file of a family takes its rows out of
  there, lowers `CLUB_DEEDS_REST` and adds the new part to `club_deed_parts`; nothing else changes.
- An action that is new in Front needs its row in the same change. The danger of each action, what a second press does, when it is
  finished, its form number and what raises its danger are written a second time in `tests/deeds_pinned.h`: danger may be raised in any
  change, and lowered only when the owners say so.
- `club_deeds_exact` names the actions that must send the exact ids of the thing on the page.

`deeds_all_test` compares the rows with the actions Front declares and judges them with `face_deeds_check`.
