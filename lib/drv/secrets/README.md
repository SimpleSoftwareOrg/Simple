# secrets: the secrets holder of the server

`lib/drv/secrets` holds every secret the server has: the values of the credentials file, each bound to the hosts it
may be sent to, and the values captured from outside answers (session tokens) in a second namespace. It emits and
reads no event and prints nothing: the stored log holds nothing secret, and this library is where a secret is kept
out of it. It also keeps the keys a person sets while the server runs, in a key book on disk ("The key book" below).
It is state that the root (`lib/drv/root`) and the HTTPS driver (`lib/drv/https`) use; it has no turn.

Contract: `plan/wave5/host.md` section 4.4 (`secrets.h` and its rules), 4.3 (the HTTPS driver: lookups, capture, the
echo check, "Short secrets"), 4.11 (`lib/fmt/cred`), 7.2 (the start), D24; rulings J2, J12, J13, Q8, BO (T547c). It depends on
`lib/fmt/credfile` (the file format, its limits and every refusal text), `lib/fmt/keybook` (the book, its file and the
rule table) and `lib/base` only.

## The header

`secrets.h` is the section's block byte for byte (the section now gives the merged header whole: include guard and
includes, the forward declaration `typedef struct secrets_store secrets;`, the layout of the store (`secrets_slot`,
`struct secrets_store`) and the `_Static_assert`s that tie `SECRETS_KEYS`, `SECRETS_NAME_MAX`, `SECRETS_VALUE_MAX` and
`SECRETS_HOSTS` to the `CREDFILE_*` values), with the one declaration T547b adds after `secrets_taken`:
`secrets_for_host_at`, and the one T547c adds after it: `secrets_taken_for_host`. The key book (posting keys, task s02) is
later than that section: the types and calls named `secrets_key...`, `secrets_book...` and `secrets_change`, and `keys`
at the end of the store. So are `secrets_held` and `secrets_held_at`.

## What it holds and for how long

| Part | Size | Holds | From | Until |
|---|---|---|---|---|
| `bytes` | 16,384 | the file's bytes as read (`CREDFILE_BYTES`) | `secrets_load` | the next `secrets_load` or `secrets_forget` |
| `index` | 1,168 | `credfile`'s index: offsets into `bytes` | `secrets_load` | as `bytes` |
| `slots` | 8 x 4,422 | captured values: name (64), host (253), value (4,096) and their lengths | `secrets_take` | replaced by a take of the same name and host, the next `secrets_load` or `secrets_forget` |
| `keys.book` | 69,936 | the key book: up to 32 keys, each with its previous value | `secrets_keys_open`, `secrets_key_change` | the next `secrets_load`, `secrets_keys_open` or `secrets_forget` |
| `keys.draft`, `keys.file` | 69,936 and 69,848 | the changed book and its file bytes | inside one call | the end of the same call: zero between calls |

`sizeof(secrets)` is 262,720 bytes, the same for every file: the root declares one store `static`. Nothing is kept on
the stack or anywhere else; the library allocates nothing, has no writable static data and copies no value except
the captured value `secrets_take` is given and the key value `secrets_key_change` is given.

The club's file (section 4.4, "Keys of a file"): 4 local `ACCESS_*` keys, 12 secrets sent to a host each with a
host line, and 16 configuration values (`VIVA_TILL_TERMINALS`, `VIVA_SALES_FROM`, the six keys `ICASH_BAR_REGISTERS`,
`ICASH_DOOR_REGISTERS`, `ICASH_CARD_PAY_TYPES`, `ICASH_CASH_PAY_TYPES`, `ICASH_TIP_ITEMS`, `ICASH_RECEIPTS_FROM`, and
`D1_BRAND_1` to `D1_BRAND_8`): 4 + 12 + 16 = 32 values and 12 host lines, 44 keys of 96. The arithmetic holds; the
section's words "six `ICASH_*` registers, pay types, tip items and start date" mean six keys in all, not nine. The
club needs the fixed 262,720 bytes and a file of at most 16,384 bytes (test `the_club_file_holds_44_keys_with_52_to_spare`).

## The interface

