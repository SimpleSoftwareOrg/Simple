# lib/ds/landbook

What each run of a check said, on which tree and on which machine: a small fixed book that tells a steady red from an
unsteady one, and from one that is red on a single machine. Pure, no clock. The rows belong to the caller; a row is 64
bytes of plain data and all zero is empty.

| Part | Content |
|---|---|
| `landbook_run` | check, tree key (stands for the content the check depends on), run number, machine 0 to 31, and red, green or "machine failed" |
| `landbook_row` | one check on one tree: up to 8 red runs with number and machine, the machines that said green, the newest run number |
| `landbook_add` | enters one run and says what became of it, see below |
| `landbook_look` | number of reds, number of different machines that said red, and whether there is a green; zeros for an unknown key |
| `landbook_unsteady` | the check was red and green under one key |
| `landbook_doubts` | number of checks for which this machine, and no other one, said red while another machine said green on the same key |

| Answer | Meaning |
|---|---|
| `LANDBOOK_ADDED` | the run is in the book |
| `LANDBOOK_SEEN` | the run says nothing new: it came before, or its machine failed |
| `LANDBOOK_FULL` | the run is not kept: a ninth red, a machine above 31, or a book without rows. A green is always kept |
| `LANDBOOK_PUSHED_OUT` | the run is in the book and the row of another key had to go |

- **One run, one answer.** A run number stands for one run and never comes back with another answer. For greens a row
  keeps the machines and not the numbers: a late green of a machine that already said green is "seen".
- **Place.** A row is looked for in 8 slots from its hash. When others hold all 8, the one whose newest run number is
  smallest goes. A lost row is no error: it only costs new runs later.
- **Eight reds of one machine fill a row.** A red of a second machine is then not kept. Who needs two machines sends the
  eighth run, at the latest, to another one.

`tests/landbook_test.c` covers runs and rows, `tests/landbook_place_test.c` the 8 slots, `tests/landbook_doubts_test.c`
the doubts, and `tests/landbook_fuzz.c` compares the book with a plain list of runs while no row is pushed out, and
checks that none goes too early.
