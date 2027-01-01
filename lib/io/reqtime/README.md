# lib/io/reqtime: how long each request took

One row for every request that a program answers, and one for every turn of the program that is awake for more than 100 ms. The rows go to
files of their own beside the event file. They are no events and no state: no replay reads them, and losing them loses nothing
([docs/measurements.md](../../../docs/measurements.md)).

## What a row holds

112 bytes, layout 1, `row/timerow.h`. A row that was torn by a power cut is found by its mark and its CRC-32C.

| Field | What it says |
|---|---|
| `began_us` | UTC in microseconds: the first byte of the request came, or the turn began. The clock has steps of a millisecond. No two requests of a running program have the same number: one that is not later than the last one gets the next. So after the clock was set back the numbers go on one by one from the last, and the times of requests stand still until the clock is there again or the program starts anew; only a new program can give a number again |
| `kind` | `call`, `page`, `press`, `picture`, `measurement` (what a page tells or asks by itself: `/receipt`, `/pic-ok`, the mark `/look?mark`, a look `/look?again=1&` that an open page repeats), `file`, `media`, `hook`, `keys`, `turn` |
| `name` | the action (`family.action`), the method, or the page; of a turn the part that took longest |
| `status`, `ended`, `failed` | the HTTP status; `whole`, `cut`, `unanswered` or `unknown`; 1 when a tool said that it failed, however the answer was cut into sends, and the caller is not to blame (below) |
| `whole_us` | last byte of the request in to last byte of the answer out = `wait` + `own` + `sync` + `outside` + `still` + `send` + `reader` |
| `wait_us` | from then until the run that answers it began |
| `own_us` | work of the program itself, for this request or for others in the same time |
| `sync_us`, `syncs` | the file system making writes last |
| `outside_us`, `calls` | exchanges with other servers |
| `still_us` | the program slept before it began to answer |
| `send_us` | **we were slow**: from the first byte of the answer to the last while the program was awake, for this request or for others |
| `reader_us` | **the caller was slow**: the program slept between the first byte of the answer and the last, because the caller took no more |
| `longest_us` | of a request: the longest it can have lain unseen before the program accepted it; of a turn: its longest part |
| `bytes_in`, `bytes_out` | taken and sent; of a turn: written to files |
| `lost` | rows that this program lost since it started |

**A tap** is the second kind of row: also 112 bytes, with the same mark and check, layout 2 (`row/timetap.h`). A page that a person used tells it
afterwards; the program only writes it down. It holds the numbers of the one or two requests that the tap caused (their `began_us`) and the times
on the device from the tap to the first picture, to each request, to its answer and to the picture with the answer, and since January 2027 six times (`links_ms`, 0 in older rows) that say where it waited before its request. `told_us` is when the program
took it. What reads only layout 1 passes it over, and the sums below count it apart from the requests.

**A life** is another kind of row: also 112 bytes, with the same mark and check, layout 3 (`row/timelife.h`). `start`: the program began to
serve, `whole_us` after it opened its folder. `stop`: it ended in order. `switch`: another application began to serve in the running program.
`version`: the digits of the program are known now; a `start` has none, because they are read after it. `size`: once an hour, in the first turn of
the hour, so a program that never starts again still tells how the event file grows. Each
holds the size of the event file and the first 12 digits of the sha256 of the program and of the application (the same in a program without a file
for the application; empty when it cannot be read). Offline is from a stop to the next start. Without a stop the program was killed; then it is
not known, and at most the time from the last row to the start. A switch is never offline. What reads only layout 1 passes these rows over.

**Nothing about a person.** No arguments, no address, no token, no number of a caller, no text that anybody typed. A name is written only
when the program itself declared it; what a caller made up becomes `other` or `tools/call`. A name with a byte outside `a-z 0-9 . _ / -` is
`other`.

## The files

`times-YYYY-MM-DD.rows`, by UTC day, rows one after the other. A program only ever appends, without a lock, so two programs, one after the
other, write to the same file. There is no `fsync`: a power cut loses the last rows.

- At most 32 MiB for a day, about 300,000 rows, then the rest of the day is only counted in `lost`. Taps, which a page tells and nobody can check, have at
  most an eighth of it, also over a restart: they are counted where the files are read back, and what does not fit is counted in `lost`.
- At most 60 days and 128 MiB for the folder. The oldest day goes first, up to 16 at one look. The program looks at the folder on a new day
  and after 64 writes, so 60 files are also the limit of what a look costs.
