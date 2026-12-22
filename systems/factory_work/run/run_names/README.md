# factory_work/run/run_names: names the run modules share

A helper library of the `run` subsystem (ruling BU1): no state, no glue, no `ev_module`. Only modules of `run` and
tests depend on it.

| Name | Value | Used for |
|---|---|---|
| `run_names_docker` | `docker` | the program of a container run (`run.container`) |
| `run_names_docker_kill` | `docker-kill` | the program of a stop helper (`run.container`, #291) |
| `run_names_work_dir` | `runs` | a run's work tree is `runs/<run_id>` under the driver's work root (#301) |
| `run_names_decimal(value, out)` | the decimal digits of `value`, at most 20, no NUL | run ids in work trees and arguments |

`RUN_STAGE_*` are the steps of a run's life in which it can fail: `run.ledger` keeps one with the reason, `../run_words` says it in words.

The app's process-driver rows carry the same program names (`apps/factory/container`); a test of the app checks that
they agree.
