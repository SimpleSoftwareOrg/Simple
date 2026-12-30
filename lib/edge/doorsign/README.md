# lib/edge/doorsign

The two talks behind a touch of a passkey: asking for one (`doorsign_begin`) and judging what came back (`doorsign_finish`). Who
signs in gets a session. Who touches for an act leaves an `acts.agreed` that anybody with the public key can check again later
(`doorsign_proof_ok`). Pure: a request body goes in, an answer body and events come out; all memory is the caller's.

`doortalk.h` (target `:talk`) holds the parts that adding a passkey needs as well: a small JSON body, base64url, the table of open
challenges, the answer with its events, and opening a session. `doorsign.h` (target `:doorsign`) is the rest.

## What the driver gives

| Part of | Content |
|---|---|
| `setup` | `address` (`rpId`), our one `origin`, the states `rights`, `sessions` and `acts`; `words`, a function that gives for an act the asker in words and the lines `beside` (false: not now); `numbers`, **one** for the whole driver, so that no session number is given twice |
| `request` | `body`; `browser`, the 32 bytes of the second cookie; `random`, 32 **new** random bytes for every call; `now_us`, negative when the time is not known; `person`, who is signed in, 0 for nobody |
| `memory` | about 82 KB, zero at the start; `table` lives on, `result` is new after each call |

`result` has `status`, `answer` (always one JSON object), `events` in their order (**all of one call are one step**), `token` (43 signs
for the cookie `__Host-door`, empty when no session was opened) and `act` (0, or the act whose answer the driver has to wait for).

## Begin

`{"for":"signin"}` or `{"for":"act","act":N}`, nothing else, at most 8,192 bytes. The answer has `challenge`, `rpId`, `timeout` and
`allow` (empty for a sign-in, else the passkeys of the person), and for an act `text`, `beside`, `asker` and `until` (seconds since
1970). At most 16 lines `beside`; a line or an asker above 160 bytes becomes `?`. A begin writes no event.

A row of the table is good for 5 minutes, once, and for one browser. 64 are open at most: the oldest of the same browser goes first,
then new ones are refused. After a clock was set back a row is over instead of living longer.

**The challenge.** For a sign-in it is `random`. For an act it is the SHA-256 of 111 bytes: `act 1` (5), the number of the act (8,
largest byte first), its kind (2, the same), its `subject_digest` (32), the SHA-256 of its text (32), `random` (32). So a touch is
good for this act with this text and for no other.

## Finish

`{"id","clientData","authData","signature","user"}`, all base64url without `=`, only `user` may be empty. The first point that fails
decides:

1. The five strings and the client data can be read (reason 1). Until here the row stays.
2. The challenge is in the table, of this browser and in time (reason 5). **The row is taken out now**, whatever comes after.
3. The passkey is known (reason 2). For an act the person signed in now, the one who began and the one of the passkey are the same; the
   person is still a member; `user`, when given, is their number in 4 bytes, largest first (reason 3).
4. An act is still open, without a yes and not over: else 404 and no event. Its challenge is made again from the act **as it is stored now**.
5. `passkeycheck_touch`; its codes become the other reasons.

A good sign-in gives `passkeys.used` and `passkeys.session_opened`: the number is one above the highest of the state and of `numbers`,
the end is in 30 days, the token is `random`. A good touch for an act gives `passkeys.used` and `acts.agreed` with the reference and the
asking part of the stored act. **Status 200 means that the touch is good, not that the yes counts.**

## Status

| Status | Begin | Finish |
|---|---|---|
| 200 | the question | the touch is good |
| 400 | another body | refused, `{}`, one `passkeys.refused` |
| 401 | an act, but nobody is signed in | |
| 403 | may not agree; `text` says why | after `not_counted` 1; `text` |
| 404 | no such open act | the act is over, has its yes or is gone; after `not_counted` 2, 3, 4 |
| 409 | | after `not_counted` 5 |
| 429 | 64 challenges are open | |
| 503 | something is missing, no time, no words | the same, or no place for a session; after `not_counted` 6 |

The answer to the outside is the same for every reason; the reason is only in the event. `key` in it is 0 when the passkey is unknown
or the five strings could not be read. An unknown id is refused before any signature is checked, so it answers sooner than a known one.

## What the driver has to do

- Make the random bytes and the second cookie, and take requests only from our own page (`Origin`).
- Limit how often somebody may ask: a stranger with many cookies can fill the 64 places for 5 minutes.
- Add up refusals to one line a minute (`times`), and push the events of a call as one step before it answers.
- After a touch for an act wait for `acts.accepted` before it answers 200. For `acts.not_counted` it calls `doorsign_not_counted(why, result)`,
  which clears the result and sets status and answer. This package never writes one of these two.
- Send `next`; wipe `result.token`, `request.random` and the body afterwards.
- One call at a time: the check of the signature is not for two threads.

## The proof

`doorsign_proof_ok(act, key, proof, work)` needs no state: the act, the public key, our address and origin, and the four parts of
`acts.agreed`. `text` has to come from the stored `acts.asked`, the public key from a list the checker trusts itself. It does not say
whether the person might agree or whether the act was still open. A device shows no text of ours when it is touched: the proof says which
act was signed, and only an honest page makes sure that the person read it.

## Tests

`doortalk_body_test`, `doortalk_open_test`, `doortalk_result_test`, `doorsign_begin_test`, `doorsign_finish_test`, `doorsign_act_test`,
`doorsign_proof_test`; the touches come from `lib/sim/passkeysim`. `doorsign_fuzz` sends any body to a begin, and changes signs of a good
finish: only the unchanged one passes, and once.

What it does not do: HTTP, new passkeys, pages (`lib/view/doorpages`), whether a yes counts (the module `acts`).
