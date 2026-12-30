# lib/io/reqtime: how long each request took

One row for every request that a program answers, and one for every turn of the program that is awake for more than 100 ms. The rows go to
files of their own beside the event file. They are no events and no state: no replay reads them, and losing them loses nothing
([docs/measurements.md](../../../docs/measurements.md)).

## What a row holds

112 bytes, layout 1, `row/timerow.h`. A row that was torn by a power cut is found by its mark and its CRC-32C.

| Field | What it says |
|---|---|
| `began_us` | UTC in microseconds: the program accepted the connection, or the turn began |
| `kind` | `call`, `page`, `press`, `picture`, `measurement`, `file`, `media`, `hook`, `keys`, `turn` |
| `name` | the action (`family.action`), the method, or the page; of a turn the part that took longest |
| `status`, `ended`, `failed` | the HTTP status; `whole`, `cut`, `unanswered` or `unknown`; 1 when a tool said that it failed |
| `whole_us` | last byte of the request in to last byte of the answer out = `wait` + `own` + `sync` + `outside` + `still` + `send` |
| `wait_us` | from then until the run that answers it began |
| `own_us` | work of the program itself, for this request or for others in the same time |
| `sync_us`, `syncs` | the file system making writes last |
| `outside_us`, `calls` | exchanges with other servers |
| `still_us` | the program slept |
| `send_us` | inside the system's send |
| `longest_us` | of a request: the longest it can have lain unseen before the program accepted it; of a turn: its longest part |
| `bytes_in`, `bytes_out` | taken and sent; of a turn: written to files |
| `lost` | rows that this program lost since it started |

**Nothing about a person.** No arguments, no address, no token, no number of a caller, no text that anybody typed. A name is written only
when the program itself declared it; what a caller made up becomes `other` or `tools/call`. A name with a byte outside `a-z 0-9 . _ / -` is
`other`.

## The files

`times-YYYY-MM-DD.rows`, by UTC day, rows one after the other. A program only ever appends, without a lock, so two programs, one after the
other, write to the same file. There is no `fsync`: a power cut loses the last rows.

- At most 32 MiB for a day, about 300,000 rows, then the rest of the day is only counted in `lost`.
- At most 128 MiB for the folder. The oldest day goes first. Files with other names are counted in nothing and never touched.
- 256 rows are held in memory and written every 10 s, or when half are used. A file that cannot be written costs these rows and one line
  in the journal; the program goes on.
- 10,000 requests are 1.1 MB, 100,000 are 11 MB.

## Parts

| File | What it holds |
|---|---|
| `src/reqtime_book.c` | the clock, the turns, and which of four classes the time belongs to |
| `src/reqtime_line.c`, `src/reqtime_read.c` | what `lib/io/posix_listen` notes about each connection, and what is read from the first bytes |
| `src/reqtime_store.c` | the buffer, the days and the limits |

Every step is a direct call; nothing is wrapped around the listener, the files or the loop. The clock and the files are
`lib/io/posix_clock` and `lib/io/posix_fs`, whose system tables a test replaces. A clock call costs one `clock_gettime`; there are some ten in a request.

`tools/measure/times` turns a day's file into CSV.