- Only a regular file with exactly such a name, of a day that exists, is ours. Everything else, also `times-2026-11-01.csv` or a folder, is
  counted in nothing, never touched and stops nothing.
- 256 rows are held in memory and written every 10 s, or when half are used. Rows that cannot be written are lost and leave one line in
  the journal, which says why; the program goes on.
- 10,000 requests are 1.1 MB, 100,000 are 11 MB.

## The sums

`sums/` keeps the last 8 days in memory: for each day up to 320 names with count, failures, worst, the time in each class and 32 classes of
length (two for each doubling, from 256 µs to 8.4 s), and for each of 48 hours the waits outside, the long turns, the requests and the failures. The hours and the
last 50 requests hold only what people and Claude ask for (`timesums_is_asked`), not the files of the page and not the question of an open page every ten
seconds whether something changed: 50 of those would push every slow request out within minutes. A failure is a
tool that failed, a status of 500 or more, and an answer that was cut or never came. A tool answers with 200 also when the program is to blame: a call that was
not finished in time, a list that is full, data that cannot be read. So every answer with `isError` counts. Only those whose words begin as in `CALLERS` of `src/reqtime_read.c` do not count: wrong arguments, not found, expired sign-in, and plain missing rights
(refusals that can come from a wrong proxy or server setting, such as missing or unusable sign-in email or a service token refusal, still count as ours). That is how a tool refuses, and Claude tries again. Words that are not in the list count, so
some refusals for wrong arguments in other words count too: a ring too many is better than a fault that nobody hears of. What fails inside a page or a press
that is answered in words is not seen here. A look of a page (`page`, `measurement`) without a whole answer is
`left`: somebody tapped on or went away. But the page itself gives up after 20 s (`READ_MS` in `apps/club/clubd/page/club.js`), and nobody chose that. So a
look that waited 18 s or longer (`TIMESUMS_GIVEN_UP_US`, two less for the way) is a failure, also when its answer still went out whole. Its wait is
`whole` + `longest` - `reader`: the time in which the program did not look belongs to it, a caller who takes no bytes does not. `longest` is the most it
can have been, so the first looks after a stall of that length count as failures even if they came at its end.
`sums.life` says since when the program serves and how long it was offline before.

**What people waited for** (`taps` of a day, `src/timesums_taps.c`): the taps told that day, how many failed, how many nobody waited for (`left`), how
many took over a second, whatever their end (`slow`; who did not see the picture waited at least so long), and for the drawn ones the same classes as
the requests (`timesums_taps_most`). `server_us` is the server's own part of `known_us`, the time from the tap to the picture: the requests of the tap
without what their reader took. For it each of the last two days holds the numbers of its last 1,024 pages and presses. A drawn tap whose number is
not among them, whose request has no answer or began on another day (UTC), or whose parts do not fit into each other counts in `unknown` and in
neither of the two sums; a drawn tap without a time is in `unknown` and in no class. So the taps of a day follow from the file of that day alone and
are the same after a restart. Only a clock that was two days ahead and went back can change `unknown`: the later day has taken the place of the
numbers. Nothing about a person is in them.

**The files are the only source.** After each write, and after a start for the last 8 days, `reqtime_catch_up` reads on where it stopped, at most
256 rows in a turn. So a row counts once, whoever wrote it, also when one application takes over from another, and no sums are handed over. The
sums are up to 10 s behind. A row that was lost is in no sum. A day whose file is there and cannot be read
leaves the sums not known (`reqtime_sums_known`) and is named by `reqtime_days_unread`, a bit for each of the 8 days; every pass tries it again. Reading
costs about 2,900 instructions a row with 100 names. The waits of an hour are those of the turns over 100 ms, so a wait is not counted for each request that it held up.

## Parts

| File | What it holds |
|---|---|
| `src/reqtime_book.c` | the clock, the turns, and which of four classes the time belongs to |
| `src/reqtime_line.c`, `src/reqtime_read.c` | what `lib/io/posix_listen` notes about each connection, its number, and what is read from the first bytes |
| `src/reqtime_store.c` | the buffer, the days and the limits |
| `src/reqtime_follow.c` | reads the files back into the sums |

Every step is a direct call; nothing is wrapped around the listener, the files or the loop. The clock and the files are
`lib/io/posix_clock` and `lib/io/posix_fs`, whose system tables a test replaces. A clock call costs one `clock_gettime`; there are some ten in a request.

`tools/measure/times` turns a day's file into CSV.
