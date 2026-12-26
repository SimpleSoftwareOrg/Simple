# rootkeys: the composition root's key page

A part of the composition root (`lib/drv/root`). It decides from four lines of the credentials file whether the owners' key page
(`lib/drv/keyserve`) is served, opens the key book of `lib/drv/secrets` and gives the page its row in the driver table. It never
stops the server: each fault is one journal line, and the server runs on. No line holds a value from the credentials file.

| File | What it holds |
|---|---|
| `rootkeys.h` | the lines, the verdict, the calls |
| `src/rootkeys_lines.c` | `root_keys_judge`, `root_keys_dir_apart`: pure checks of the four lines |
| `src/rootkeys_plan.c` | `root_keys_take` (reads the lines, checks that the program takes the events), `root_keys_seat` (the driver table with one more row) |
| `src/rootkeys_run.c` | open the place and the book, start, listen, take the address out of the log, stop and wipe |

## The four lines

None has a `_HOSTS` line. Without any of them nothing happens: no output line, no listener, no directory opened.

| Line | Must be | Journal line `<program>: no key page: ...` |
|---|---|---|
| `KEYS_DIR` | an absolute path without `.` and `..`, outside `--dir`; the directory must exist, be no link, belong to the server's user give no right to group and others (0700), hold no `keys.book` that is a link or that others can use, and serve no other server | `KEYS_DIR must be an absolute path ...`, `cannot use the directory of KEYS_DIR` |
| `KEYS_PORT` | 1 to 65535, not the main, media or hooks port, not `PAGE_PORT` | `KEYS_PORT must be 1 to 65535 and differ from the other ports of this server`, `cannot listen on the port of KEYS_PORT` |
| `KEYS_ORIGIN` | `https://` and a host name | `KEYS_ORIGIN must be https:// followed by a host name` |
| `KEYS_AUDIENCE` | 1 to 128 printable ASCII characters, not `ACCESS_AUDIENCE` | `KEYS_AUDIENCE must be ...`, `KEYS_AUDIENCE must differ from ACCESS_AUDIENCE` |

With or without these lines, the store is told the rules of the page (`secrets_keys_apart`), so the staff bot never gets the token of a
bot that posts. A missing one gives `the credentials file lacks <name>`. A server without `ACCESS_ISSUER` has no page. On success the server says
`serving keys on http://127.0.0.1:<port>/keys`. It listens on 127.0.0.1 only, for the proxy.

## Rules

- The issuer and its signing keys are the connector's; the audience and the origin are the page's own.
- With a good `KEYS_DIR` the book is opened even when the page is off for another reason: keys set earlier stay in use, and a
  removed key does not come back from the credentials file.
- With any of the four lines but no usable book (damaged, unreadable, gone, directory refused, `KEYS_DIR` missing or bad) every name of
  the page's table has **no value, also when the credentials file has one**. One line says so. Without any of the lines the credentials
  file is used alone, as if this package did not exist.
- With a damaged or missing book the page is served and answers 503 for the list and every change until a restart with a good book.
- The server never starts a book by itself, not even in an empty directory: a lost book would look the same. A person asks for it with an
  empty file `keys.new` in `KEYS_DIR`. At the next start, only when there is no `keys.book`, an empty book is written, then `keys.new` is
  removed. A `keys.new` beside any `keys.book`, good, damaged or refused, is removed and has no effect: left lying, it would
  start an empty book when someone moves the damaged one away, and the credentials file's old value would be used again.
- The directory is held by `flock` while the server runs, so a second server on it has no page and no keys. `root_keys_end` gives it back
  before the lock on `--dir` is given back: whoever gets `--dir` next also gets the keys.
- The port is bound before the event log is opened, so a taken port never tells an address. `root_keys_clear` pushes an empty
  address when the page is off and the log still holds one, and nothing otherwise. A full log is asked again in later turns.
- `root_keys_end` closes the port and overwrites the driver's memory, which can hold part of a value.

## Limits

- `KEYS_DIR` and `--dir` are compared as text; a symbolic link from one into the other is not seen.
- Only the last part of `KEYS_DIR` is refused as a link; a link higher up in the path is followed.
- A `KEYS_*` line that has a `_HOSTS` line counts as missing.
- An older book that was put back is believed: a key replaced or removed since then is in use again.
- After a new book was started, a name without a row is answered from the credentials file again.
- `flock` does not reach a server on another machine that shares the directory over a network.

## Tests

`tests/rootkeys_lines_test.c`, `tests/rootkeys_seat_test.c` and `tests/rootkeys_lines_fuzz.c` here; the whole path in
`lib/sim/hostsim/tests` (`hostsim_keylines_test`, `hostsim_keylost_test`, `hostsim_keypage_test`), a real directory in
`lib/drv/root/tests/root_keydir_test.c`.