| Call | Result |
|---|---|
| `secrets_load(store, dir, file, why)` | Forgets the whole store first (file and captured values), then reads `file` from the port `dir` with one `read_all` into `bytes` and parses it with `credfile_parse`. `SECRETS_OK`: loaded; `why` gets one line per short secret (below). `SECRETS_E_UNREAD`: unreadable, so a later call can work; `SECRETS_E_FILE`: too large or refused; for both `why` gets the text and the store is forgotten again. `SECRETS_E_ARG`: NULL `store` (nothing touched), or NULL `why`, a port without `read_all`, a NULL name with a length (the store is forgotten) |
| `secrets_local(store, name)` | The value of `name` when it is a secret of the file with **no** host line: the values the host uses itself (`ACCESS_*`) and configuration. Else `{NULL, 0}` |
| `secrets_for_host(store, name, host)` | The value of `name` only when its host line names `host` (the rule below). Else `{NULL, 0}` |
| `secrets_take(store, name, host, value)` | Stores a captured `value` under `name` for `host`. `SECRETS_OK`; `SECRETS_E_FULL` (8 other name and host pairs held: nothing changes); `SECRETS_E_TOO_LONG` (name over 64, host over 253, value over 4,096 bytes); `SECRETS_E_ARG` (NULL store, an empty or NULL view, a host byte outside 0x21 to 0x7E, or a name, host or value that lies inside the store). A failed take changes nothing, also the value it would have replaced |
| `secrets_taken(store, name, host)` | The value captured under `name` from `host`, else `{NULL, 0}`; passages never widen it |
| `secrets_taken_for_host(store, name, host)` | The captured value under `name` that may be sent to `host` (T547c, ruling BO): the value taken from `host` itself if held; else, when a passage of the file names `host` as a further host, the value under `name` taken from that passage's taking host; else `{NULL, 0}` (also for a NULL store, a NULL view with a length, an empty host). It never gives a configured secret |
| `secrets_for_host_at(store, host, position)` | The `position`-th secret held for `host` (T547b, ruling X2): first the configured secrets whose host line names `host`, in the file order of their own lines (not of their host lines), then the captured values `secrets_taken_for_host` can give for `host` (taken from `host`, and taken from its giving host under a name not also taken from `host`), in slot order. `{NULL, 0}` at the count and past it, for a NULL store, an empty or NULL host. The host is compared exactly as `secrets_for_host` and `secrets_taken` compare it (the next section); a secret without a host line is never visited |
| `secrets_held_at(store, host, position)` | The same walk with names: `value` is what `secrets_for_host_at` gives, `name` the name of its line or of its row in the book. A captured value has no name here (`{NULL, 0}`), so no list of names can match it |
| `secrets_forget(store)` | Zeroes the whole store (`credfile_forget` for the index, then every byte). NULL does nothing |
| `secrets_keys_open(store, config, why)` | Opens the key book; call it after `secrets_load`, which closes it. See "The key book" |
| `secrets_keys_keep(store)` | Writes the open book as it is, also an empty one; false when no book is open or the write failed |
| `secrets_keys_shut(store, rules, count)` | Closes the book for good: every name of the table answers nothing until the next `secrets_load`. False for a bad table |
| `secrets_keys_apart(store, rules, count)` | Tells the store the rules of the program also when it has no key book, for the rule of the staff bot below. A bad table counts as none. `secrets_load` forgets it: call it after |
| `secrets_key_change(store, change, facts)` | Sets, brings back, removes or renews one key: on disk first, then in memory |
| `secrets_key_change_if(store, change, gate, facts)` | The same, but `gate` sees the new facts before the file is written and can stop the change |
| `secrets_key_facts(store, number, facts)` | What is known of a key, without its value |

Every returned value is a view into the store, valid until the next `secrets_load`, `secrets_take`, `secrets_forget`,
`secrets_keys_open` or `secrets_key_change`. A name is matched byte for byte. Lookups on a store never loaded, after a failed load or after a
forget give `{NULL, 0}`.

## Walking every secret held for a host

With an open key book the walk is: configured secrets whose name has no row in the book, then the book's values for the
host in the order of the rule table, then the taken values. So the echo check also finds a key from its first use on.

