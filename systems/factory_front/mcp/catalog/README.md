# factory_front.mcp catalog

The subsystem catalog of the `mcp` subsystem of the `factory_front` system (system 2, scope 1, kinds from 4096).
It has no entries of its own; it lists only the ten generic library catalogs whose modules Front's `mcp` subsystem
instantiates, matching `demo_front.mcp`.

On merge, the catalog name `factory_front.mcp` (scope 1) and the order of its present entries become permanent.

`mcp.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_front/mcp/catalog
```
