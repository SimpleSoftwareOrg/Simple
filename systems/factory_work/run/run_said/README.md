# run.said

A module of the `run` subsystem (#302): it brings the agent's last message and its commands to `run.ledger`. Raw stdout is never shown; of
stream 1 only these two fields are, taken out and checked.

| Step | What happens |
|---|---|
| `proc.output_stored`, stream 1 of a run | the chunk's hash is kept in a ring of the last 240 |
| the run ends | the list of hashes goes to the blob store (`lib/fmt/said`) |
| the harvest or its scan has ended | `factory-said` starts with the path of that list (`apps/factory/said`), 60 s at most |
| its first output chunk is stored | `run.said.ready` with its counts and hash |
| anything fails | `run.said.ready` with status 1: nothing is shown |

No event of a harvest or a publish waits for it. State: 6 slots of 7,696 bytes.

## What can still get through

- `factory-said` finds a key that the agent copied, also reversed, as hex or as base64. A key it split or spelled otherwise is not found. The
  patch view has the same limit.
- It looks through the whole message and each whole command before it cuts them, also across the borders of chunks.
- The words are the agent's and can be wrong. They go into no pull request, commit or branch.
- A run with more than 240 chunks is read from the middle: its counts are a least number, and a message is only shown when the end is there.
