# apps/factory/discard_rows

The four process-driver rows with which the factory removes what a finished run left on disk (part of #309). Pure: no I/O,
no allocation. The module `run.discard` asks for them by name, with the run id.

| Row | Arguments |
|---|---|
| `rm-run` | `-rf --one-file-system -- <work>/runs/<run id>` |
| `rm-cache` | `-rf --one-file-system -- <work>/cache/<run id>` |
| `rm-brief` | `-rf --one-file-system -- <work>/briefs/<run id>` |
| `rm-publish` | `-rf --one-file-system -- <work>/publish/<run id>` |

- `discard_rows_build(spec, rows)`: `spec {remove, work}`; `remove` is `/usr/bin/rm` in the factory. Both paths pass
  `clone_rows_path_ok`, else false and a cleared struct. `rows` holds the texts its rows point at, so it must stay where
  it is.
- A request chooses the run id and nothing else: the slot takes a decimal number.
- A link inside a run's directory is removed as a link; what it points to stays (`tests/discard_real_test.c`).
