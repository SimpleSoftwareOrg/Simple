# run.screen

A module of the `run` subsystem of the `factory` system (#294). It is pure: no I/O, no allocation. It keeps
the run screen's state, selector `run.screen` (49,400 bytes): the screen's run, its phase (idle, starting, running,
ended), how it ended, whether a stop was asked, and the last 48 lines of its stderr with their line numbers.

| Handles | Emits | When |
|---|---|---|
| `run.screen.pressed` (button 1, Start) | `run.brief.wanted {run_id = the press's seq, task 0, wall 1 h, issue 576}` | no run is starting or running |
| `run.screen.pressed` (button 2, Stop) | `run.container.stop {run_id}` | the run is live, its brief is ready and no stop was asked |
| `proc.output_stored` | `clock.wake {1, 0}` | a stderr chunk of the screen's run was stored |
| `clock.tick` | `run.output.wanted` (at most 48 lines from the next unseen one, or the last 48), `clock.wake` 1 s after the tick | `run.output` knows more stderr lines than the screen holds |
| `rt.started` | `clock.wake` | output is still behind |

Folds: the press (same rule as the handler), `proc.started`, the ends (`proc.exited`, `proc.killed`,
`proc.timed_out`, `proc.unknown`, `proc.start_refused`, `run.refused`, `run.lost`, `run.brief.failed`,
`run.clone.failed`; only for the screen's run while it is live), `run.brief.ready` (from then on a Stop counts),
`run.output.window` (only the screen's run, stderr), and the clock records. Reads: `run.screen` and `run.output`.

Asking only on ticks makes the screen ask at most once a second; so a client gets at most one batch of new lines a
second. A window that starts after the held lines (more than 48 new lines, or lines the output index evicted)
restarts the held lines there. An empty window that is not `whole` is skipped. A line that a later chunk continues
is shown up to the end of its first chunk only.

A Start first asks `run.brief` for the brief (#300); `run.brief` asks `run.clone` for the run's own clone (#301), and
that asks for the container, so the screen shows `starting` until the container runs. A failed brief or clone ends the
run as `refused`, or as `killed` when it was stopped while cloning. The issue is fixed (`RUN_SCREEN_ISSUE`) until the
screen has an issue field (#302). The image's entry writes the harness's events to stdout, which `run.agent` reads, and
one readable line for each to stderr, which this screen shows.

## The look and the appender (`run_screen_look.h`)

`run_screen_render` draws surface `run` (basic catalog) from a `run.screen` state, or the idle screen from none:
a title, `Status: ${/status}`, a Start button (busy while `/starting`, checked by "not `/active`": "Already
running"), a Stop button (busy while `/stopping`, checked by `/active`: "Not running"), and a `LogView` of the JUI
log catalog (`io.github.simplesoftwareorg.jui.log.v1`, label "Output", at most 40 lines shown). The data model has
four top-level keys: `/active`, `/starting`, `/stopping` and `/status` (`idle`, `starting`, `running`, `stopping`,
`exit code N`, `killed`, `timed out`, `unknown` or `refused`). The components never change.

The log is not in the data model. `run_screen_append` writes one `juiAppendLog` message with the held lines a
client has not seen, from a per-client cursor: at most 60,000 bytes, and never more than the room the caller gives.
A cursor of another run that already showed lines gets `"clear": true` first. A cursor the caller forgets (a fresh
surface, a reset client) gets the held tail again. Lines are escaped by `lib/fmt/jw`.