`secrets_held_at` (`secrets_for_host_at` with names) lets the HTTPS driver, its one caller, apply the shared-run rule of rulings X2 and AB1 to AB3
(`plan/wave5/host.md` 4.3, "Echo check"): before each exchange it calls `secrets_held_at(store, host, p)` for `p`
from 0 until the value is empty, with the request's host, and indexes every value it may fill for that host, except the
identifiers of `lib/drv/https/README.md`, with `cred_index_add` of `lib/fmt/cred`, beside the secret forms its fills marked; it seals the index, searches every byte
it would store with `cred_index_finds`, and wipes the index before its turn ends. It visits exactly the values
`secrets_for_host` and `secrets_taken_for_host` would give for that host, each once, as the same views into the store: a
configured value is found through `secrets_for_host` itself, a taken one by the slot test of `secrets_taken` (and, for a
value passed to the host, the giving host's slot whose name the host does not hold itself). The
driver builds the index before the exchange and takes nothing before the search, so no view outlives a
`secrets_take`. The bound: a file holds 96 keys and a secret sent to a host needs its own host line, so at most 48
configured secrets name one host (a passage is a key too); with the 8 slots, which a passage only lets a second host
see, that is at most 56 positions for a host without a key book (test `a_host_holds_at_most_56_secrets`). A book adds at
most 32, so **a host holds at most 88 secrets** (test `a_host_holds_at_most_88_secrets_with_a_full_book`). Each call scans
the index and the rule table from the start (at most 96 and 32 entries, each one lookup), so a whole walk costs at most
89 such scans; building and searching the driver's index dominates by far.

The driver's index takes `CRED_INDEX_WINDOWS` (163,840) windows, at most one for each byte. The most a host can bring: the
file's 16,384 bytes, the book's 32 x 1,024 = 32,768, the slots' 8 x 4,096 = 32,768, and the forms in the driver's outputs
of 2,048 + 8,192 + 16,384 (as `lib/fmt/cred`'s README counts them) and four header values of 128: 27,136. Together 109,056: it
fits, with 54,784 to spare (test `all_a_host_can_hold_fits_the_echo_index`).

## The host rule

A secret is given only to a host its host line names. Host lines (`<NAME>_HOSTS=<host>[,<host>]`, 1 to 4 hosts, each
lower case `a-z 0-9 . -` of 1 to 253 bytes with no `.` or `-` at either end) are `credfile`'s; a host line whose secret
is missing, a second host line for one secret, a fifth host, an empty, upper-case or malformed host, and a host given
twice in one line refuse the file. **A secret without a host line is never given to any host**: `secrets_for_host`
asks `credfile_hosts_of`, which gives no host for it, so no host can match; it is reachable only through
`secrets_local`, which the HTTPS driver never calls.

The asked host must equal a bound host exactly, with ASCII case ignored (only `A-Z` fold; bytes of 0x80 and above
never fold). For `DELTA_ID_HOSTS=delta.example`:

| Asked host | Given |
|---|---|
| `delta.example`, `DELTA.Example` | yes |
| `delta.example.` (trailing dot), `.delta.example` | no |
| `delta.example:443`, `https://delta.example`, `delta.example/`, `user@delta.example` | no |
| `x.delta.example` (subdomain), `example` (parent), `delta.exampl` | no |
| empty, or a NULL view | no |
| a host of 254 bytes or more (no bound host is longer than 253) | no |
| a host with a NUL, a control byte, a space or 0x7F | no |
| `bücher.example` in UTF-8 when `xn--bcher-kva.example` is bound | no; the A-label is given, in either case |

An internationalised name can only be bound as its A-label: a host line with a UTF-8 host refuses the file.

## The key book

A book is one file of a directory of its own (`lib/fmt/keybook`: layout, limits, damage check). Its keys are set while
the server runs. Every user asks this library at each use, so a new key is in the next request without a restart.
Without `secrets_keys_open` nothing here applies.

`secrets_keys_config`: the port of the keys directory, the file name, a random port, and the constant rule table (name,
hosts, form and number of each key, at most 32). The store keeps the ports, the name and the table by reference: they
must live as long as the store.

**Opening.** No file: an empty book in memory with a fresh random salt; nothing is written. A good file: its rows are used.
A file that cannot be read (`SECRETS_E_UNREAD`) or is damaged (`SECRETS_E_FILE`): `why` gets one text, and **every name of the table answers nothing**,
also when the credentials file has a value for it: a key that was removed on the page must not come back. Names outside the table are
answered as before. The server can run on. Each later change first reads the file again: it is refused while the file is bad, and works
once the file is gone or repaired. A bad file is never overwritten. After `secrets_keys_shut` the file is not read again; the
composition root uses it for every fault of the book, and decides itself whether an absent file may start a new book (`lib/drv/rootkeys`). Opening forgets the values taken from hosts of the table.

**Every account has a bot of its own.** While bot tokens of two accounts belong to the same bot, wherever they come from,
`secrets_for_host` gives only the one that comes first in the order `live`, `test`, `staff`, and nothing for the other one. A change through
the book is refused (`SECRETS_KEY_E_TWIN`); two equal ones in the credentials file do not stop the server. The withheld value is still
found by `secrets_for_host_at` and `secrets_held_at`, so an answer that repeats it is still scrubbed.
For a key that comes from elsewhere (`lib/drv/keystore`) the caller asks with the same table: `secrets_bot_beside(store, name, position)`
gives the rules of the bot tokens of the accounts that come first, `NULL` past the last, and `secrets_bot_yields(store, key, beside)` is true when an account that
comes first has the bot of `key`, in this store or as `beside`.

**Lookups.** A name that is in the table and has a row in the book is answered from the book alone: `secrets_for_host` only for
a host of its rule, `secrets_local` only when the rule has no host. A removed key keeps its row and answers nothing, even when
the credentials file has the name. A name without a row is answered from the credentials file. A row whose name is not in the
table is kept in the file and never given.

**Changes.** `secrets_change`: kind (`SET`, `BACK`, `REMOVE`, `RENEW`), rule number, value (only for set and renew, from outside the
store), person, UTC seconds. The order: check, change a second copy of the book, ask the gate if there is one, write the copy with one
`replace` (mode 0600), exchange it in memory, forget every value taken from a host of the rule (it was fetched with the old key), wipe the copy.
A renewal is a set by the server (source 2). It is refused when the name answers no value now, so it cannot bring back a
key that a person removed meanwhile.

| Result of a change | When |
|---|---|
| `SECRETS_KEY_OK` | on disk and in use; `facts` holds the new facts |
| `SECRETS_KEY_E_RULE` | no rule has the number |
| `SECRETS_KEY_E_FORM` | the value does not have the form of the rule |
| `SECRETS_KEY_E_SAME` | the value is already current, or the key is already removed |
| `SECRETS_KEY_E_ABSENT` | nothing to bring back, to remove or to renew. A key that is only in the credentials file cannot be removed: set it first |
| `SECRETS_KEY_E_FULL` | 32 other rows (rows of unknown names count), or the change counter is at its end |
| `SECRETS_KEY_E_FILE` | the book cannot be used, or the write failed and the file still holds the old book |
| `SECRETS_KEY_E_TWIN` | bot tokens of two accounts would belong to the same bot (the part before `:`), also when one of them is only in the credentials file; nothing was written |
| `SECRETS_KEY_E_GATE` | the gate stopped the change; nothing was written |
| `SECRETS_KEY_E_UNSURE` | the write failed and it cannot be shown which book is on disk |
| `SECRETS_KEY_E_ARG` | NULL, no open book, an unknown kind, a value with back or remove, a value inside the store |

After any refusal but `SECRETS_KEY_E_UNSURE` every key is as before and `facts` is zero (`SECRETS_KEY_E_ARG` leaves it alone). One exception: a change that
finds a repaired file reads it, also when the change itself is then refused.

**Failed writes.** `replace` can fail after the new file is in place (the last fsync). So after any failure the file is read again:
- It holds the book in memory (or there never was a file): `SECRETS_KEY_E_FILE`, the old key stays.
- It holds exactly that book with this change: the change is done, `SECRETS_KEY_OK`. A removed key is out of use at once.
- Anything else, or it cannot be read: `SECRETS_KEY_E_UNSURE`. The key answers nothing, not even from the credentials file, and its
  values are wiped from memory. The other keys stay in use. Facts and changes are refused with `SECRETS_KEY_E_FILE` until the book is
  opened again; the file is not read before that, so a foreign or empty book can never replace the one in memory.

A power cut after a failed last fsync can still bring the old file back.

**Crashes.** The file is the old book or the new one, never a mix. A crash can also
leave the port's temporary file with the values beside the book, in the same private directory; the next change overwrites it.

`secrets_key_facts` gives set or not, has previous, source, person, time, change number and fingerprint. `SECRETS_KEY_E_ABSENT`: no row;
`SECRETS_KEY_E_RULE`, `SECRETS_KEY_E_FILE` and `SECRETS_KEY_E_ARG` as above. A removed key has a row: `SECRETS_KEY_OK` with `set` false.

A book value under the echo check's minimum ("Short secrets") is not searched for in answers and is not named
anywhere: only a rule of form 2 (a number) or 4 (a short secret) allows one.

## The two namespaces

Loaded secrets answer `secrets_local` and `secrets_for_host`; captured values answer `secrets_taken` only. Neither ever
answers for the other, so a captured name never shadows a loaded one, even when it is spelled the same (the HTTPS
driver's lookup passes `cred`'s `taken` flag and calls one or the other). A captured value is bound to the host it was
taken from, compared as above (ASCII case ignored), and to the hosts a passage of the file names for that host, and to
nothing else. The name is the capture rule's field path (`access_token`, `data.session_id`).

## Passages (ruling BO, T547c)

A value captured from host H goes to host G only when the credentials file holds a passage naming H first and G after
it: `<LABEL>_TAKEN_HOSTS=<H>,<G>[,<G2>[,<G3>]]` where `<LABEL>_TAKEN` is not a secret of the file (`credfile`'s README,
"Passages"). For example `VENDOR_TAKEN_HOSTS=login.example,api.example`: a token captured from `login.example` may be the
bearer of calls to `api.example`. Without such a line every captured value goes to its own host alone, as before.

- **Per taking host, one way**: every value taken from H may go to the further hosts; nothing taken from G goes to H
  unless a second passage says so. No chains: a passage is read only from the host a value was taken from.
- **Exact hosts**: the slot's host (stored as captured) must equal H, and the asked host one of the further hosts,
  compared as in "The host rule" (ASCII case ignored, nothing else). A one-host passage changes nothing.
- **The own host first**: `secrets_taken_for_host(name, G)` gives the value under `name` taken from G if held, else the
  one taken from G's giving host. The file has at most one giving host per host (`credfile` refuses two passages to one
  host and two passages from one host), so no answer depends on the order of the takes.
- **The namespaces stay**: a passage widens nothing for a configured secret (`secrets_for_host` never reads one), and a
  captured value never answers `secrets_for_host` or `secrets_local`, nor a configured one `secrets_taken_for_host`.
- **Lifetime**: passages are entries of the loaded file; a load or a forget drops them with the values.
- No memory is added: passages are views into the file's bytes, read through `credfile_passage_at` at each lookup (at
  most 96 entries and 4 hosts each).

