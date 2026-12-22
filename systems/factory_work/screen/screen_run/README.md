# screen.run

A module of the `screen` subsystem of the `factory` system (#294, #302). It handles `ui.action` (the stream driver's input) and
decodes the A2UI action line with `lib/fmt/a2uiwire`. An action on surface `run` named `start`, `stop`, `publish`, `discard`,
`retry` or `issues` becomes `run.asked {verb, source 1}` with `call_seq` 0, `run_id` 0 (the newest run) and `wall_limit_ms` 0
(the default). Every other line is ignored. The name decides; the source component is not looked at, because a row of a list has a
generated id.

Only `start` carries an issue: the member `issue` of the action's context, a string or a number of 1 to 8 digits, spaces around
it allowed. Anything else goes out as issue 0, and `run.order` answers that it is a bad issue.

The emitted kind is an external entry of `factory.run`, so the press crosses into the `run` subsystem once. No state, no
selector. Scratch: `screen_run_scratch` (the decoder's room and one decoded event). `src/screen_run_glue.c` holds the tables and
the emit; `src/screen_run.c` the decode and the handler.
