# systems/factory_work/run/run_result

The module `run.result` (#305, #306): what a run made. It is pure; the driver runs the steps and the harvest rows are
`apps/factory/harvest_rows` and `apps/factory/scan_rows`. Selector `run.result`: 4 slots.

| Step | Field | Row | What |
|---|---|---|---|
| harvest | 16 | `docker-harvest` | after `run.agent.ended`, any outcome: the patch on stdout, the agent's report on stderr |
| scan | 17 | `factory-scan` | both stored outputs against the model key, before anything is publishable |

A clean scan leads to `run.patch.check` and then `run.patch.ready`, so a ready patch with verdict 0 is a patch that was
scanned clean. A found key ends the run with `run.patch.failed` reason 10 ("the patch contains the model key"), and a scan that
could not check, or did not end with 0, with reason 11. An empty harvest without a report needs no scan.
A harvest whose output was cut is not scanned either: it is ready with verdict 9, names neither the patch nor the report, and can never
be published. A patch over 262,144
bytes is ready with verdict 9 and names no patch blob.

When a run is ready, its handler reads the report once and sends `run.report.read` with the agent's own answers to the Done-when
items: `met`, `not_met`, `not_checked`, each at most 255. A run without a report, without answers or with a report that cannot be
read sends nothing. These are claims of the agent; nothing here checks them.

The patch check needs a second step because a handler may open a blob only for a hash in the event it handles.
