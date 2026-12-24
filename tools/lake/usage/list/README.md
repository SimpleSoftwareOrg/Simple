# tools/lake/usage/list

Reads the list of files that are to be collected, and refuses it when it is not in order. Pure: no files, no clock.

One line per file, each with a line end, tabs between the columns:

| Column | What |
|---|---|
| kind | a word of the caller's table; the table gives each word a rank |
| account | at most 32 bytes, or `-` for none |
| model | at most 64 bytes, or `-` for none |
| inode, size | whole numbers of 64 bits |
| changed | change time in microseconds since 1970 |
| path | 1 to 512 bytes, the last column, may hold spaces but no control characters |

**The order matters**, because the first row of an answer id wins: rank of the kind, then change time, then path in byte
order. The first bad line stops the reading; `line` holds its number and no file is given.

| Result | Meaning |
|---|---|
| `USAGE_LIST_OK` | `count` files, in the order of the list |
| `USAGE_LIST_MALFORMED` | a column is missing, empty or not valid, or the line end is missing |
| `USAGE_LIST_UNSORTED` | the line belongs before the one above it |
| `USAGE_LIST_REPEATED` | the path stood in the list before, whatever its kind and time |
| `USAGE_LIST_FULL` | more files than `capacity`, or more than 65,536 |

The caller owns `sources` (`capacity` elements) and `index` (512 KiB, `lib/ds/slotindex`, finds a repeated path).
Account, model and path point into the text, which must stay as it is while the list is used.

`usage_list_start` and `usage_list_add` build the same list line by line, `usage_list_find` gives the file of a path, and
`usage_source_write` writes a line without its end. `tools/lake/usage/marks` uses them.

## Tests

`usage_list_test` and `usage_list_fuzz`: an accepted list is in order, has no path twice and writes back byte for byte.
