# run.container

The second module of the `run` subsystem of the `factory` system (#292). It is pure: no I/O, no allocation, no state
of its own. It reads `run.table`, the selector of `run.keep`, and emits records that stay on the subsystem bus.

| Handles | Emits | When |
|---|---|---|
| `run.container.wanted {run_id, task_id, wall_limit_ms}` | `run.wanted` for the program `docker`, cwd `runs/<run_id>`, no arguments, both output streams, no CPU or memory limit | always; `run.keep` then starts it, or refuses it (a known id, or four live runs) |
| `run.container.stop {run_id}` | `proc.kill_wanted {starts, run_id, grace 5,000 ms, reason 1}`, then `run.wanted` for the program `docker-kill` with the one argument `<run_id>`: its own run id is `run_keep_helper_id(run_id)` (bit 63 set), its task the run's, its wall limit 30,000 ms | the run is requested or started and not already being killed |

Any other stop emits nothing: an unknown run, an ended run, or a run already being killed by a stop or by its
deadline.

## What a stop does

The kill request makes the process driver send SIGTERM to the `docker` client, which passes it on to the
container, where `--init` hands it to the command. `docker kill --signal=KILL <prefix>-<run_id>`, the second
child, ends the container even when the command ignores SIGTERM. The client then exits and the driver answers the
run with `proc.killed`, so `run.keep` shows it killed. The container itself is removed by `--rm`.

The helper is a stop helper of `run.keep`: it has its own room of four live helpers on top of the ten ordinary
runs, so a stop starts it even when ten runs are live. Only a fifth helper at once is refused (`run.refused` reason
1); the kill still goes, so then only the client's SIGTERM reaches the container. The app's process driver is sized
for fourteen children (`FACTORY_RUN_LIMIT`).

## At a restart

A helper is sent only for an open run whose id has no step bits: an agent container, named `<prefix>-<run_id>`. A clone,
harvest, scan, publish, discard, pull or issue step is never the target; its name would not be a container's name. At most
four helpers are sent, one for each stop-helper place.

## Programs and work trees

The program names and the work directory come from the helper `systems/factory_work/run/run_names`
(`run_names_docker`, `run_names_docker_kill`, `run_names_work_dir`). The app's process-driver rows of the same names
are built in `apps/factory/container`; a test of the app checks that the names agree. A run's work tree is
`runs/<run_id>` under the driver's work root: the driver refuses a run whose tree is missing (`bad_cwd`).

| File | Holds |
|---|---|
| `src/run_container_glue.c` | the glue of section 5.2: thunks, tables, the read accessor and the two emits |
| `src/run_container_on.c` | the handlers: building the tail, the kill, the helper's `run.wanted`, and the helpers at a restart, for agent containers only |