Capacity is 8 name and host pairs (`SECRETS_TAKEN`). A take of a pair already held replaces its value (the slot is
zeroed first, then written; the host is stored as given). A take of a new pair uses the first free slot, and with
none free is `SECRETS_E_FULL`: nothing is evicted. Slots are freed only by `secrets_load` and `secrets_forget`.
Captured values live in memory only: after a restart a codec finds its session missing and logs in again.

## Short secrets

A secret that has a host line and is shorter than the echo check's minimum (4.3: 8 bytes; 10 when every byte is a hex
digit; 12 when every byte is a decimal digit) is loaded, not refused. `secrets_load` appends one line per such key
to `why` on success, in file order:

`the secret <NAME> is shorter than the echo check's minimum; answers are not searched for it` and a line feed.

The root prints each line after `<program>: `. The line holds the name and never a byte of the value. Values without
a host line are never sent, so they are not named however short. A line that does not fit in `why` is left out whole
and `why`'s overflow flag is set; the file stays loaded. 48 lines of 64-byte names need 7,200 bytes.

## Every result and text

| Case | Result | `why` |
|---|---|---|
| loaded | `SECRETS_OK` | empty, or the short-secret lines |
| the file is missing or unreadable, or its name is not a valid kfs name | `SECRETS_E_UNREAD` | `cannot read the credentials file` |
| larger than 16,384 bytes (`read_all` says `TOO_BIG`, or claims more than it was given room for) | `SECRETS_E_FILE` | `the credentials file is larger than 16384 bytes` |
| a refused line or binding | `SECRETS_E_FILE` | `credfile`'s text: `the credentials file is invalid at line N: ...` (its README, "Refusal texts") |
| bad arguments | `SECRETS_E_ARG` | nothing |
| the key book is missing or good | `SECRETS_OK` | nothing |
| the key book cannot be read | `SECRETS_E_FILE` | `cannot read the key book` |
| the key book has another size, version or sum, or impossible rows | `SECRETS_E_FILE` | `the key book is damaged or of another version; its keys are not used and none can be changed` |
| no file, and the random port failed | `SECRETS_E_FILE` | `no random bytes for a new key book` |

