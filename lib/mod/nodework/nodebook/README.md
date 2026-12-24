# nodebook

The event module that keeps the head's book of tries and sends the orders to the nodes. Its state type, the comparison with a
node's report and the folds are the functions of `lib/mod/nodework/catalog` (target `:book`); here are the handlers and the glue.
It chooses no node, measures no silence and does no I/O.

| Part | Content |
|---|---|
| module name | `nodework.nodebook`; descriptor `nodebook_module` |
| selector | `nodework.book`, the whole `nodebook_state`. The wiring check wants the first word of the module's name in it |
| scratch | none |

| Handles | Sends |
|---|---|
| `job_wanted` | `job_dropped` when the book is full; `look` |
| `placed` | `want` with `run`; its key carries the number of this record. Nothing when the book cannot keep the try |
| `report` | for a newer report: `ended`, `not_started` and `want` by the table of the catalog; `look` |
| `refused` | `not_started` for a try never seen started; `look` |
| `node_changed`, `rt.started` | `look` |
| `ended`, `not_started` | after a result, `stop` for the other open try of the job; after the 8th try without one, `job_dropped` and that `stop` |

- `look` is the last record of its handler. Handlers run before folds, so whoever handles `look` sees everything before it. A
  `job_dropped` after 8 tries comes later in the step; the book counts the job as finished already (see the catalog).
- `forget` is first ordered in the step that stores the end. While the node still shows the end, each report orders it again.
- An entry counts as a row's only when the node is the row's node too: a number given twice after a lost end of the log must not
  mix two tries. Such an entry is a stranger here, and is stopped or forgotten. A refusal from another node changes nothing.
- Every order may be repeated. A `want` for a stranger carries only key, node and verb.
- One report gives at most 32 `ended`, 32 `not_started` and 64 `want`: 32 rows a node and 32 entries a report.

`tests/nodebook_report_test.c` checks orders and reports, `tests/nodebook_job_test.c` the jobs and `look`, `tests/nodebook_fuzz.c`
the book after random steps and that folding the stored records again gives the same bytes. `tests/nodebook_bench.*` is their bench.
