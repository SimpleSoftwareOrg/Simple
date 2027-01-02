# Stories for the sender (`systems/posting/system/chan_sync_stories`)

Tests of `chan_sync` that play random orders of events and ask after each one whether the rules still hold. One story opens three
channels, plays up to 60 moves with a wait after each, then sets everything back to normal, answers all calls with success and waits
until the module rests. No product code is here.

## Rules

| Name | What must hold after any order of events, retries, restarts, late, lost and doubled answers and clock jumps |
|---|---|
| `online_twice` | A post is never online twice through Simple. |
| `left_while_shut` | Nothing but a look or a token call leaves while a channel is off, disabled, worked by hand or stopped. At most one call per channel is out. |
| `left_too_late` | No new post leaves later than the limit for missed posts. |
| `left_too_close` | Two new posts of a channel keep its gap, and no call leaves before the wait is over that the service of the channel asked for; another service ends it. |
| `lost_silently` | Each post and each change is in the queue, has ended, waits for room the module remembers, or was named to a person. When the faults stop, everything ends and the module rests. |
| `wrong_stop` | A channel stops only for a refused or missing key or after five failures; one alert tells it; switching on ends it. |
| `untrue_word` | "Live" only when it was made, "not sent" only when it was never made, "refused" only when somebody refused, "unknown" at a restart only when the call had left. |
| `book_differs` | The journal folds to the same book, and the module refuses no event. |

The clock of a story ticks only when the module asked for it, so a forgotten wake shows as `lost_silently`.

## Files

- `story_stage`: runs the pure module on a journal in memory. Knows nothing about posting rules.
- `story_world`: clock, wakes, posts, calls and what a person sees of each channel.
- `story_answers`: the other side; what it really did is kept apart from what it answers.
- `story_moves`, `story_deck`: the moves in plain words and how often each is drawn.
- `story_hear`, `story_judge`: the rules.
- `chan_sync_story_test`: three properties (`ctest/property.h`) of 100 stories each.

## A red story

The reason names the rule, what broke it, and a token of a shortened story. To read that story line by line:

    STORY_TELL=1 <test binary> --replay <test> <token>

## What it does not play

Posts in two steps and carousels, the quota of a service, pictures, quiet days, a post that is refused after it was made, key lists of
the store, withdrawals, an unknown wall time, and the code of the other modules. It judges the events of `chan_sync`, not the requests
that leave the machine.

## A known fault, left out by name

`is_known_stop_at_a_restart` in `story_answers.c`: a token call has left, the channel gets a service that takes no token, and the
program restarts. The queue does not keep which service was called, so the channel stops with "the key has expired" although no key was
refused. Take the function out when the queue knows the service of its call; the stories then watch this too.
