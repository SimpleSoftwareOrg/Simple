# boxkeep: one program, started at most once, and its end in a file

`lib/drv/boxkeep` is a keeper as steps over ports of the caller: files, a lock, processes, a clock and the boot number. It starts the program of
an order once for a key, keeps its output, ends it at its limits, and writes how it ended, whatever moment the keeper or the machine dies. All
memory is the caller's `boxkeep` (about 660 KiB, so static data). It allocates nothing and does not wait, but for the lock.

| File of the key | Who writes it | Module of its form |
|---|---|---|
| `.spec`, `.order`, `.stop`, the list `closed` | the caller | `lib/fmt/attemptfile`, `lib/fmt/boxorder` |
| `.hold` | nobody; it is the lock, its path is `lock_folder/NAME.hold` | |
| `.started`, `.end` | the keeper | `lib/fmt/attemptfile` |
| `.out`, `.err` | the keeper | `lib/drv/boxout` |

| Value of `boxkeep_config` | Meant for real use |
|---|---|
| `limits` | 64 MiB for `.out`, 4 MiB for `.err`; what is more is dropped and ends the program |
| `lock_wait_ms` | 2,000 |
| `output_wait_ms`: the longest time output waits in memory | 2,000 |
| `start_wait_ms`: the wait of a turn while the start is not known yet | 10 |
| `turn_wait_ms`: the longest wait of any other turn | 500 |
| `drain_ms`: how long the streams are read after the exit | 1,000 |
| `retry_ms`: from a failed write to the next try | 5,000 |
| `stop_look_ms`: from one look for `.stop` to the next | 500 |
| `term_wait_ms`: from `TERM` to `KILL` | 5,000 |
| `clear_limit_ms`: the longest time of one `clear` | 60,000 |
| `clear_again_ms`, `clear_retry_ms`: from a `clear` that failed to the next one, the first time and later | 1,000 and 30,000 |
| `clear_gap_ms`: from a `clear` that worked to the second one | 5,000 |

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

- `BOXKEEP_ENDED`: the box is cleared, `.end` is on disk and the lock is free. The code is that of the program, 128 plus the signal number after a signal, 127 when the
  program could not be started. The cause is `exit` or that of a limit (below).
- After the exit the streams are read to their end, but not longer than `drain_ms`: a child that is left over can hold a pipe open. The time in
  which a full buffer cannot be written does not count, however late a turn comes: the time starts again in the turn that empties the buffer.
- When output or `.end` cannot be written, the lock stays held and all of it is tried again after `retry_ms`. A full buffer
  ends the program (below). No byte that was read is lost, and there is no `.end` while bytes wait.
- While a new try is waited for, each turn first looks for the keeper's own `.started`. When it is not found (a read error does not count), the keeper
  kills the program, writes nothing more, clears the box, frees the lock and answers `BOXKEEP_GONE`.
- An exit that cannot be asked for (an error of the process port) is asked for again in the next turn.

The lock is held from the first step to the last. **A free lock means that no keeper lives.** When a keeper dies, its program dies with it
(`lib/io/posix_proc`), and a `.started` without `.end` stays: such a key never starts again, it is
settled.

## Limits

| Reason | Cause in `.end` |
|---|---|
| `wall_limit_ms` of the `.spec` is over, counted on the clock port from just before the start; 0 is over at once | `wall` |
| the file `.stop` is there; a read error does not count | `stopped` |
| a stream had more bytes than its limit, or its full buffer cannot be written | `disk` |

- The program's group gets `TERM`, and `KILL` after `term_wait_ms`. This also holds while the start is not known yet. A signal that could not be sent
  is sent again in the next turn. Output is read and kept until the end, up to its limit.
- The first reason stays the cause, and nothing is looked for after it. Reasons found in the same turn count in the order of the table.
- A program that ended by itself before the first signal keeps the cause `exit`, also when a limit passes while its streams are still read. So an
  end with `exit` can have output that was cut at its limit: then the file is exactly as long as the limit.
- With the cause of a limit the code is still what the program did: 143 or 137 after a signal, its own code when it left after `TERM`.

## Clear

When the program is gone, the command `clear` of the order runs, in the folder and with the environment of the order. **`.end` says that the box is
gone as far as this command can tell**: until `clear` worked there is no `.end` and the lock stays held.

- It worked when it ended with 0. It must also do so when nothing is there. Its output is read and thrown away.
- Whatever else happens is a failure: another code, a signal, a command that cannot be started, more time than `clear_limit_ms` (it then gets `TERM`
  and `KILL`, and no code counts any more). It is tried again, for ever: a `clear` that can never work, or a folder that went away, keeps the key
  open and its lock held, and a `.stop` changes nothing.
- When the folder is not there at the start, nothing ran, so there is nothing to clear: the code is 127.
- After an end by itself, also of a program that could not be started, it must work once. After a limit, a stop, a killed keeper or a
  `.started` that was lost before the program ended it must work **twice**, `clear_gap_ms` apart: a client that was killed may have left a box that was still being made.
- Before each step the output that waits in memory is tried again, but a full disk does not hold up the clearing. `.end` waits for both.
- **An order without `clear` gives no promise** about children the program left behind.

## Settle

`boxkeep_settle` ends a key whose keeper was killed: `.started` is there, `.end` is not, and the lock is free. It clears the box twice and writes
`.end`, in turns like a run. It never starts the program. Who calls it, and when, is not decided here.

| Cause in `.end` | When, as it stands at the call |
|---|---|
| `stopped` | `.stop` is there |
| `reboot` | `.started` has another boot number |
| `lost` | otherwise |

The code, the processor time and the memory in such an `.end` are 0, since nobody saw the end. The digest is that of the output that is there.

`BOXKEEP_HAS_END`: nothing to do, no byte is changed. `BOXKEEP_NOT_STARTED`: there is no `.started`. `BOXKEEP_UNREADABLE`: a file could not be read, or
`.started` is damaged or of another key. The answers about the lock and the order are those of `boxkeep_begin`. After each of them nothing was written
and nothing was run. A closed key is settled like any other.

## Tests

| Test | Covers |
|---|---|
| `boxkeep_run_test` | a whole life, the codes, a pipe held open, more output than a buffer holds |
| `boxkeep_refuse_test` | a second keeper, closed keys, every refusal |
| `boxkeep_death_test` | the keeper or the machine dies at every file step, then a second one settles; it dies at every step too, and a third one settles (an exit, a wall limit, a stop): always one `.end`, at most one start; a disk that answered OK and has no `.started` afterwards makes the same check see two starts. Each for an exit, a wall limit and a stop |
| `boxkeep_disk_test` | a full disk, also with a late turn, a slow failing disk, the time of a new try, a keeper without its files |
| `boxkeep_clear_test` | no `.end` before `clear` worked, the times between two tries, one or two, its words and environment, a `clear` that hangs, ends too late, dies, is missing or cannot start, a missing folder, a box that appears after the kill, a lost `.started` |
| `boxkeep_settle_test` | the three causes, twice, beside a living keeper, without an order, with a `.started` of another key, without `clear`, a box that appears after the death |
| `boxkeep_limit_test` | the wall limit to the millisecond, `TERM` and `KILL`, a stop, each stream over its limit, the first of several reasons, a start that hangs |