Every text names at most a line number and a key, never a value. The library itself logs and prints nothing.

## What is zeroed, and when

- `secrets_load`: the whole store before it reads, and the whole store again on any refusal or read failure, so a
  partial read (`E_IO` leaves a prefix in `bytes`) and a refused file leave nothing; after a successful load every byte
  past the file and every slot is zero.
- `secrets_take`: the slot it writes, before it writes.
- `secrets_forget`: the whole store, the key book included.
- `secrets_keys_open`: everything of the key book before it reads; the file bytes after it read. A refused book is empty.
- `secrets_key_change`: the copy and the file bytes before it returns, whatever the result; a replaced value stays only as the
  row's previous value; the slots it forgets. The caller wipes its own buffer.

A value of the credentials file that a key of the book hides stays in `bytes` until the next load.

Wipes go through `secrets_wipe`, a store loop through a `volatile unsigned char *` (as `lib/fmt/pct` does in T538c):
every store through a volatile lvalue is an observable side effect the compiler may not remove (C17 5.1.2.3).
`mbedtls_platform_zeroize` is not used: this package does not use mbedTLS itself (`lib/fmt/keybook` does). The
file's bytes are read straight into the store, so there is no other buffer to
wipe; the port's own buffers are the port's (the production `posix_fs` reads straight into the given buffer).

