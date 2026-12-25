# apps/club/face

The pages of the club: what their blocks are built from. Only the skeleton is here.

## Layout

- `face_hours.h`: the hours, in venue time, at which a phase of the day starts, and at which "tonight" changes.
  Day 12, evening 18, night 23, close 4, morning 7. "Tonight" changes at 07:00.
- `face_night.h`, `face_night.c`: the night shown as tonight (it changes at 07:00 venue time) and the night before it, for
  display only; the ledger keeps noon to noon.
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
