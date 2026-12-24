# passkeys

`passkeys.book` is the pure module that knows which passkey belongs to whom and which devices are signed in. It folds what the
sign-in pages have checked already, ends sessions, and forgets a lost phone in the step that removes its passkey. The events and the types of
the lists are those of `catalog`; the rules for whoever writes an event are in `catalog/passkeys_rules.h`.

| Part | Content |
|---|---|
| descriptor | `passkeys_module`; state `passkeys_state` (643,096 bytes), scratch one list of sessions (28,680) |
| `passkeys.keys` | from `added`, `used`, `refused`, `removed` |
| `passkeys.sessions` | from `session_opened`, `session_kept`, `session_ended` |
| `passkeys.clock` | the second for which the clock is asked, from `clock.tick`, `clock.wake`, `rt.started` |
| slots | the seven of the catalog in their order, `members.person_removed`, `clock.tick`, `clock.wake` |

## What it says

| On | It writes |
|---|---|
| `passkeys.removed` | `session_ended` (*its passkey is gone*) for each session of this passkey |
| `members.person_removed` | `session_ended` (*its person is gone*) for each session, then `passkeys.removed` for each passkey |
| `passkeys.session_opened` | `session_ended` (*pushed out*) for the person's own oldest, when it is their 17th or all 512 are taken; `session_ended` (*its passkey is gone*) for the new one, when its passkey is not there or belongs to another person |
| `clock.tick` | `session_ended` (*late*) for what is over, 64 at a tick, the rest a second later |

It asks for the clock at the end of the session that ends first, at least once an hour while somebody is signed in.

## Rules

- A session ends 30 days after its last use, at exactly that time. An end that lies further away is cut to 30 days. `session_kept` only
  moves the end forward, and never for a session that is over.
- With an unknown time nobody is signed in, kept or ended.
- When all 512 sessions are taken, somebody without one gets none: nobody else's session is ended. The event then changes nothing, so
  the writer asks `passkeys_may_open` first.
- An added passkey changes nothing when its id or its number is known, when the person has 8, when 512 are there, or when it names a touch
  without an act. Its number is used up all the same.
- **The last passkey of a person stays** when it is removed by hand, also when nobody asked `passkeys_may_remove`. The rule for the last two of
  an owner can only be asked: who is an owner stands in `members`. A rescue and the end of a person remove every one.
- `counter` and the last use only move forward.
- Refusals are added up for each passkey and for one day (UTC); the first of a new day begins again. Those of an unknown passkey (`key` 0) are not
  counted here. With an unknown time they go to the day that is there.

## Tests

`passkeys_keys_test`, `passkeys_sessions_test` and `passkeys_gone_test` have one test for each rule above. `passkeys_wake_test` holds the clock to the
rules of `lib/rt/evtest`. `passkeys_fuzz` mixes all nine events and checks after each run: no list over its limits, no id and no number twice,
each session with a passkey of its own person, and the same lists after a refold.
