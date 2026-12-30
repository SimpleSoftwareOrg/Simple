# `screenasks`: the open questions behind *Yes*

A pure module. A page that asks "Approve this post?" opens a question here and gets back, once, exactly what was asked when the person
presses *Yes*. Memory, clock and random numbers come from the caller. Nothing is stored: after a restart every question is gone.

- `screenasks_open(book, question, number, now)` opens a question. `number` is 128 random bits from the caller, `now` a clock in milliseconds
  that never runs backwards.
- `screenasks_yes`, `screenasks_next`, `screenasks_no` take what the person pressed (number, person, time) and end the question. `held` is
  what was asked: the action, its arguments, the hash of what was shown. It is empty unless the answer is `SCREENASKS_DONE`.
- `screenasks_close` ends a question whose page goes away: like *No*, for a caller that has nobody to answer.
- `screenasks_look` reads an open question and changes nothing.

`person` is the person who is signed in, looked up by the caller at this very request, never something the page sent.

## Rules

| Rule | Why |
|---|---|
| *Yes* and *Next* count from 1.5 s after the question was made. An earlier one only starts the 1.5 s again | nobody says yes by tapping twice |
| A question lives 5 minutes. Early presses never make it longer | an old page cannot act |
| Every number works once | a second press does nothing |
| *Yes* works only on the last part, and only when it was offered. Otherwise the question ends | nobody approves a text they have not turned to the end |
| Every question starts at part 1. *Next* gives the next part a new number, with waits and minutes of its own | a page cannot ask for a later part |
| Another person's number is like an unknown one: `SCREENASKS_GONE`. The owner's question stays as it is | nobody can end or find the questions of others |
| 8 questions for one person; the ninth ends that person's oldest | tabs left open cannot fill the book |
| 64 in all; then a new one ends the person's own oldest, and who has none gets `SCREENASKS_FULL` | nobody pushes out another person |
| An empty number, one that is open, person 0, wrong parts, too many bytes, a clock that ran backwards: refused or ended | when in doubt, no *Yes* |

A number is compared to every open one in full, always in the same time. An ended question leaves nothing in memory.

`SCREENASKS_DONE` is not the permission. The caller sends the action through the same path as every other caller, where the rights of the
person and the hash are checked again.

## Tests

| File | What |
|---|---|
| `screenasks_yes_test` | waits, minutes, once, *No*, a question without *Yes* |
| `screenasks_people_test` | other people, every byte of the number, 8 and 64 |
| `screenasks_parts_test` | parts, *Next*, its waits, numbers that cannot be used |
| `screenasks_sound_test` | what is refused, the clock, looking, empty memory |
| `screenasks_fuzz` | up to 400 steps of ten people against a second, simple model; every answer and every open question is the same |
