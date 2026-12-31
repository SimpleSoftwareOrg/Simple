# tools/evnames

Prints which kinds of events an application has, and the fields of each, as lines of text. It reads only the application that is compiled into
the program: no event file, no folder, no network. It knows nothing of who reads the listing, so a server program may use it.

| Function | What it does |
|---|---|
| `evnames_print` | writes the listing piece by piece to a function; needs a folder for each catalog |
| `evnames_print_plain` | the same with one folder for all catalogs |
| `evnames_program`, `evnames_program_plain` | the same to standard output, as the end of a program: 0, 3 when a catalog has no folder, 6 when the output cannot be written |

`clubd names` ([`apps/club/clubd`](../../apps/club/clubd/README.md)) prints the club's, `names-demo` and `names-factory`
([`tools/lake/names`](../lake/names/README.md)) those of the demo and the factory. The lake turns a listing into SQL.

## The listing

Tabs between the words, a newline after every line, decimal numbers. (`tools/lake/names/typed.py`: removed on 31 December 2026, last in 63113b7d2.)

| Line | Words after the first |
|---|---|
| `lakenames` | `1`, name of the application. The first line, once |
| `kind` | system (from 1), kind, system name, catalog, entry, `internal` or `external`, bytes of the fixed part, `none`, `text` or `records`, largest tail, bytes of one record, folder |
| `field` | name, type, place, count, `plain`, `reserved`, `part` or `count`; one for each field of the kind above |
| `record` | the same for a field of one tail record; its place counts from the begin of the record |

The first word is `lakenames` for ever, because the lakes check it.

## Tests

`evnames_test`: an application made up for it against `tests/made.names`, missing folders, an output that fails, an application without kinds.
