# systems/factory_work/run/run_result

The module `run.result` (#305, #306): what a run made. It is pure; the driver runs the steps and the harvest rows are
`apps/factory/harvest_rows` and `apps/factory/scan_rows`. Selector `run.result`: 4 slots.

| Step | Field | Row | What |
|---|---|---|---|
| remove | 21, 22 | `docker-agent-clear` | first, after every end of the agent: `docker rm -f factory-<R>` |
| harvest | 16 | `docker-harvest` | after `run.agent.ended`, any outcome: the patch on stdout, the agent's report on stderr |
| scan | 17 | `factory-scan` | both stored outputs against the model key, before anything is publishable |

**One run per task.** A removal that has no place is found again by its task, so a second run of a task that already
has a slot here fails as a bad request. This is only a safety net: `run.order` sets the task to the run's own id, so it
cannot happen today. A run refused here keeps its container.

**The container of the run.** The `docker run` has no `--rm`. A time limit, a stop, a kill, a signal and a restart end
only the client, and the container may go on with the model key. So after every end of the agent, its own exit
included, `run.result` removes the container by name and waits for the result before the harvest (`rm -f` ends with 0
when there is none). The harvest reads the run's folders on the host, never the container.

**A place for the removal.** `run.keep` has 13 places for runs that are not stop helpers. Discards of earlier runs,
publishes, the pull request check, the issue list and the other run's steps can take all of them. A removal
refused for a place does not count as failed and never holds the run: from the first refusal the slot waits, and the
next end of another program (exit, kill, time limit, unknown, refused start) that is not a step of a run with a slot
here sends it again, and so does a start. So the end of a removal that was sent at a start can send two: its own second
try and a waiting one. It is not sent again at the refusal itself: nothing is freed then, and
`run.wanted` answered by `run.refused` answered by `run.wanted` would be a cycle.

A `run.lost` sends nothing, because one more command there does not fit the step budget. So a waiting removal is not
woken by a `run.lost`, and a removal that is itself lost holds the run at once. A `run.lost` for it comes only when the
driver does not answer: its own 60-second limit comes as a time limit and gets the second try.

**When the removal fails.** It is tried once more. When that fails too, `run.patch.failed` reason 12 is recorded, the
slot stays, the run stays *collecting the result* and so nothing new starts. Docker may only be busy or away: it goes on
with a removal after its client was killed and answers the next one with "removal of container ... is already in
progress", for the agent's container as for the harvest's. So a held run sends the removal again by the clock, 30 seconds
after the last failure and then every 30 seconds, until it succeeds (`clock.wake` only while a slot is held). Each such
try is one try with a step id made of the tick's record number; a tick while a try is on its way sends nothing, a try
refused for a place is held again and waits for the clock, and reason 12 is not recorded again. A removal refused for a
place before its second failure is not held: it is queued, and goes out when another step ends, or by the clock after 30
seconds when none does. A start of the factory sends the removal at
once, under a step id made of the start's record number. Where one start or one tick sends several removals, the number is
counted up by one for each, so no two removals share an id. That is safe because a step that sends k removals writes at
least k records, so the first end that can arrive has a higher number than any of those ids. A run is not over before the removal is confirmed, so a factory that was killed in between sends it again at its
next start.

**A harvest or a scan without a place.** It does not fail the run. The slot waits as for a removal, and the same step
goes out when another step ends, by the clock after 30 seconds, or at a start. A refusal for any other reason still
fails the run.

A harvest or a scan open when the server restarts, or one whose end the process driver calls unknown, runs once more,
each under its own step number (harvest again 18, scan again 19). The restart's second attempt is sent by this module's
own start handler, not from `run.lost`: one more command in every `run.lost` step would not fit the step budget. The
first harvest's container may still run, so a second harvest is preceded by step 23, `docker rm -f
factory-harvest-<R> factory-harvest-<R>-2` with a 60-second limit (it ends with 0 when there is none). When that does not end with 0 there is
no second harvest and the run fails. The second container is `factory-harvest-<R>-2`. The scan is a plain process and
has no container. A second loss fails the run, and so does a step lost to its deadline.

**The container of the harvest.** A harvest that did not leave by itself (killed, past its limit, or unknown or lost a
second time) may leave its container running, so it is removed by name before the run is recorded as failed:
by the row `docker-harvest-clear`, which names both `factory-harvest-<R>` and `factory-harvest-<R>-2`. It is the
same removal as the agent's, with the same second try and the same wait for a place, but it never holds: the harvest
container has no model key and no agent, and its `--rm` is usually taking it away already (which makes the removal end
with 1), so when both tries fail the run is recorded as failed, as ended. The container that stays may still write
into that run's clone and the cache, never into the stored patch. A second harvest
open at a restart gets it from the start handler. A harvest lost to its own deadline sends nothing, as above.

A clean scan leads to `run.patch.check` and then `run.patch.ready`, so a ready patch with verdict 0 is a patch that was
scanned clean. A found key ends the run with `run.patch.failed` reason 10 ("a key or a login token is in the patch or in the report"), and a scan that
could not check, or did not end with 0, with reason 11. An empty harvest without a report needs no scan.
A harvest whose output was cut is not scanned either: it is ready with verdict 9, names neither the patch nor the report, and can never
be published. A patch over 262,144
bytes is ready with verdict 9 and names no patch blob.

When a run is ready, its handler reads the report once and sends `run.report.read` with the agent's own answers to the Done-when
items: `met`, `not_met`, `not_checked`, each at most 255. A run without a report, without answers or with a report that cannot be
read sends nothing. These are claims of the agent; nothing here checks them.

The patch check needs a second step because a handler may open a blob only for a hash in the event it handles.
