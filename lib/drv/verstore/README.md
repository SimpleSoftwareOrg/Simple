# verstore: the versions of a program on disk

Keeps the files of a program's versions side by side in one directory, a small table that says which one is current, and a journal
of every change. It starts nothing and knows no rules: the caller decides, and gives the table as bytes of its own. All storage is
in `verstore`, about 121 KB. No clock and no process of its own: the caller gives the file port (`ports_kfs_t`) and the time. One
process at a time owns the directory.

| Call | Does |
|---|---|
| `verstore_open` | reads the table and the digest of every file it names. A file that is not whole is no error: `verstore_status` says it |
| `verstore_text` | the caller's bytes of the table on disk |
| `verstore_put` | stores a file under its digest and reads it back. A whole file that is there already is not written again, a damaged one is |
| `verstore_look` | reads one file: whole, damaged, missing or unread (the disk did not answer) |
| `verstore_change` | replaces the table: the caller's bytes, and the versions it names as `current` or `kept` |
| `verstore_refuse` | writes the line of something that the caller itself refused |
| `verstore_remove` | deletes one file, never one that the table on disk names |
| `verstore_status` | one row for each named version, then one for each other version file (`loose`, not read). `count` says how many there are, also when `rows` is too short |
| `verstore_row` | such a row as a line of text: `current whole 1048576 <digest>` |

## Files

| Name | Holds |
|---|---|
| 64 hex digits | a program or `.so`; the name is its SHA-256. Mode 0700: a write that a crash cut off leaves a hidden file, and the next one must be able to open it |
| `versions` | the table: a digest of all that follows, `versions 1`, its number, the named versions, its journal line, the caller's bytes |
| `journal` | one line for each change |

A line of the journal: `number time act result who digest reason`, for example `12 1766570400000 back done 7 <digest> wrong total`.

- `number` counts the tables. A line of a refusal has the number of the table that stays.
- `act` is `order`, `change`, `back`, `bar` or `freeze`. `result` is `done`, `refused` (by the caller), or why the store refused or
  failed: `not_whole`, `no_current`, `too_large`, `argument`, `no_room`, `failed`.
- `who` is the number of a person, 0 for none. `digest` is `-` when there is none.
- `reason` is cut at 96 bytes; each byte that is not printable ASCII becomes `?`.

An act that is none of the five gets `argument` and no line.

## Limits

- A table names at most 128 versions and holds at most 28,672 bytes of the caller. `lib/ds/verbook` writes at most 25,596 bytes for
  its 128 rows, so a full one can still go back and bar. A larger table is refused with `VERSTORE_TOO_LARGE`; nothing is cut.
- The file `versions` has at most 40,960 bytes.

## Rules

- **No table names a current version whose file is not whole.** `verstore_change` reads all named files first. A `kept` one may be
  damaged or missing; it is marked so.
- When there is a current version, a table without one is refused. A table that names two is refused with `VERSTORE_ARGUMENT`; one
  on disk is damaged.
- After a crash at any step the old or the new table is there. The table holds its own journal line, so a line that a crash cut
  off is written at the next start; before that, the table is written once more, to be sure that it stays.
- **No change while a line waits.** When the line of a done change could not be written, the change stands and
  `verstore_line_waits` says so. The next change or refusal writes that line first, or fails.
- A damaged table, or one older than the journal, closes the store (`VERSTORE_DAMAGED_TABLE`): nothing is changed or deleted until
  a person has put the two files right. A damaged journal stops only changes and refusals.
- When the disk failed and another table than before is there, the store is closed until it is opened again.

## When a part is gone

A line has the number of its table, so each of the two files tells whether the other one is missing.

| Table | Journal | What `verstore_open` finds |
|---|---|---|
| missing | cannot be made out, or its last line has a number above 0 | a lost table: `VERSTORE_DAMAGED_TABLE`, the store is closed |
| number above 1 | missing | a lost journal: the store opens and can be read, changes and refusals get `VERSTORE_DAMAGED_JOURNAL` |
| number 1 | missing | no loss: a crash may have come before the first line. The table brings that line |
| missing | missing, empty, or only lines with number 0 | a new store, also when files of versions are there. Lines with number 0 are refusals from before the first table |

- A last line that was cut off counts too: its number shows that there was a table. Such a journal is left as it is.
- A journal whose last whole line is two or more numbers behind the table lost lines. It is treated like a missing one.
- When the table is missing and the disk fails on the journal, `verstore_open` says `VERSTORE_FAILED` and the store is closed: nobody
  knows yet whether it is a new one.
- When both are gone and only files of versions are left, nothing tells the loss.

The file port has no rename of its own: its `replace` writes under another name, syncs and renames. So the store reads the file
back after the rename. Until then no table names it. The journal is never shortened, except for a line that was cut off.

## Tests

| Test | Covers |
|---|---|
| `verstore_crash_test` | a crash at every file step of two changes and a refusal, with a second crash up to 12 steps later |
| `verstore_change_test` | what a change needs, the largest table, going back and barring with a full one, failed writes |
| `verstore_damage_test` | damaged, missing and unreadable files; every single byte of a table changed, and every shorter length |
| `verstore_loss_test` | a table or a journal that is gone, a journal that lost its last lines, two current versions |
| `verstore_files_test` | putting, reading back, deleting, the rows of the status |
| `verstore_journal_test` | the line of each act and each result, lines cut off at every byte, a damaged journal |
| `verstore_fuzz` | any calls with faults and crashes; any bytes as journal, and as a table with a right digest |
