# factory.task catalog

The subsystem catalog of the `task` subsystem of the `factory` system (system 1, scope 1, kinds from 4096).
It lists the eight generic library entries required to receive calls, declare tools, answer caller lookups, and
schedule declarations: `call.asked`, `call.reply`, `declare.row`, `caller.ask`, `caller.known`, `caller.refused`,
`clock.tick`, and `clock.wake`. The `clock.tick` and `clock.wake` pair is required by `declare.rows`
(`lib/mod/declare/README.md`).

After them come its own three entries, laid out exactly as `docs/factory-events.md` defines them (#279):
`task.asked` (kind 8, 72 bytes and a text tail of up to 520 bytes), `task.created` (kind 9, 88 bytes and the same
tail) and `task.refused` (kind 10, 56 bytes). `task.changed` is not defined yet.

On merge, the catalog name `factory.task` (scope 1) and the order of these eleven entries become permanent.

`task.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/task/catalog
```
