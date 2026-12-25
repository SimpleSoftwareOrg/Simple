# lib/sim/accountsim

Scripted agents that use scripted accounts: up to 256 sessions on up to 16 accounts, for days or weeks. No model, no clock of
its own, whole numbers only. The caller owns the storage, the accounts and the scripts; they must stay where they are.
Numbers of a real provider are not in here. Which account a session uses is the caller's decision.

| Call | What it does |
|---|---|
| `accountsim_init` | false for more than 16 accounts, 4 windows, or a window outside the limits below |
| `accountsim_start` | a session begins at `at_ms`, on an account and a machine, at a turn of its script |
| `accountsim_go_on` | a session that stands goes on: the same or an earlier turn, the same or another account or machine |
| `accountsim_stop` | the session stands. Nobody is told; the tokens stay counted |
| `accountsim_box_ended` | the box the session waits for has ended at `at_ms`; false when it waits for none |
| `accountsim_advance`, `accountsim_next_ms` | as in `lib/sim/boxsim`; `ACCOUNTSIM_NEVER`: nothing will happen by itself |
| `accountsim_look` | what is used of a window now, in thousandths of a token for each class of model, and when it ends |

## Accounts

- **A window** has a length (1 ms to 2^40 ms), a limit in tokens for each of 4 classes of model (up to 2^50; 0 is no limit) and a weight
  for each kind of token in thousandths (up to 1,000 times).
- **Its beginning.** `FIXED`: it ends at each moment whose rest by the length is `phase_ms`. `FIRST_USE`: it begins with the first turn
  that counts, and after its end with the next one.
- **Full** is a window whose weighed tokens have reached its limit. A turn is refused at its beginning when a window is full, and counted as
  a whole at its beginning. So the last turn can pass the limit. At exactly the end of a window nothing is used any more.
- `back_ms` is the end of the last of all full windows, or never when the account `hides_reset`.
- All sessions of an account share its windows.

## Sessions

A turn: tokens read, from the cache and written, a time to think, then a command: either `command_ms`, or a `box` for `boxsim`, which the caller
starts when it hears `WANTS_A_BOX`. The next turn begins at once. After the last one the session is `DONE` and its place is free.

- **Read again.** The first turn that counts on another account or machine than the turn before reads `again` tokens more.
- **What can happen.** `fault` of a turn comes at the first time this turn is begun. Else one random number for each begun turn decides by
  `chances`, in millionths. After each of the six the session stands until the caller lets it go on, at the earliest 1 ms later.

| Word | When | Counted |
|---|---|---|
| `LIMIT` | at the beginning; also when a window is full, before anything else. From the script: back after `limit_ms`, 0 is not said | nothing |
| `TOO_MANY`, `SERVICE_ERROR`, `SIGN_IN` | at the beginning | nothing |
| `NO_ANSWER` | after `silent_ms` | what was read |
| `NO_RESULT` | after the time to think, without the command | all |

A `SIGN_IN` is told to this session only: the caller decides what it means for the account.

- **The same seed gives the same week,** also in other steps. Each session has random numbers of its own, so one more session changes the
  others only through the windows. At one moment the lower number comes first. A hook may call every function but `accountsim_advance`.

## Tests

`accountsim_window_test`: both beginnings, limits and ends at exactly their number, two windows, shared and separate accounts.
`accountsim_session_test`: going on elsewhere, each fault once, refused scripts and accounts. `accountsim_box_test`: commands in a real `boxsim`.
`accountsim_week_test`: 100,000 turns against the chances, a pinned week of 32 sessions, small steps against one large step.
`accountsim_fuzz`: 3 sessions with one made-up script of 4 turns on 2 made-up accounts of up to 2 windows, in one step and in many: the same news,
time never goes back, and a session refused by full windows hears the end of the last one, or never when the account hides it.
