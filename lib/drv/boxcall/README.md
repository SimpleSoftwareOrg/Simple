# boxcall: a caller that comes back finds every box

`lib/drv/boxcall` is the caller's side of `lib/drv/boxkeep`. A caller that was killed comes back with nothing but its own notes, asks for each key how
it stands, and starts nothing twice. It works over ports of files, of a lock and of the start of a program, allocates nothing and does not wait.

## Look

`boxcall_look` tries the lock of the key FIRST and reads the files THEN, `.end` as the last one.

| Files | Lock | Answer |
|---|---|---|
| `.end` | any | `ENDED`, with the record |
| no `.end` | held | `WAIT` |
| `.started`, no `.end` | free | `SETTLE` |
| neither, key closed, also by the floor of the list | free | `NEVER` |
| neither, key not closed | free | `MAY_START` |
| the file or the lock that decides the answer cannot be read, is damaged or belongs to another key | | `UNKNOWN`: nothing may be done, look again |

A file that decides nothing may be damaged: a bad `closed` beside a `.started` still gives `SETTLE`.

- The other way round a short program could start, end and free the lock between the two, and the answer would be `MAY_START`.
- A look takes a free lock for a moment. A keeper that begins in that moment waits for it.
- A keeper that begins between the lock and the files can give `SETTLE` for a box that runs. This is harmless: `settle` takes the lock itself and is
  refused.
- A look can leave an empty `.hold` for a key that has nothing else; `boxcall_forget` takes it away again.

## Order

`boxcall_order` calls the port `run` with `start` or `settle` and the name of the key: the words of the program `boxkeep` (`lib/drv/boxrun`). It says
nothing about the outcome; the next look tells how the key stands, but not why a start was refused. `boxcall_stop` writes the file `.stop`.

- **After a restart of the machine** each box that ran answers `SETTLE`: order it.
- **Every answer can stay the same for ever**, and nobody else reports it. The caller must count, for each key, the answers that do not change after an
  order, and report the key:
  - `MAY_START` when the start is refused: the file `HALT` is there, `.spec` is missing, `.order` does not fit its digest, or `.stop` came first;
  - `SETTLE` when `.spec` is lost, `UNKNOWN` when a file is damaged;
  - `WAIT` much longer than the wall limit: a keeper whose `clear` never works holds its lock.
- `start` and `settle` wait up to two seconds for a held lock, and `boxcall_order` lasts as long as `run` does.
- A `.stop` before the start means that the key never starts, but it still answers `MAY_START`. To give up such a key, close it.
- **To give a "no"**: write the key into `closed`, look again, and only `NEVER` is a "no". Before that a keeper may be on its way.

## Forget

After the caller has stored the end, or has given a "no", it closes the key and calls `boxcall_forget`. This takes the lock and removes `.order`, `.out`,
`.err`, `.stop` and, as the last one, `.hold`. After a failure or a crash it is called again.

| Answer | Meaning |
|---|---|
| `GONE` | done, also when nothing was there |
| `HELD` | a keeper lives, also for a moment after `ENDED`: ask again |
| `NO_END` | there is a `.started`, also one that cannot be read, without an `.end` |
| `OPEN` | the key is not closed |
| `FAILED` | the lock, `closed` or `.end` could not be read, or a file could not be removed |

Then the caller removes its own files: `.spec`, `.started`, and `.end` as the last one, because a `.started` without `.end` looks like a killed keeper.
Nothing is ever deleted only because the list `closed` covers a key: its floor may also cover a box that still runs.

The order of a caller is therefore: store the end for good (synced), write `closed`, forget, remove its own files. Each step
may be done twice. Once its files are removed, a look says `NEVER`, also for a key that ended: an end that was not stored is lost.

## Tests

| Test | Covers |
|---|---|
| `boxcall_look_test` | each row of the table, a whole life at every place of a look, what cannot be read, the orders, each refusal of forget and a failure at each of its steps, an open key below the floor of the list |
| `boxcall_restart_test` | ten scripted agents and a caller that is killed with its group four times, with real processes, files and locks: ten starts, ten ends, only the list `closed` is left; and one agent whose caller is killed before each single write, removal and start |

Not tested: 50 agents with 12 restarts, and killed keepers together with killed callers.
