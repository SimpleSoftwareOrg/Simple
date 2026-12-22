# screen.run

A module of the `screen` subsystem of the `factory` system (#294). It handles `ui.action` (the stream driver's
input) and decodes the A2UI action line with `lib/fmt/a2uiwire`. An action named `start` from component
`run_start` on surface `run` becomes `run.screen.pressed {conn, button 1}`; `stop` from `run_stop` becomes button
2. Every other line is ignored. The emitted kind is an external entry of `factory.run`, so the press crosses into
the `run` subsystem once, where `run.screen` decides what it means.

No state, no selector. Scratch: `screen_run_scratch` (the decoder's room and one decoded event), the same size as
`screen.press`'s. `src/screen_run_glue.c` holds the tables and the emit; `src/screen_run.c` the decode and the
handler.
