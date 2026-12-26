# lib/ds/accountroom

How much agent work still fits into an account until its limits are reset? Pure, whole numbers only, no clock: `now` is an argument.
Shares are in parts per million of a window, times in microseconds, agent time in milliseconds.

| Field | Meaning |
|---|---|
| `sampled_us`, `reset_us`, `length_us` | when the share was read, when the window is reset, how long it is; as in `paceline_reading` |
| `left_ppm` | what may still be used until the reset: the goal of `paceline` less the used share. 0 when more than the goal was used |
| `fresh_ppm` | what may be used of a window that has just been reset: the goal of `paceline` |
| `hour_ppm[k]` | the share that one agent hour of runs of kind `k` usually takes, from `sharesplit_expect` with the list price of such an hour. Which kind has which number is the caller's |
| `fresh_us` | how old a share may be; `paceline_usual().fresh_us` is 60 minutes |
| `run_us` | the expected length of one run |
| `agent_ms[w]` | agent time that fits into window `w` until its reset, in milliseconds. Only when `known[w]` |
| `side_by_side` | how many runs of this length can begin now and work side by side, over all windows |
| `narrowest` | the window that decides; `ACCOUNTROOM_NO_WINDOW` when the verdict is `UNKNOWN` or `NOT_NEEDED` |

**Verdict:** `ROOM` at least one run of this length fits; `FULL` none does; `UNKNOWN` it cannot be told; `NOT_NEEDED` the work needs no agent.

- **Processor time and tokens are never added or exchanged** (planner-R11). A build is always `NOT_NEEDED`, whatever the account says. An agent's run needs both: this answer and a place on a machine.
- **Unknown is never room.** A share that is not known, is older than `fresh_us`, comes from the future or belongs to a window that was already reset makes the whole answer `UNKNOWN`, also beside a window that is full.
- **A reset during the run:** the part before it uses what is left, the part after it uses a fresh window, at most one whole window long. A window that is reset soon therefore seldom decides.
- **Rounded against the account:** parts of a run up to whole milliseconds, results down. An hour that takes 0 parts counts as 1.
- Runs that work already are not seen: take what they will still use off `left_ppm` first.
- At most 64 accounts with 4 windows and 8 kinds of runs. An account has 456 bytes, keep it as static data.

It does not say whether a run may start or which account to take: `lib/ds/paceline` and the caller do that.

## Tests

- `accountroom_windows_test`: narrowest window, tie-breaking, builds, resets during runs, kinds and multiple accounts.
- `accountroom_unknown_test`: missing, old, future, past-reset, out-of-range figures, zero hour share and extreme times.
- `accountroom_random_test`: 2,000 random accounts checking monotonicity in used share and hour cost, and narrowest selection.
- `accountroom_fuzz`: arbitrary and near-valid inputs checked against a 128-bit reference calculation.
