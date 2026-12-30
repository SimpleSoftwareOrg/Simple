# factory.system

The system declaration of `factory`, system 1 of the `factory` application. It declares four subsystems:

- `task` (catalog `factory.task`, scope 1) with four instances (`call.unwrap_1`, `declare.rows`, `task.ask`,
  `task.keep`); the tasks are the `task.book` selector of `task.keep` (#279);
- `screen` (catalog `factory.screen`, scope 2) with two instances: `screen.press`, whose `screen.count` selector
  is the skeleton screen's count (#280), and `screen.run`, which turns presses on the run screen into
  `run.screen.pressed` (#294);
- `run` (catalog `factory.run`, scope 3) with twenty instances, the most a subsystem can hold: `run.keep` (the run table, #290), `run.container`
  (#292), `run.output` (#293), `run.clone` (each run's own clone, #301), `run.brief` (each run's brief, #300),
  `run.agent` (the agent's stream as events, #299), `run.screen` (the run screen's state, #294), `run.ledger` (one row
  per run, #303), `run.issues` (the open issues of the factory's label, #302), `run.order` (the only module that
  answers `run.asked`, #302), `run.result` (the patch and the report, scanned for the model key and checked, #305, #306),
  `run.publish` (the branch and the pull request, #307), `run.discard` (removes a run's directories, #309), `run.pull` (the pull request's checks, #308), `run.disk` (the disk watcher, #772) and,
  for the nine run tools of MCP, a second `call.unwrap_1`, a second `declare.rows` and `run.tools` (#302), and `run.guard` (the protected files of a patch);
- `projects` (catalog `factory.projects`, scope 4) with two instances: `projects.keep`, the book of projects, and `projects.hold`, which answers the
  tools that hold and open a project.

One instance belongs to the whole system: `factory.projects`, the same book, for the modules of `run`.

Its foreign catalog is `factory.foreign`. Its inputs are `clock.tick` (scopes 1 and 3), the three `ui` events that
the root's stream driver pushes, `ui.viewer` (nothing pushes it yet), the process driver's answers (`proc.started`, `proc.output_stored`,
`proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`, `proc.start_refused`), the blob driver's
`io.blob_stored`, `run.limit`, `run.disk.watch`, `project.set` and `project.held`. Its outlets are `clock.wake` (scopes 1 and 3), `proc.start_wanted`, `proc.kill_wanted`,
`io.blob_part` and `io.blob_close`. The inbox holds 131,072 bytes, room for the longest `ui.action` line.
