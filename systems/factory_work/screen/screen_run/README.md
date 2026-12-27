# screen.run

A module of the `screen` subsystem of the `factory` system (#294, #302). It handles `ui.action` (the stream driver's input) and
decodes the A2UI action line with `lib/fmt/a2uiwire`. An action on surface `run` named `stop`, `publish`, `discard`,
`retry` or `issues` becomes `run.asked {verb, source 1}` with `call_seq` 0 and `wall_limit_ms` 0 (the default). Every other line is ignored. The name decides; the source component is not looked at, because a row of a list has a
generated id.

`start` becomes `run.start.asked`. Only it carries an issue: the member `issue` of the action's context, a string or a number of 1 to 8 digits, spaces around
it allowed. Anything else goes out as issue 0, and `run.order` answers that it is a bad issue.

Its members `minutes` and `steps` are the limits, a string or a number of 1 to 4 digits. A missing or empty one is not given,
and `run.order` takes the default. Anything else that is not such a number goes out as a given 0, which `run.order` refuses.

`stop`, `publish`, `discard` and `retry` carry the run they were drawn for: the member `run`, a string or a number of 1 to 19
digits, becomes `run_id`. A press without one goes out as run 0, and `run.order` refuses it; it never falls back to the newest run.

`again` with `{"run", "patch", "note"}` becomes `run.again.asked` with source 1 and `call_seq` 0: the run, the 32 bytes of the hash, and the note as
the record's tail. Without a run, 64 hex digits and a note of 1 to `RUN_NOTE_MAX` bytes that is not all spaces nothing goes out; `run.order` looks at the rest. The note is in this record
only, and in the line of `ui.action` it came with.

`patch` with `{"run", "part", "what"}` (`what` 3 the agent's words, 5 the note a follow-up was started with, else the patch), `disks` and `log` change only what the screen shows: they become `run.show.asked`, with the part counted from 0.
`foryou.open` and `news.open` with `{"row"}` open the patch of that run, `agents.open` its log; without a number in `row` nothing is asked.

The emitted kinds are external entries of `factory.run`, so the press crosses into the `run` subsystem once. No state, no
selector. Scratch: `screen_run_scratch` (the decoder's room and one decoded event). `src/screen_run_glue.c` holds the tables and
the emit; `src/screen_run.c` the decode and the handler.
