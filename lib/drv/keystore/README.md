# keystore: one key at a time from OpenBao, and nothing left behind

`lib/drv/keystore` fetches one named key from an OpenBao server on the same machine, at the moment somebody needs it, and
tells the log when the state of the store changes. It cannot write, list or delete a key, and it cannot unlock the store.
No event, line or answer of it holds a value, a part of one, or its length.

Without a store configured nothing here runs.

## Asking for a key (`keystore_fetch`)

Only `lib/drv/https` calls it, at the moment of a request (#2111). A name goes only to a host of its own row in the rule table
(`keybook_rule`: number, name, hosts, form); the store gives a value, never the permission to send it somewhere.

| Answer | Means | Request (`https_outcome`) |
|---|---|---|
| `KEYSTORE_OK` | the value is in the caller's buffer; the caller wipes it | goes out |
| `KEYSTORE_ABSENT` | the store is open and has no such key, or what lies there has not the form of its rule | no such key |
| `KEYSTORE_LOCKED` | the store says that it is sealed | locked |
| `KEYSTORE_REFUSED` | the store refuses our sign-in or our right to this name | away |
| `KEYSTORE_UNREACHABLE` | no connection, or no whole answer within the limit | away |
| `KEYSTORE_BAD_ANSWER` | an answer that is cut, too long or not what it should be | away |

`keystore_serves` says whether a name is a key of the store. Such a name comes from the store only: a line of the same name in
the credentials file is not used while a store is configured.

One fetch is a sign-in and one read, together at most `KEYSTORE_LIMIT_MS`. After a store that stayed silent, fetches answer
`KEYSTORE_UNREACHABLE` at once for `KEYSTORE_REST_MS`, so that a queue of requests does not hold the loop one limit after
another. A locked store answers at once.

Every answer but `KEYSTORE_OK` leaves the caller's buffer as it was, so a caller that knows only "a key" and "no key" is right with it. A
buffer that is too small for the value gets nothing and `KEYSTORE_BAD_ANSWER`.

**While a request has no outcome of its own for "locked" and "away" (#2112), all of these are "no such key" for it.** Then nothing is sent, the
channel stops, its post stays queued, and a person switches the channel on again. A new number would be worse: today's
channels read an outcome they do not know as "perhaps it was sent".

## The state, as an event

`keystore_state_of` is for operator lines only. Everybody else learns the state from one stored event. The driver asks the store and
pushes the event; modules fold it; a replay reads the log and asks nobody.

The event is a whole picture (`keystore_news`), so a fold replaces what it had: the time, the state and, for each key of
the rule table, `held` and `version`, at place `number - 1`.

- `KEYSTORE_IS_OPEN`, `KEYSTORE_IS_LOCKED`, `KEYSTORE_IS_AWAY` (not reachable, or it answers nonsense), `KEYSTORE_REFUSES_US`
  (open, but our sign-in does not count: a fault of the set-up, not of an owner; whoever waits may treat it as away).
- `held`, while the store is open: 1 there, 2 missing (no entry, an empty one, or its newest version was deleted), 3 unusable (there, but
  not in the form of its rule: it must be entered again), 4 refused (the store refuses our right to this one name, a gap in the
  set-up). It is 0, not known, for every key while the store is not open, and always for a number without a rule.
- `version` goes up when a person replaces the key. Nothing else that a person typed into the store is read.

It is pushed

1. once after each start, as soon as the state is known;
2. when the state, a `held` or a `version` changes. Away is told only after two failed looks, so one slow answer is no news;
3. after a fetch that ended other than `OK` or `ABSENT`: once more when the next look is done, also when nothing changed. So
   whoever began to wait because of a request always hears of the store again.

The application gives the event: `keystore_events` has the system, the kind and a function that writes the picture into the
application's own payload. No name of a key, no address and no value is in the picture.

## How it looks

A look asks the seal state, which needs no key: every 10 s, and every 5 s while the store is not open. The keys are part of the look when
the store opens, after rule 3, every 5 minutes, and every 30 s as long as a key of the table is not there, so that an owner who
comes back from the store sees the new key soon.

For a key the look asks for its version. Only for a version it has not judged yet it reads the value once, checks that it is there and has the
form of its rule, and wipes it. So the store's own log shows, beside one read for each use, one read for each key after a start or an
unlock and one after each change.

A look never waits: it goes on in each turn of the loop as far as it can, for at most 5 s in all. A fetch breaks a look off.

## Decisions

**A Unix socket, not a loopback port.** Its folder can be written by the store's user only. So nobody else on the machine can stand in for
the store while it is down and catch our sign-in, and the rights of the file say who may connect at all. On loopback every local
program could do both, or we would need certificates for a way that never leaves the machine.

**The sign-in.** AppRole: a role and a secret, from the credentials file that systemd hands to the program (`role`, `secret`: views, kept there
and nowhere here). They open nothing but the named keys, and only from this machine. The token is asked for anew for each fetch and
each look, is kept only until that ends, and is made by the role to die by itself after 60 s. A batch token, so the store writes
nothing to its disk for it. So there is no token to renew, to revoke or to find in the memory between two requests.

**A slow store.** A fetch waits, since the request it belongs to cannot go on without the key, but not longer than its limit, whatever the
store does. After that silence costs nothing for a while, see above.

**503.** OpenBao answers 503 when it is sealed, but not only then. So after a 503 the seal state is asked, and only a clear "sealed" is
`KEYSTORE_LOCKED`. A store that was never set up counts as locked.

## Memory

All of it is in `keystore`, declared static by the root. The driver itself allocates nothing. The key, the token, the sign-in and the answer lie in
`wire` and `token`; both are zeroed when a fetch or a look ends in any way, the ask as soon as it is sent and each piece of an answer
as soon as it is read. The HTTP parser and the JSON reader lie in `wire` too.

**The program has to bind its library functions at its start** (`LD_BIND_NOW=1` in its unit, or linked with `-z now`). Otherwise the first
call of a function that nobody called before goes through the loader, which saves the vector registers on the stack, and a copy of a
key that was just moved can still be in them. A run against a real store found a token there; bound at the start it found none, in
the whole memory of the process.

## Tests and a real store

`tests/made_store.c` plays the store: good, locked, silent, cut, too long, not JSON, one byte at a time and more. `keystore_nothing_test` searches
the driver, the stack and the log for eight bytes in a row of any key, token or sign-in after every one of these endings. `keystore_try` asks a real store
(`keystore_try SOCKET`; role, secret and orders on the standard input) and is for made-up keys only.

## Cost

One fetch, a sign-in and one read against a real OpenBao 2.7.4 on a Unix socket: about 200,000 instructions of the program (release, `instructions:u`,
the difference between 1,000 and 2,000 fetches), without what the kernel and the store do for it.

## Limits

- A value of at most 1,024 bytes, a token of at most 1,024, an answer of at most 256 KiB (custom metadata can be long; it is passed over).
- `role`, `secret` and the folder are letters, digits and `-`, at most 64. An entry has the name of its rule in lower case, with `-` for `_`.
- While the log is full an answer to a request and the picture can come in the other order. Who waits for the picture keeps a slow try of
  its own as a net.
- A version with a deletion time in the future counts as deleted.