## What the callers must do

The root:
- calls `secrets_load` before any file is opened or call made (7.2), prints `<program>: ` and `why` for a refusal and
  exits 1 (the server fails closed without its file), and prints each short-secret line after `<program>: `;
- gives `why` room for the longest refusal text and the short-secret lines (8 KiB is enough) and checks its overflow;
- calls `secrets_forget` before it exits, on every path;
- with a key book, calls `secrets_keys_open` after `secrets_load`, prints `why` and **runs on** when it is refused, and calls
  `secrets_keys_shut` when it was told of a key book and cannot open it.

The HTTPS driver:
- looks up a value with `secrets_for_host` or `secrets_taken_for_host` for the request's own host, and with nothing
  else;
- captures with `secrets_take` under the host the answer came from, only after the echo check passed;
- never calls `secrets_local`, which gives values that must never leave the host.

Neither ever copies a secret out of the view it is handed (the fill writes into its work area and zeroes it), ever puts
a secret, a part of one or a property of one (its length, its alphabet) into an event or an operator line, or holds a
view across a `secrets_take`, `secrets_load` or `secrets_forget`.

## Tests

- `secrets_load_test`: loading, every class of refusal with `credfile`'s text, arguments, the short-secret lines
  (`short_secret_loads_and_is_named`, the three minimums one below and at each, against `CRED_ECHO_*`), the club's
  file shape, the store size.
- `secrets_hosts_test`: every secret of a fixture against every host of a list (the lookup gives the value exactly
  when a host line binds it), and one named test per host case of the table above; two secrets with one name, a host
  line without its secret, a repeated host line, four hosts and a fifth.
- `secrets_taken_test`: the namespaces, host binding, 8 slots and a ninth, replacement, every limit at and one past,
  refused arguments, values from inside the store.
