# systems/factory_work/run/run_result

The module `run.result` (#305, #306): what a run made. It is pure; the driver runs the steps and the harvest rows are
`apps/factory/harvest_rows` and `apps/factory/scan_rows`. Selector `run.result`: 4 slots.

| Step | Field | Row | What |
|---|---|---|---|
| harvest | 16 | `docker-harvest` | after `run.agent.ended`, any outcome: the patch on stdout, the agent's report on stderr |
| scan | 17 | `factory-scan` | both stored outputs against the model key, before anything is publishable |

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
