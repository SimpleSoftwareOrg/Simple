# tools/lake/usage/owner

Which account a session belongs to. Pure: no files, no clock.

`usage_owners_read` reads the text of `owners.tsv`, one line per session, each with a line end, tabs between the columns:

| Column | What |
|---|---|
| session | 1 to 64 bytes |
| account | 1 to 32 bytes |
| source | who said so, 1 to 64 bytes; checked and not kept |

All of it is printable ASCII. The lines are sorted by session in byte order, at most 4,096 of them.

| Result | Meaning |
|---|---|
| `USAGE_OWNERS_OK` | the whole table is there |
| `USAGE_OWNERS_MALFORMED` | a column is missing, empty, too long or not printable, or the line end is missing |
| `USAGE_OWNERS_UNSORTED` | the session belongs before the one above it, or is the same |
| `USAGE_OWNERS_FULL` | more than 4,096 lines |

On any result but OK the table is empty and `line` holds the number of the bad line. `usage_owner_of` gives the account, or
`NULL` when no line names the session. A `usage_owners` has about 400 KB and belongs into the static memory of a program.

## Tests

`usage_owner_test` and `usage_owner_fuzz`: an accepted table is in order, every session of it is found, and what is written
back stands in the text.
