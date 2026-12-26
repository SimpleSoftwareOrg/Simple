# tools/measure/apart

`measure_apart_bound(application)` gives the first entry of the `measure` catalog that an application binds, or NULL. It looks at the
catalogs, inputs, outlets, handlers, emits, folds, slots, shared modules and routes, the retired ones too.

`tests/measure_apart_test.c` asks it for every application that `tools/evscopes.toml` declares (rule R1 of `docs/measurements.md`). An
application that is added there gets a line in this test; `tools/evborders.py` reports `application-not-apart` when it is missing
and the folder of the application exists.
