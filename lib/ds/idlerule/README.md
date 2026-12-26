# lib/ds/idlerule

How many short pieces of idle work a machine starts or stops now. Pure: whole numbers, no state, no clock. It starts and
kills nothing, and it does not choose what a piece does.

`idlerule_next(settings, now, running)` answers with `start` and `stop`. At most one of them is above 0.

| Case | Answer |
|---|---|
| Settings `off`, a negative setting, or a piece memory of 0 or less | all pieces stop. Settings of all zeros are `off` |
| More pieces than `most_pieces` | those above it stop |
| Free memory below what must stay | as many pieces as cover what is missing, rounded up |
| Free processor below what must stay | the same, one piece for each 1,000 thousandths: a piece uses one thread |
| Heat or one of the two pressures above its limit, or a pressure unknown | a quarter of the running pieces stops, rounded down, at least one |
| Real work waits | as many pieces as cover its memory plus what is missing below the kept memory, rounded up, at least one. All, when its need is unknown |
| Several of these | the largest number, never the sum, and never more than run |
| Any of these | nothing starts, also when nothing runs and so nothing can stop |
| None of these | a quarter of the running pieces starts, rounded down, at least one. Never above `most_pieces`, and only with whole pieces of memory and whole threads beyond what must stay |
| Heat or a pressure exactly at its limit | nothing starts, and nothing stops because of it. So a limit of 0 starts nothing at all |
| Free memory, free processor or heat unknown | nothing starts, and nothing stops because of it |

What is free above the kept memory is not taken off the need of real work: it says that it waits for room, so that room is
not there for it.

## Figures

The units are those of `lib/fmt/hwline`: thousandths of a thread, KiB, per mille, degrees Celsius. Every negative figure is
unknown (`IDLERULE_UNKNOWN`). A field nobody filled in is 0, and 0 is a real figure. The pointers must not be NULL.

## The sum, with an example

A machine has 64 GiB. Other programs use 30, four pieces use 2 each. Free is 64 - 30 - 8 = 26: the 8 of the pieces are
neither free nor somebody else's. 8 must stay free, so 26 - 8 = 18 is room for nine more pieces of 2. One starts, because
four run. If real work now waits for 5, three pieces stop: 6 is the first whole number of pieces that covers 5.

## What it does not know

- Each call answers for the whole need of the waiting work. While its pieces are still ending, the caller asks again only
  for what is still missing.
- A piece that has just started has not taken its memory yet, so the free figure is still too high. The caller asks for the
  next start with figures that are younger than the last one.

## Tests

- `tests/idlerule_test.c`: each rule at its edge, and 1,000 calls with a machine whose free figures answer to the pieces.
- `tests/idlerule_fuzz.c`: small figures against a second plain computation, and any figures against the borders of the answer.
