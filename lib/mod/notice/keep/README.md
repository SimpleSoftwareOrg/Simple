# lib/mod/notice/keep: `notice.keep`

The module that keeps the list of notices. One cause (kind and subject) is one entry, however often it is raised. It alone sends
`notice.kept`, and it alone writes the entries of `notice.book` (`lib/mod/notice/catalog/notice_book.h`). It does not answer, send, wake at a time
or read for a screen.

| Part | Content |
|---|---|
| module name | `notice.keep`; descriptor `keep_module` (`notice_keep.h`) |
| handles | `notice.raise` (slot 0), `notice.over` (slot 1) |
| emits | `notice.kept` (slot 2), `notice.closed` (slot 3), `notice.refused` (slot 4) |
| folds | `notice.book`: `kept`, `closed`, `answered` (slot 5), `handed` (slot 6), `later` (slot 7). `notice.heard`: `raise`, `over`, `kept`, `closed`, `refused`, `rt.step_refused` |
| selectors | `notice.book` (1,335,304 bytes), `notice.kinds` (constant, `notice_keep_table`), `notice.heard` (460,832 bytes, only for this module) |
| scratch | one `notice_book` |
| instance | one; its `initial` object (`keep_state`, 1.8 MB, all zero but the table) gives the table of kinds and the kind of the entry "list full" |

## A raise

Checked in this order, the first fault is the reason of `notice.refused`: the kind stands in the table, the fields agree
(`notice_raise_holds`), the texts fit and are UTF-8 (a sealed text is not read), silence may take the proposal (`noticerule`), there is room.

| The cause | What is stored |
|---|---|
| new | `kept`, a new number, change 1 |
| open | `kept`, the same number, the next change; nothing when only the source differs |
| closed at most 600 s ago | `kept`, the same number, the next change; the steps begin again |
| closed earlier | `kept`, a new number |

After change 65,535 the entry closes as old and goes on under a new number with its old begin.

## What comes late or twice

`notice.heard` holds for the last 1,024 causes the newest source number of a raise and of an over, for each source system.

- An over that is older than the last raise of its system does nothing. The same number closes: it came after the raise.
- A raise that is older than the last raise or over of its system does nothing.
- A raise that comes twice does not open a closed entry again, unless its first try was refused.
- An over that comes twice does not close what was raised after the first.
- An over whose cause was never raised does nothing and is not remembered: a raise that comes after it opens an entry.

A cause whose entry is open is never forgotten; of the others the one heard longest ago goes first. Whether a try was refused is kept for each
source system, and only its last number counts.

## Several requests in one step, and routes

Several raises and overs of one step are handled before the first `kept` is folded. So `notice.heard` also holds the requests of the step that
wait for their result, at most 128, and the handler decides them again on a copy of the book. A raise that finds 128 waiting is refused as full;
an over is still handled. A `kept` or a `refused` takes its request and all earlier ones off, a `closed` those before its cause.

A raise or an over may also come by a route from another system; the other events come from the modules beside this one. The head of a routed
record holds the number of its source as `cause` (`ev_source_seq`), and nothing in it says that it was routed. A request begins a new step, and
nothing waits, when its `cause` is 0, not below its own number, below the step the last request was in, or not above the last request while the
time differs. Any other routed request looks like one of the last step. Then requests that changed nothing are decided again on the same book at
the same time, which changes nothing again.

One limit stays. A routed record carries the time of its source, so all records of one step of the source have the same time. When 128 routed
requests of equal time, one after the other, change nothing, all of them can wait at once, and the next such raise is refused as full
(`notice.refused`). It can come again. For numbers of the source that rise by one this happens when the first one lies

- above the number of the last request before them or, when that request has the same time, not below its step, and
- at least 128 below its own number here (1,280 when they rise by ten). How much more does not matter: 3,000 is the same as 128.

A `kept` or a `refused` between them takes the earlier ones off, and so does another time.

## Room

Counted are open entries, without "list full" and without news that did not change for 7 days. An entry that comes back needs room too. An
open one that changes needs none, except news that did not change for 7 days: they are not counted, so they need room to go on.

| Who | Enters while fewer than |
|---|---|
| any entry | 1,008 are open |
| an entry that needs an answer, or whose level is *now* | 1,023 are open |
| the entry "list full", written by this module | the last place is its own |

A closed entry goes after 48 hours, or earlier when its place is needed, the oldest first. Then news that did not change for 7 days close as old
and go. Nothing else goes. "List full" closes when 992 or fewer are open. A raise of its kind from outside is refused as an unknown kind, an
over does nothing.

## The same bytes from the log

A fold uses the event, its time and its own state, never the table. A step without a time counts as the newest time in the book. A closed entry
that is older than 48 hours goes with the next `kept`, not by a clock: who reads the book must look at `closed_s`. `later` counts for at most
7 days, not past `until_s`, and for 8 people an entry; other ones change nothing.

## Tests

`tests/notice_keep_bench.h` refolds the log after every step, or once at the end of a long test, and compares. `notice_keep_model_test`
compares random raises and overs, also routed ones, with a simple model, `notice_keep_route_test` gives them numbers of a source,
`notice_keep_wiring_test` plans the module and a reader of `notice.book` in one subsystem, `notice_keep_fuzz` is the fuzz target.
