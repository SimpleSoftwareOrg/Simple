# tools/lake/names

System 3, kind 4117 becomes a word, a table with columns, and a place in the code. Two parts:

- **`names-demo`** (C) walks the application that `demo` writes its event file with, and prints every kind and field. The library
  `:names` does it for any `ev_application`; each application gets one tiny program.
- **`typed.py`** (Python) turns this listing into SQL for a lake of `tools/lake/parquet`: one view for each kind.

```
gate/tools/buck2 build //tools/lake/names:names-demo --target-platforms toolchains//:linux_release --show-full-output
names-demo > demo.names
python3 -I -B tools/lake/names/typed.py demo.names LAKE --full > views.sql
```

`names-factory` does the same for the application `factory`, without a table of folders: every line names `apps/factory/app`. So a new catalog
there needs no change here.

Load `views.sql` into DuckDB and ask, for example:
`SELECT head_time_us, request, amount FROM kiosk.desk__desk_ask ORDER BY head_seq`.

## The listing

Tabs between the words, a newline after every line, decimal numbers. `typed.py` refuses anything else.

| Line | Words after the first |
|---|---|
| `lakenames` | `1`, name of the application. The first line, once |
| `kind` | system (from 1), kind, system name, catalog, entry, `internal` or `external`, bytes of the fixed part, `none`, `text` or `records`, largest tail, bytes of one record, folder |
| `field` | name, type, place, count, `plain`, `reserved`, `part` or `count`; one for each field of the kind above |
| `record` | the same for a field of one tail record; its place counts from the begin of the record |

`clubd names` prints the same for the club (`apps/club/clubd`). `names-demo` ends with 0, with 3 when a catalog has no folder, with 6 when the output cannot be written.

## The views

- The name is `"<system>"."<last word of the catalog>__<entry>"`, with `_` for `.`. The columns of the lake's head begin with
  `head_`, because a payload may have a field `kind` or `system`. Then come the fields; reserved ones are left out.
- An array of `u8` is a BLOB, `char` a text without the zeros at its end, any other array a list. A `part` field `x` gives the
  number `x` and the text `x_text`. In a text that is no UTF-8, for example one cut inside a letter, every byte outside of plain
  ASCII stands as `\xC3`, and so do quotes, backslashes and control characters. Tail records are one list, `tail_records`, cut
  at the number that fits the largest tail.
- A payload shorter than its fixed part keeps its row, with empty payload columns. A kind without a file has a view without
  rows. `typed.py` looks into LAKE for this: run it again when a new kind has appeared.
- `head_version` is empty when the file has no column `version`, or a 0 in it (#1324 adds the column).
- Numbers are little-endian. Entries never change and catalogs only grow at the end, so a listing of today reads old files too.
- `typed.py` ends with 0, with 1 for wrong arguments, with 2 when the listing, LAKE or `harmless.txt` cannot be used.

## Content of people

`--full` shows every column, `--bare` the head and what `harmless.txt` names (`SCOPE ENTRY field|record NAME`). A new field is content until
somebody marks it. A text and its length are refused there. `tail_records` needs a harmless count.

- **`harmless.txt` is no lock.** Who may open the full files can read them past any view. What keeps content away is a copy
  without it (#1322) and a process that may open nothing else (#1481).
- **Marking a field is a decision of a person:** only counts, running numbers, times and codes. Never names, texts, their
  lengths, sums of money, numbers of persons, or a digest of a text.
- **Never mark, in `caller.known_sealed`, `caller.ask_sealed` and `caller.gone`:** the digest, `person`, `waiting`,
  `waiting_free`, `is_owner`, and the lengths of the sealed name and address. They tell something about a person and do not look
  like it. A test refuses these names in every entry `caller.*`.

## A new application, a new scope

A new application gets `src/names_<name>_places.c` (one row for each catalog: its address and its folder) and
`src/names_<name>_main.c`. A new scope without a row turns `every_scope_has_a_folder` red. A folder that was moved or deleted no
longer compiles, because the table includes its header by the whole path. A wrong word in a row is found only by `test_folders.py`.

## Tests

The C tests run with Buck2; `tests/demo` holds the test that links the whole demo. The Python ones are
`python3 -B tools/lake/names/tests/test_typed.py -v` and `test_folders.py`. The job `checks` of the CI runs only the second: the
first takes DuckDB 2.0.1 from the cache of `uv` (`LAKE_UV` names the binary) and is red without it. There is no fuzz target: the
input of the C part is constant data of the build. `test_random_payloads_equal_struct` compares drawn layouts and payloads with
Python's `struct`.
