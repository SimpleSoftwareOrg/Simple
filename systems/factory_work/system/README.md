# factory.system

The system declaration of `factory`, system 1 of the `factory` application. It declares two subsystems:

- `task` (catalog `factory.task`, scope 1) with four instances (`call.unwrap_1`, `declare.rows`, `task.ask`,
  `task.keep`); the tasks are the `task.book` selector of `task.keep` (#279);
- `screen` (catalog `factory.screen`, scope 2) with one instance, `screen.press`; the skeleton screen's count is
  its `screen.count` selector (#280).

Its foreign catalog is `factory.foreign`. Its inputs are `clock.tick`, which `declare.rows` needs
(`lib/mod/declare/README.md`), and the three `ui` events that the root's stream driver pushes. Its outlet is
`clock.wake`. The inbox holds 131,072 bytes, room for the longest `ui.action` line.
