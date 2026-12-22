# factory.screen catalog

The subsystem catalog of the `screen` subsystem of the `factory` system (system 1, scope 2, kinds from 8192), #280.
It lists the three `ui` library entries of the stream endpoint (`ui.opened`, `ui.action`, `ui.closed`,
`lib/mod/ui/catalog`), then its own entry:

- `screen.pressed` (kind 3, 16 bytes, internal): `conn` (the `ui` connection), `button` (1, the skeleton's Add
  button), seven reserved bytes. `screen.press` emits it for each Add action and folds it into `screen.count`.

On merge, the catalog name `factory.screen` (scope 2) and the order of these four entries become permanent.

`screen.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/screen/catalog
```
