# fleet.work catalog

The catalog of the `work` subsystem of the `fleet` system (system number 1, scope 1, kinds from 4096). It has no entries of
its own: it lists those of `lib/mod/nodework/catalog` and so gives them their numbers. What the entries mean stands there.

| Kind | Constant | Entry |
|---|---|---|
| 4096 | `WORK_REPORT` | `nodework.report` |
| 4097 | `WORK_WANT` | `nodework.want` |
| 4098 | `WORK_REFUSED` | `nodework.refused` |
| 4099 | `WORK_BEAT` | `nodework.beat` |
| 4100 | `WORK_JOB_WANTED` | `nodework.job_wanted` |
| 4101 | `WORK_NODE_CHANGED` | `nodework.node_changed` |
| 4102 | `WORK_LOOK` | `nodework.look` |
| 4103 | `WORK_PLACED` | `nodework.placed` |
| 4104 | `WORK_ENDED` | `nodework.ended` |
| 4105 | `WORK_NOT_STARTED` | `nodework.not_started` |
| 4106 | `WORK_JOB_DROPPED` | `nodework.job_dropped` |

These numbers stand in every event file of a head. A new entry goes to the end; no line here ever moves or goes away.

`work.lock` is the output of `python3 -I -B tools/evlock.py write systems/fleet/work/catalog`. `tests/work_lock_test.c` checks the
layout, the lock and every number above.
