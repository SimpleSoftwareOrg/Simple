# buildgraph

Packages, targets, files and includes of the repository as flat tables: who uses whom, what a file touches, what must be green.

There are no pointers in it, only numbers: the bytes can be written to a file. Store them under their digest and ask `buildgraph_sound` after reading: it finds what would lead outside the table, not a changed name.

| You ask | Call |
|---|---|
| the package of a file | `buildgraph_package_of` |
| the direct parents of packages, all users, all that is needed | `buildgraph_add_parents`, `buildgraph_add_users`, `buildgraph_add_needs` |
| the targets that read a file | `buildgraph_add_touched`, on the table before the change and on the one after it |
| what must be green, by mode, and what is not covered | `buildgraph_required` |
| missing targets and files, a circle | `buildgraph_faults`, `buildgraph_circle` |

`buildgraph_make` gets all files with their digests, sorted, without the folder `gate/`; the caller reads. With the table before, only changed files are read again; owners, users and digests are worked out anew each time, so both ways give the same bytes.

A digest of a target covers its declaration, its files, all they include, and its deps. Zeros mean "not known": a text we cannot follow, a missing name, a circle, or one of these below. Never take zeros for "the same as before".

A pattern knows only `*`, inside one part of a path, and never takes a leading point. Another sign is a fault with its name.

Not here: reading files, choosing what to build, what the compiler sees, texts made from embedded files, line numbers.

The memory is the caller's: 9,330,768 bytes (9.3 MB) for `buildgraph`, 3,597,840 bytes (3.6 MB) for `buildgraph_work`.

## Real tree

Measured on main `65bcc6145` with a trial program compiled with `-O2 -std=c17` and a standalone SHA-256 implementation:

| Measure | Value | Room |
|---|---|---|
| Full build from nothing | 790.3 ms (15,581 files read) | |
| One changed `.c` file | 79.9 ms (1 file read) | < 300 ms |
| Files | 17,356 repository files (+1 trial binary in run) | 32,768 |
| Packages | 945 | 2,048 |
| Targets | 8,061 (1,812 lib, 5,097 test, 686 fuzz, 420 embed, 46 bin) | 16,384 |
| Parts | 14,291 | 32,768 |
| Uses / users | 25,200 / 25,127 | 49,152 |
| Settings | 1,975 | 8,192 |
| Owns | 16,114 | 32,768 |
| Includes | 63,914 | 114,688 |
| Text bytes | 1,326,703 | 2,097,152 |
| Faults / circles / unsure / unsafe | 0 / 0 / 0 / 0 | |
| Required list | 8,061 names, 352,593 bytes, pairs `7375 7375 686`, outside 686, digest `f06d4c8efd951d45` | |

All counts and the required-list digest match `real.py` on the same tree.
