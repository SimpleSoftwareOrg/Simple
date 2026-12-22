# run.screen

The run screen's module of the `run` subsystem of the `factory` system (#294, #302, #309). It is pure: no I/O, no allocation. It
decides nothing: a press becomes `run.asked` in `screen.run`, and `run.order` answers it. What a run is doing is in
`run.ledger`; this module keeps only what the ledger has not: selector `run.screen` (51,456 bytes) with the screen's run, the last
48 lines of its stderr, the rows of its patch (whole lines, at most 2,048 bytes), the last refused press and the time of the last
tick.

| Handles | Emits | When |
|---|---|---|
| `run.answered` | `clock.wake` | a start or a retry was taken |
| `proc.output_stored` | `clock.wake {1, 0}` | a stderr chunk of the screen's run was stored |
| `clock.tick` | `run.output.wanted` (at most 48 lines from the next unseen one, or the last 48), `clock.wake` 1 s after the tick | `run.output` knows more stderr lines than the screen holds |
| `clock.tick` | `clock.wake` 10 s after the tick | nothing new, and the agent of a live run has not ended: the seconds move |
| `rt.started` | `clock.wake` | one of the two above |

Folds: `run.answered` (a taken start or retry begins the run and clears the log; a taken stop marks it as stopping; an answer to
the screen, `source` 1, is kept when it is a refusal and cleared when it is not; answers to tools are not shown),
`run.patch.ready` (the rows), `run.output.window` (only the screen's run, stderr), and the clock records. Reads: `run.screen`,
`run.output` and `run.ledger`.

**Only stream 2, stderr, is ever shown.** The agent's stdout can hold the model key. As a second guard the appender puts stars over
whatever `run_tools_step` calls hidden, judged on the whole line before it is cut into pieces: the screen and `factory_log` hide the same words.

Asking only on ticks makes the screen ask at most once a second. A window that starts after the held lines (more than 48 new
lines, or lines the output index evicted) restarts the held lines there. An empty window that is not `whole` is skipped. A line
that a later chunk continues is shown up to the end of its first chunk only.

## The look (`run_screen_look.h`)

`run_screen_render` draws surface `run` (basic catalog) from a `run_screen_sight`: the states of `run.screen`, `run.ledger` and
`run.issues`, each of which may be NULL. The run on screen is the newest of the ledger, which is also the one the buttons mean.
`RUN_SCREEN_COMPS`, `_PROPS`, `_DATA` and `_TEXT` are the room a surface needs.

The page is a card, for a margin at the window's edge; the current run is a card of its own inside it. All components are always
sent; what the page, the run's card and its body hold (`src/run_screen_page.c`) follows the run, so a text with nothing to say takes
no room: no card before the first run, no issue list while a run is going, no file list without files. The free height goes to the
issue list and the run's card, one part to two. The colour of the state and which button is the main one follow the run as well.

| Part | Data |
|---|---|
| Issue number, Start, Reload issues | `/issue` (the client's), `/active`, `/asking` |
| Issue list, a Start button per row | `/listing` (how many, or why not), `/issues` (`{"n", "t"}`) |
| The run: its state as a coloured heading, its time, issue and tokens | `/phase`, `/time`, `/facts` |
| Why a button is off, the last refused press | `/why`, `/answer` |
| Stop, Publish, Discard, Retry | `/can/stop`, `/can/publish`, `/can/discard`, `/can/retry`, `/stopping` |
| Earlier runs: the last 5 before the one in the card, newest first, a line and its buttons | `/earlier`: `{"t", "publish", "discard", "retry"}`, each of the last three an array with the run or empty |
| Log | a `LogView` of the JUI log catalog, at most 40 lines shown |
| Result | `/result` (with whether there is a report), `/pull` (with its address: JUI opens no links), `/files` (8 rows, then how many more) |

Actions: `start {"issue"}`, `stop`, `publish`, `discard` and `retry` with `{"run"}`, `issues`. `/run` is the id of the run the card
shows, as text; a button sends it back, so a press never hits a run that started after the drawing. All texts are in `src/run_screen_words.c` and
`src/run_screen_reasons.c`, with a sentence for every reason and verdict.
A run that ended without a usable patch is never "Ready": its heading says how it ended (`run_ledger_ending`), and `/why` what
Retry and Discard do. An issue's title comes from outside: it is data, never a
template. Bytes of a file name outside printable ASCII are shown as `?`.

**Earlier runs.** A row has only the buttons that make sense for its run (`run_ledger_can`; no Retry while a run is live). JUI has no
property that hides a component, so each button comes from a template over an array of one run or none. A run that failed, or
whose patch was refused, says why in the words of `run.tools`. The list is beside the issue list, so the log loses no height. Files and log are those of the run in the card only.

**Room on the page.** JUI keeps the text of one frame in 8 KiB, most of it twice (drawn and announced), and builds every row of a
list, in view or not. Text that finds no room is left out, level by level from the top of the tree, so labels inside list rows and
buttons go first. Therefore:

- at most 20 issues are listed, and their titles share 1,000 bytes; beside earlier runs 12 issues and 600 bytes (a cut title ends in
  "..."); any other issue is started by its
  number, and `/listing` says so;
- the issue list is empty while a run is going: no run can be started then, and `/listing` says so;
- 8 files are listed, with the last 48 bytes of a path;
- the log sits three columns deep, so it is the last to get room: in a very large window full of text, log lines go missing, never
  a button's label.

## The appender

The log is not in the data model. `run_screen_append` writes one `juiAppendLog` message with the held lines a client has not
seen, from a per-client cursor: at most 60,000 bytes, and never more than the room the caller gives. A cursor of another run that
already showed lines gets `"clear": true` first. A cursor the caller forgets (a fresh surface, a reset client) gets the held tail
again. A line longer than 100 bytes goes out as several lines, cut between
letters, because a `LogView` does not wrap. Lines are escaped by `lib/fmt/jw`.
