# run.agent: OpenCode's stream as run events

`run.agent` reads each run's stdout as the process driver stores it (`proc.output_stored`, in index order, through
`ev_view_blob`). It scans it with `systems/factory_work/run/agent` and emits:

| Event | When |
|---|---|
| `run.agent.step {run_id, step, chunk, offset}` | a `step_start` line |
| `run.agent.tool {run_id, step, chunk, offset, state, name}` | a `tool_use` line; the arguments stay in the stored chunk, at `chunk` and `offset` |
| `run.agent.usage {run_id, step, has_cost, tokens, cost_micro}` | a `step_finish` line; tokens are input, output, reasoning, cache read, cache write |
| `run.agent.read {run_id, index, tally}` and the scanner's 224 bytes | after every chunk; its fold keeps the reader, so a line split across chunks is read once |
| `run.agent.ended {run_id, task_id, exit_code, outcome, cause, signal, tally}` | the run's terminal event |

`step` is the number of step lines so far. At most 32 step, 32 tool and 32 usage events come from one chunk; the
rest are counted in `unlisted`. The tally counts every line: `lines`, `steps`, `tools`, `tool_errors`, `texts`,
`usages`, `errors`, `unknown`, `malformed`, plus `chunks` read and `missing` (chunks that never came or whose blob
was gone; each breaks the open line).

## The outcome

The harness's outcome, not the task's verdict. First match wins:

| Cause | When | Outcome |
|---|---|---|
| wall | timed out, or killed by the timeout policy | timeout |
| stopped | killed by the operator's Stop | failed |
| killed | killed for a limit or at shutdown | crashed |
| lost | the driver lost the child, or the run was lost at a restart | crashed |
| refused | the driver refused the start; when `run.keep` refuses it, only the slot ends, with no `run.agent.ended` | crashed |
| no answer | exit code 76 and no error line, or an auth one first: the sign-in server gave no answer | crashed |
| auth, quota, provider, error | the first error line's kind | crashed, quota, crashed, failed |
| signal | ended by a signal | crashed |
| exit | exit code other than 0 | crashed |
| empty | exit 0 and no line | crashed |
| silent | exit 0, no text and no tool | failed |
| none | otherwise | success |

A tool the agent was refused shows as a tool with state `error` (`tool_errors`); the run still exits 0.

## The table

Eight slots, claimed by `run.container.wanted`. A new run takes a free slot, else the oldest ended one, else the
oldest still reading (`evicted` counts those). `run.agent.ended` is sent once per slot.
