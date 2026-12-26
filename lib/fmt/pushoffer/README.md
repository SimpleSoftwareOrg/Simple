# lib/fmt/pushoffer

The bytes of git's hook `proc-receive`, version 1: reads what a push offers and writes the answer. Pure: no I/O, no allocation.

## How to call it

1. `pushoffer_start` clears a `pushoffer_reader` (keep it `static`: it is about 10 KB).
2. Call `pushoffer_feed` with bytes in any pieces until the state is no longer `PUSHOFFER_HELLO`.
3. Call `pushoffer_greet` once and send the bytes to git right away (`fflush`): git waits for the greeting before it sends commands.
4. Keep calling `pushoffer_feed` until the state is `PUSHOFFER_WHOLE` (or `PUSHOFFER_BROKEN`).
5. Call `pushoffer_judge` to get the offer or a refusal.
6. Answer with `pushoffer_take` (when `pushoffer_judge` returned `PUSHOFFER_FINE`) or `pushoffer_refuse`.

## Refusals

| Reason | When |
|---|---|
| `the push did not arrive whole` | the reader is not in the whole state, or a pointer is missing |
| `one push offers one change` | not exactly one command was pushed |
| `nothing can be deleted by a push` | the new commit id is 40 zeros |
| `offer a change under refs/for/latest/, no other name can be pushed` | the pushed name does not begin with `refs/for/latest/` |
| `the word must be item-N, pr-N or push-N` | the part after `refs/for/latest/` is not `item-N`, `pr-N` or `push-N` (N from 1, no leading zero) |
| `at most 16 options` | more than 16 push options were sent |
| `an option has at most 256 bytes` | a push option is longer than 256 bytes |
| `only the options item= and class= are known` | an option begins with neither `item=` nor `class=` |
| `an option stands twice` | the same option appeared more than once |
| `item= must be the number of the piece of work` | `item=` is not a number from 1 without leading zero, or differs from `item-N` |
| `class= must be none, repair-latest or repair-production` | `class=` has any other value |

## Limits

At most 16 commands, 16 push options of up to 256 bytes, names of up to 255 bytes, and refusal reasons of 1 to 200 bytes. An answer fits in 7,413 bytes (including the closing zero byte).

- The repository needs `receive.procReceiveRefs refs` (else a push to `latest` never reaches the hook) and `receive.advertisePushOptions true`.
- After `PUSHOFFER_BROKEN` write nothing and end with an error. git then refuses the whole push.
- **`pushoffer_take` moves nothing.** The caller makes the name `refs/change/...` itself, before it answers. The objects of a refused push stay in the repository until its upkeep.
- It decides nothing about who may offer what. A class is only what the pusher says.
- Folders that will break stand in the message of the commit, not here.
- SHA-1 repositories only: an id has 40 digits.
- Unknown abilities in the hello line are passed over; unknown push options are refused.
