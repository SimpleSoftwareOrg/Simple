# lib/ds/moverule

Where does a job end first, when its files must be brought too? Pure, whole numbers only, no state and no clock.

    end = wait + missing bytes / link + work / speed

`moverule_place` gives the machine and its end in ms from now, or `MOVERULE_NO_MACHINE` and the largest value.

| Field | Meaning |
|---|---|
| `input_bytes` | all bytes the job needs. Unknown counts as that very large number |
| `work_ms` | run time at reference speed. All ones, the unknown of `lib/ds/demand`, counts as the longest job |
| `missing_bytes` | what is not on this machine yet. Unknown, or more than `input_bytes`, counts as all input bytes |
| `link_bytes_per_s` | what is free on its link now. Unknown counts as the slowest known link |
| `wait_ms` | how long until the job could start. Unknown counts as the longest wait |
| `speed_milli` | per mille of a reference machine. 0 is unknown and counts as 1000, as in `lib/ds/placerule` |
| `open`, `fits` | the machine takes new work; it has room for this job. The caller says both |

- **R14: a job leaves the machine that holds its files only for 20% and 1 s.** Both are needed; exactly 20% and exactly 1 s
  are enough. Otherwise jobs jump between machines for nothing. Example: the holder ends in 10.0 s. Another machine gets the
  job when it ends at 8.0 s, and not at 8.001 s.
- **Holding means that nothing is missing.** When several machines hold the files, the one that ends first counts. A job
  without input is at home everywhere, so the earliest end wins.
- **Unknown is never 0.** The slowest known link is taken from all given machines, closed ones too, but not from links of 0.
  When there is none, 100 MB/s stands in.
- **A link of 0 is a known figure.** A machine with missing bytes behind it never ends. It is still given when no other
  machine takes the job; its end is then the largest value.
- Equal ends go to the lower number (the index). Moving and running are each rounded up to a whole ms.
- At most 24 machines; with more there is no answer. A link counts with at most 10^15 bytes/s. Sums stop at the largest value.
- It is a guess, not a promise: several jobs that fetch files at once share a link, and that is not counted.

| Test | Covers |
|---|---|
| `moverule_files_test` | holders against faster machines, both limits of R14 at their edges, unknown bytes and links, links of 0 |
| `moverule_time_test` | equal ends, rounding, no machine, 24 and 25 machines, the largest values |
| `moverule_random_test` | 100,000 random questions against a second plain computation in 128 bits; the machine is open and has room |
| `moverule_fuzz` | the same comparison on any values; the chosen machine stays chosen when its wait becomes 0 |
