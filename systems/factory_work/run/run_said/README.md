# run.said

A module of the `run` subsystem (#302): it brings the agent's last message and its commands to `run.ledger`. Raw stdout is never shown; of
stream 1 only these two fields are, taken out and checked.

| Step | What happens |
|---|---|
| `proc.output_stored`, stream 1 of a run | the chunk's hash is kept in a ring of the last 240 |
| the run's process ends | the list of hashes goes to the blob store (`lib/fmt/said`), and the slot keeps only the run id |
| the list is stored | `factory-said` starts with its path (`apps/factory/said`), 60 s at most |
| its first output chunk is stored | `run.said.ready` with its counts and hash, status 5 (a part was read) or 6 (all) |

No event of a harvest or a publish waits for it: the harvest is asked for in the step before, and the scan takes the harvest's place.
State: 6 slots of 7,696 bytes. A run that starts while all are taken gets none.

## Every run comes to an end here

What was not read ends with a `run.said.ready` too, and its status says why:

| Status | Why |
|---|---|
| 2 | the list could not be stored, or the program failed, was killed or ran out of time |
| 3 | no place for one more program |
| 4 | the factory restarted while the agent or the program ran, or the list was being stored |

A log from before this module has no such list, so its runs leave no slot behind and a start says nothing about them: a slot is free when
the run ends or is lost, and only the list's own `io.blob_close` takes one again.

The ledger shows status 1 from the moment the list is sent until the end. Status 0 stays for a run without a slot and for one that was
made before this module.

## What can still get through

- `factory-said` finds 16 or more characters of the key in a row, in the forms that `apps/factory/scan` lists, and in the decoded text, so
  JSON escapes do not hide it. A key that the agent changed in another way, or cut into shorter parts, is not found. The patch view has
  the same limit.
- It looks through the whole message and each whole command before it cuts them, also across the borders of chunks.
- The words, counts, exit codes and times are the agent's and can be wrong or made up: the factory did not see the commands run.
  They go into no pull request, commit or branch.
- A run with more than 240 chunks is read from the middle: its counts are a least number. The newest chunks are kept, so its last message
  is still shown when the end is there.
