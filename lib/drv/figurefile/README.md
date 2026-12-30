# figurefile: small tables from files

Reads small tables from files again when they change, and gives their rows to the caller.
For a screen only: nothing is stored as an event, and nothing may decide on these figures.

The driver looks every 5 seconds at up to 8 named files given by absolute path. Files must be on a
local disk: a slow disk holds the loop. System calls go through `figurefile_sys`; the real table is
`figurefile_sys_libc`.

| Call | Does |
|---|---|
| `figurefile_init` | copies names and paths; false for wrong settings, then every other call does nothing |
| `figurefile_driver` | returns the `drv` for the loop; `idle_ms` is the time to the next look |
| `figurefile_turn` | runs one look if due; for a window without a loop |
| `figurefile_report_of` | state, fault, row count, and file age for slot 0 to 7 |
| `figurefile_read` | pure reader for one table text |
| `figurefile_cell`, `figurefile_column` | reads a cell or looks up a column index in the head line |

## Form and checks

Tables are tab separated, with a head line of unique non-empty names and a line feed after every
line. Checks run in this order, and the first bad line wins:

| Refusal | When | Line |
|---|---|---|
| `TOO_BIG` | over 65,536 bytes | 0 |
| `NO_HEAD` | 0 bytes | 1 |
| `HALF_LINE` | last byte is not a line feed | line feeds + 1 |
| `MANY_ROWS` | line 258 (head plus 256 rows allowed) | 258 |
| `LONG_LINE` | over 4,096 bytes without its line feed | its number |
| `BAD_BYTE` | control byte below 0x20 except tab, or 0x7f | its number |
| `MANY_COLUMNS` | over 32 columns in line 1 | 1 |
| `BAD_HEAD` | empty or duplicate column name in line 1 | 1 |
| `OTHER_COLUMNS` | row column count differs from head | its number |

## Rules and limits

- Two looks in a row must see the same size, inode number, and modification time before a file is
  read. This holds for moved files too, so each change appears one look later. A writer that stops
  for more than 5 seconds at the end of a line cannot be told from a finished file, so writers must
  write beside the path and move it into place.
- Links, folders, and pipes are refused as `NOT_PLAIN` without following them.
- `GONE` is not `GOOD` with 0 rows. Both `GONE` and `REFUSED` keep the row count and
  the age of the last good table.
- Age is the wall clock minus the file's modification time (0 if in the future), not the age of the
  figures inside it. Without a wall clock or rows yet, `age_known` is false.
- `take` runs inside the turn: copy what you need, because the table's texts are gone afterwards.
- Memory: `figurefile` is about 79 KB (`static`, never on the stack). Limits: 8 files, 256 rows,
  32 columns, 4,096 bytes per line, 65,536 bytes per file, 32-byte name, 1,023-byte path.

## Tests

- `figurefile_test`: driver timing, two-look rule, half writes, missing files, refusals, age, limits.
- `figurefile_table_test`: pure reader checks, exact limits, fault order, cells and columns.
- `figurefile_host_test`: event file is byte for byte equal with and without the driver.
- `figurefile_real_test`: `figurefile_sys_libc` on plain files, links, folders, pipes, moves, fds.
- `figurefile_fuzz`: repeated inputs compared against a second byte-by-byte reader.
