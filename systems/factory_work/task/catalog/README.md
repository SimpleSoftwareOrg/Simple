# factory.task catalog

The subsystem catalog of the `task` subsystem of the `factory` system (system 1, scope 1, kinds from 4096).
It has no entries of its own; it lists only the eight generic library entries required to receive calls, declare tools,
answer caller lookups, and schedule declarations: `call.asked`, `call.reply`, `declare.row`, `caller.ask`,
`caller.known`, `caller.refused`, `clock.tick`, and `clock.wake`. The `clock.tick` and `clock.wake` pair is
required by `declare.rows` (`lib/mod/declare/README.md`).

On merge, the catalog name `factory.task` (scope 1) and the order of these eight entries become permanent.

`task.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/task/catalog
```
