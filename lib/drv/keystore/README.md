# keystore: one key at a time from OpenBao, and nothing left behind

`lib/drv/keystore` fetches one named key from an OpenBao server on the same machine, at the moment somebody needs it, and
tells the log when the state of the store changes. It cannot write, list or delete a key, and it cannot unlock the store.
No event, line or answer of it holds a value, a part of one, or its length.

**State of this package: the header is fixed, the code follows (#2110).** Without a store configured nothing here runs.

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

## The state, as an event

`keystore_state_of` is for operator lines only. Everybody else learns the state from one stored event. The driver asks the store and
pushes the event; modules fold it; a replay reads the log and asks nobody.

The event is a whole picture (`keystore_news`), so a fold replaces what it had: the time, the state and, for each key of
the rule table, `held` and `version`, at place `number - 1`.

- `KEYSTORE_IS_OPEN`, `KEYSTORE_IS_LOCKED`, `KEYSTORE_IS_AWAY` (not reachable, or it answers nonsense), `KEYSTORE_REFUSES_US`
  (open, but our sign-in does not count: a fault of the set-up, not of an owner; whoever waits may treat it as away).
- `held` is 0 (not known) for every key unless the state is open. While it is open: there, missing, or unusable (there, but at the
  last use it had not the form of its rule). A row without a rule is always 0.
- `version` counts up when a person replaces the key; 0 when there is none.

It is pushed

1. once after each start, as soon as the state is known;
2. when the state, a `held` or a `version` changes. Away is told only after two failed looks, so one slow answer is no news;
3. after a fetch that ended other than `OK` or `ABSENT`: once more when the next look is done, also when nothing changed. So
   whoever began to wait because of a request always hears of the store again.

The application gives the event: `keystore_events` has the system, the kind and a function that writes the picture into the
application's own payload. No name of a key, no address and no value is in the picture.

## How often it looks

The seal state needs no key and is asked every 10 s, every 5 s while the store is not open. The keys are looked at when the store
opens, after rule 3 and every 5 minutes. An application may bind one outlet to this driver: such an event means "somebody
is changing keys now", and for 10 minutes the keys are looked at every 10 s. Its payload is not read.
A look reads what the store says about a key (its version), never the value.
A look never waits: it goes one step in each turn of the loop.
