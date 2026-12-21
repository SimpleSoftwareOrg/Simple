# factory.system

The system declaration of `factory`, system 1 of the `factory` application. It declares one subsystem `task`
with three instances (`call.unwrap_1`, `declare.rows`, `task.ask`) and foreign catalog `factory.foreign`.
It has input `clock.tick` and outlet `clock.wake`, which `declare.rows` needs (`lib/mod/declare/README.md`),
and no stored task state in part one.
