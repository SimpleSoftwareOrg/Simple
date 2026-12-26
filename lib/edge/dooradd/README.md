# lib/edge/dooradd

How a person gets a passkey, in exactly one of three ways. **A mail address alone never opens anything.** Pure like `lib/edge/doorsign`,
whose `doortalk.h` it uses: a request body goes in, an answer body and the events of **one** step come out; all memory is the caller's.

| Way | What opens it | Who comes in |
|---|---|---|
| code | an address of the owners' list **and** the one-time code that the machine itself shows | the first owner; after a `rescue` the owner who lost all passkeys |
| invitation | the 32 random bytes behind the `#` of a link that an owner made for one mail address | a member, never an owner, also when the address is on the owners' list |
| second | the yes of the person to the act *new passkey*, given with a passkey they have | the same person, who is signed in |

Names and addresses leave only sealed; the driver holds the keys. A code or a link is in no event: of an invitation only its SHA-256, of a code
nothing.

## What the driver gives

| Part of | Content |
|---|---|
| `setup` | `address` (`rpId`); our one `origin`, at most 300 bytes; the six states; `numbers`, **the same one** that `doorsign` gets; `seals` |
| `seals.seal` | seals a text with the key that the label names. It makes and syncs that key first when there is none, and writes its version into the label |
| `seals.open` | opens a sealed text of a state |
| `seals.marks` | the digest of an address with each key of the digests that is there, one or two, each with its number |
| `request` | as in `doorsign`: the body, the 32 bytes of the second cookie, 32 **new** random bytes for every call, the time, who is signed in |
| `memory` | 86,384 bytes, zero at the start, one for the program and not that of `doorsign`, never stored: the open challenges, the code, the numbers given, what was used up. `result` is new after each call |

After each call the work space with body, address and link in it is zero again; the code, its address and `result` stay.

## A code

`dooradd_code_make` gives 8 signs of `23456789ABCDEFGHJKLMNPQRSTUVWXYZ` (40 bits). It lives 10 minutes and works once. **Five wrong tries in
all end it, whoever makes them.** A new code ends the older one. A wrong try is a begin with the way `code` whose code or address does not fit.
Small letters count as large ones. While a code is alive and the digest of a whole address cannot be made (no key of the digests), the answer
is 503 whatever the signs are, and no try is counted.

- Without `rescue`: refused (`DOORADD_HAS_AN_OWNER`) when an owner has a passkey, or came in by a code since the start.
- With `rescue`: only for an address of the list whose person is here as an owner, else `DOORADD_NO_SUCH_OWNER`. The code is good for this address
  alone. When it is used, all older passkeys of the person are removed in the same step, and the module `passkeys` ends their sessions.
- While an owner is here without any passkey, a code opens the door for this owner only and never for another address of the list.
- No time, no random bytes, or for a rescue no key of the digests: `DOORADD_NOT_NOW`.

## An invitation

`dooradd_invite` takes `{"address","name"}`; `name` may be missing and has at most 128 bytes. Only an owner may do it. The address must be whole:
5 to 254 ASCII signs without a blank and without `<>(),;:"\[]`, one `@` with something before it, and behind it a dot that is not at an edge. It gives `members.invite_made`, good for 7 days and once, and
answers `{"link":"ORIGIN/door/add#CODE"}`. At most 32 are open; the next one for the same address takes the place of the older one, which the module
`members` ends.

## Begin

| Body | Good when |
|---|---|
| `{"way":"code","address","code"}` | the code is alive and fits, and the address is on the owners' list |
| `{"way":"invite","code"}` | an open invitation has the SHA-256 of these bytes, and its address is nobody's here |
| `{"way":"second"}` | signed in, with one to seven passkeys. The answer is `{"act":"N"}` when the question is open already. Else there is one event `acts.asked`; the driver stores it and calls `dooradd_act_told` with its number for the same answer |
| `{"way":"second","act":N}` | this act is the question of this person, asked here, and has their yes in the state (`acts.accepted`, never `acts.agreed`), for 10 minutes, not used yet |

A good begin answers `challenge`, `rpId`, `user` (`id`: the number of the person in 4 bytes; `name`: for a code the address as it was
typed; for the two other ways the name from the invitation, else the address) and `exclude`, the passkeys they have (empty for a rescue, which
removes them). A new person gets their number here. A challenge is good for 5 minutes, once, and for one browser.

## Finish

`{"id","clientData","authData","name"}`, `name` of the device with 1 to 40 bytes. The challenge is taken out first, whatever comes after. Then the
passkey is checked (`passkeycheck_new`), then the way once more: the same code still alive, the invitation or the yes still good and unused, the same
address as at the begin, and the rules of `members` and `passkeys` still allow it. **When a finish is refused or a text cannot be sealed, no code,
invitation or yes is used up**, only the challenge.

| Way | Events, in this order |
|---|---|
| code | `members.person_added` when the person is new, `members.owner_accepted` when they are no owner yet, `passkeys.added`, `passkeys.session_opened` |
| rescue | `passkeys.removed` for each older one, `passkeys.added`, `passkeys.session_opened` |
| invitation | `members.person_added`, `passkeys.added`, `passkeys.session_opened`; the module `members` ends the invitation |
| second | `passkeys.added`, `acts.ended` (*done*); no new session |

## Status

| Status | Meaning |
|---|---|
| 200 | good |
| 400 | refused, `{}` for every reason |
| 401 | an invitation or a second passkey, but nobody is signed in |
| 403 | may not; `text` says why |
| 404 | at a begin: the act is not there, not agreed, over or used |
| 409 | the invited address belongs to somebody who is here; at a finish: a person who began later came in first, so the number is gone. Begin again, the code or the link is still good |
| 429 | 32 invitations or 64 challenges are open, or the acts are full |
| 503 | no time, no random bytes, no key, no place |

There is no event for a refused try.

## What the driver has to do

- Call `dooradd_code_make` only for its local socket, and never write a code or a link into a log.
- Limit how often one source may ask: five tries of a stranger end a code.
- Store the events of a call as one step before it answers, and have them in the states **before the next call**. When it cannot, the program
  starts again. What was used up and the numbers given are remembered here as well, so a state that is late never lets a code, an invitation or a yes
  work twice.
- Destroy the key of an invitation that ended. Wipe `random`, the body, `signs`, `answer` and `token`. One call at a time.

## Tests

`dooradd_code_test`, `dooradd_invite_test`, `dooradd_join_test`, `dooradd_second_test`, `dooradd_secret_test`; the phones come from
`lib/sim/passkeysim`. The kit checks every event with `lib/rt/evcat` and asks the rules of the catalogs before it takes one into the states.
`dooradd_fuzz` starts empty, with an owner, with an open invitation or with a yes, also one minute before their end, and mixes all steps beside a small model, with steps in time of
minutes and of days: no code, link or yes works twice or after its end, and no code, link, name or address is in an event.

Not here: HTTP, showing the code, sending the link (the owner does), ending sessions and invitations (the modules do).
