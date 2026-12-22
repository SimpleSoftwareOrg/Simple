# systems/factory_work/run/run_result

The module `run.result` (#305, #306): what a run made. It is pure; the driver runs the steps and the harvest rows are
`apps/factory/harvest_rows` and `apps/factory/scan_rows`. Selector `run.result`: 4 slots.

| Step | Field | Row | What |
|---|---|---|---|
| remove | 21, 22 | `docker-agent-clear` | first, after every end of the agent: `docker rm -f factory-<R>` |
| harvest | 16 | `docker-harvest` | after `run.agent.ended`, any outcome: the patch on stdout, the agent's report on stderr |
| scan | 17 | `factory-scan` | both stored outputs against the model key, before anything is publishable |

**The container of the run.** The `docker run` has no `--rm`. A time limit, a stop, a kill, a signal and a restart end
only the client, and the container may go on with the model key. So after every end of the agent, its own exit
included, `run.result` removes the container by name and waits for the result before the harvest (`rm -f` ends with 0
when there is none). The harvest reads the run's folders on the host, never the container. A run is not over before the
removal is confirmed, so a factory that was killed in between sends it again at its next start. A failure is tried once more. When that fails too, `run.patch.failed` reason 12
is recorded, the slot stays, the run stays *collecting the result* and so nothing new starts; every later start of the
factory sends the removal again, under a step id made of its own record number.

A harvest or a scan open when the server restarts, or one whose end the process driver calls unknown, runs once more,
each under its own step number (harvest again 18, scan again 19). The restart's second attempt is sent by this module's
own start handler, not from `run.lost`: one more command in every `run.lost` step would not fit the step budget. The
first harvest's container may still run, so a second harvest is preceded by step 20, `docker rm -f
factory-harvest-<R>` with a 60-second limit (it ends with 0 when there is none). When that does not end with 0 there is
no second harvest and the run fails. The second container is `factory-harvest-<R>-2`. The scan is a plain process and
has no container. A second loss fails the run, and so does a step lost to its deadline.

A clean scan leads to `run.patch.check` and then `run.patch.ready`, so a ready patch with verdict 0 is a patch that was
scanned clean. A found key ends the run with `run.patch.failed` reason 10 ("the patch contains the model key"), and a scan that
could not check, or did not end with 0, with reason 11. An empty harvest without a report needs no scan. A patch over 262,144
bytes is ready with verdict 9 and names no patch blob.

The patch check needs a second step because a handler may open a blob only for a hash in the event it handles.
