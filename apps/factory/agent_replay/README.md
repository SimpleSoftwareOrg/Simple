# agent_replay: OpenCode streams replayed through run.agent

`tests/data/recorded.jsonl` is the stdout of a real run: OpenCode 2.2.0 with `opencode-go/deepseek-v4.1-flash`, run
by `opencode run --standalone --auto --format json` on a Simple task. It is 21 lines and 42,713 bytes, with no key
and no host path. `agent_replay_test` checks that, and replays the run through `run.agent` whole, in 4,096-byte
chunks and in 1,000-byte chunks. It expects the same 7 steps, 7 tools, 6 usages and the outcome success each time.

The other files hold one outcome class each:

| File | Ends with | Outcome, cause |
|---|---|---|
| `failed.jsonl` | an error with no known kind, exit 1 | failed, error |
| `quota.jsonl` | a quota error, exit 1 | quota, quota |
| `limit.jsonl` | a `provider.quota` usage limit error, exit 1 | quota, quota |
| `rate_limit.jsonl` | the line OpenCode 2.2.0 printed after twelve answers 429 from a stand-in server (time and session replaced), exit 1 | quota, quota |
| `auth.jsonl` | an auth error, exit 1 | crashed, auth |
| `timeout.jsonl` | a tool, then the wall limit | timeout, wall |
| `crashed.jsonl` | a cut line, exit 137 | crashed, exit (1 malformed line) |

To replace the recording, take a run's stdout from its stored chunks. Check it with the no-secret test before it is
committed, and update the expected offsets and tokens in the test from the new file.
