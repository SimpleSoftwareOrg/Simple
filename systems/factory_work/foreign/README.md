# factory.foreign catalog

The foreign catalog of the `factory` system (scope 15). It has no entries of its own; it lists only the two generic
library entries routed from `factory_front` into `factory`: `call.request_1` and `endpoints.verdict`.

On merge, the catalog name `factory.foreign` (scope 15) and the order of these two entries become permanent.

`factory_foreign.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/foreign
```