- `secrets_walk_test`: the order and contents of the walk for each host of a fixture (secrets bound to two hosts, a
  local `ACCESS_*` key and a configuration value never visited, taken values after configured ones), the walk equal to
  the views the lookups give for every host of the fixture against a model built in the test, positions past the end,
  every walked view inside the store, a NULL store.
- `secrets_walk_change_test`: the host comparison of the lookups (case, empty, NULL, 253 and 254 bytes, control and NUL
  bytes, a trailing dot, a port), a take and a load changing the walk, a replaced taken value walked with its new value,
  nothing walked after a forget, a refused file or a missing one, and 48 configured plus 8 taken values for one host.
- `secrets_passage_test` (BO3): a taken value reaches a host the file names and no other (case, trailing dot, subdomain,
  port, empty and NULL views); one way; a configured secret gains no host and the namespaces stay; a reload, a forget
  and a refused file drop passages and values; the walk at the second host lists the passed value; the own host first;
  no chains; the two load refusals.
- `secrets_passage_limits_test`: a file without passages behaves as before (the merged tests' files, 8 takes and a
  replacement: `secrets_taken_for_host` equals `secrets_taken` for every name and host, the walk lists exactly the own
  slots); the taking host matched exactly; a passage to the taking host itself; 12 passages of four 253-byte hosts in
  96 keys with 8 takes (one of a 64-byte name and a 4,096-byte value), a ninth `E_FULL`, a 97th key refused; the same
  takes in two orders give the same answers and walks.
- `secrets_wipe_test`: the whole store scanned for every fixture value after a failed load, a refused file, a too
  large file, a reload, a replacement and a forget; every returned text scanned for the values.
- `secrets_book_test`: file value, book value, back, removed for one name; hosts of the rule; a local rule; unknown rows; no
  open; facts; renewal; every refusal; bad arguments.
- `secrets_book_walk_test`: the walk equal to the lookups with and without hidden values, its order, the values taken from
  the rule's hosts gone after each kind of change and the others kept, 88 secrets for one host.
- `secrets_book_disk_test`: every write failure and a crash at each step (`CRASH` and `DIE` 1 to 4) with and without an old book,
  memory equal to the file after a reopen; file mode and step count; missing, short, long, damaged, unreadable and
  repaired files; no random bytes; a shut table; an empty book kept on purpose.
- `secrets_book_wipe_test`: the whole store scanned after each change, refusal, reopen, load and forget.
- `secrets_fuzz`: file bytes and a script of lookups, takes, forgets and reloads. After every load it checks the store
  against a model built by its own parser of the documented format (`tests/secrets_fuzz_model.c`): every lookup on
  names and hosts drawn from the file and variants of them (upper case, trailing dot, port, subdomain, one byte short)
  agrees with the model, and every take and captured lookup agrees with a model of the slots. For each host of the pools, after every load, take
  and lookup step, the walk `secrets_for_host_at` gives the views the model allows for that host, in its order (a
  configured value at the same offset in the store as in the file, a taken value with the same bytes), then empty, at
  most 62 of them, and nothing at position 65,535. `secrets_taken_for_host` agrees with the model's passages for every
  pair, and after each take for the taken name at the first 96 pooled hosts and, with the walk, at every host a passage
  names; after each accepted load the model finds no two
  passages sharing a taking or a further host; at the end of each case the slots are taken again in reverse order into
  a second store loaded from the same file, which must give the same answers and walk lengths. A refused load must leave
  the whole store zero, which holds no run of a value's bytes (a value of NUL bytes aside, as zero is what a wipe
  writes).

  The script also sets, brings back, removes and renews keys of a fixed table whose names meet those of the files, lets
  writes fail, damages, repairs and removes the book's file and opens it (`tests/secrets_fuzz_book.c`, at most 6 such steps
  a case); results, lookups, walks and facts agree with a model of the book, and the copies are zero after each step.

The load and the key book run over `lib/sim/simfs`. `simfs` cannot
fail a read with partial output, and a faulting kfs fake needs a five-parameter `read_all`, over the limit of four;
the partial-read path is the same code as every other read failure (forget the whole store), which the tests cover.

Repeatable fuzz run: `setarch -R <secrets_fuzz__bin> -seed=1 -runs=200000 -reload=0`.
