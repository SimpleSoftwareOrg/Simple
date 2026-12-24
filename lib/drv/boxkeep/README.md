# boxkeep: one program, started at most once, and its end in a file

`lib/drv/boxkeep` is a keeper as steps over ports of the caller: files, a lock, processes, a clock and the boot number. It starts the program of
an order once for a key, keeps its output, and writes how it ended, whatever moment the keeper or the machine dies. All memory is the caller's
`boxkeep` (about 660 KiB, so static data). It allocates nothing and does not wait, but for the lock.

| File of the key | Who writes it | Module of its form |
|---|---|---|
| `.spec`, `.order`, `.stop`, the list `closed` | the caller | `lib/fmt/attemptfile`, `lib/fmt/boxorder` |
| `.hold` | nobody; it is the lock, its path is `lock_folder/NAME.hold` | |
| `.started`, `.end` | the keeper | `lib/fmt/attemptfile` |
| `.out`, `.err` | the keeper | `lib/drv/boxout` |

| Value of `boxkeep_config` | Meant for real use |
|---|---|
| `limits` | 64 MiB for `.out`, 4 MiB for `.err`; what is more is dropped |
| `lock_wait_ms` | 2,000 |
| `output_wait_ms`: the longest time output waits in memory | 2,000 |
| `start_wait_ms`: the wait of a turn while the start is not known yet | 10 |
| `turn_wait_ms`: the longest wait of any other turn | 500 |
| `drain_ms`: how long the streams are read after the exit | 1,000 |
| `retry_ms`: from a failed write to the next try | 5,000 |

## Begin

`boxkeep_begin` takes the lock, checks, writes `.started` (synced), and only then starts the program. `BOXKEEP_RUNS` means that `.started` is on
disk. Every other answer is a refusal: this call ran nothing and the lock is free again.

| Answer | Reason |
|---|---|
| `WRONG_CALL` | a missing port, or a key with a 0 |
| `LOCK_BUSY`, `LOCK_FAILED` | another keeper holds the key; the lock itself failed |
| `KEY_CLOSED` | the key is in the list `closed` or at or below its floor |
| `HAS_END`, `HAS_STARTED`, `HAS_STOP` | the file is there |
| `UNREADABLE` | one of these files could not be read, or `closed` is damaged |
| `NO_SPEC` | the `.spec` is missing, damaged or of another key |
| `OTHER_ORDER` | the `.order` is missing, or its SHA-256 is not the digest in the `.spec` |
| `BAD_ORDER` | the digest is right, but `boxorder` refuses the text |
| `NOT_WRITTEN` | `.started` could not be written. It may be there all the same: look at the files |

## Turns

The caller calls `boxkeep_turn` until it answers something else than `BOXKEEP_RUNS`. Between two turns it waits at most `wait_ms`, less when the
process or a stream has news.

- `BOXKEEP_ENDED`: `.end` is on disk and the lock is free. The code is that of the program, 128 plus the signal number after a signal, 127 when the
  program could not be started. The cause is always `exit`.
- After the exit the streams are read to their end, but not longer than `drain_ms`: a child that is left over can hold a pipe open. The time in
  which a full buffer cannot be written does not count, however late a turn comes: the time starts again in the turn that empties the buffer.
- When output or `.end` cannot be written, the lock stays held and all of it is tried again after `retry_ms`. Until then full buffers let the
  program wait. No byte that was read is lost, and there is no `.end` while bytes wait.
- While a new try is waited for, each turn first looks for the keeper's own `.started`. When it is not found (a read error does not count), the keeper
  kills the program, writes nothing more, frees the lock and answers `BOXKEEP_GONE`.
- An exit that cannot be asked for (an error of the process port) is asked for again in the next turn.

The lock is held from the first step to the last. **A free lock means that no keeper lives.** When a keeper dies, its program dies with it
(`lib/io/posix_proc`), and a `.started` without `.end` stays: such a key never starts again.

Not here yet: the wall limit, `.stop` while the program runs, an end because of too much output, the command `clear`, and the end of a key whose
keeper was killed.

## Tests

| Test | Covers |
|---|---|
| `boxkeep_run_test` | a whole life, the codes, a pipe held open, more output than a buffer holds |
| `boxkeep_refuse_test` | a second keeper, closed keys, every refusal |
| `boxkeep_death_test` | the keeper or the machine dies at every file step, then a second keeper; a disk that answered OK and has no `.started` afterwards makes the same check see two starts |
| `boxkeep_disk_test` | a full disk, also with a late turn, a slow failing disk, the time of a new try, a keeper without its files |
