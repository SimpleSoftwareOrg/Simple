# lib/edge/passkeycheck

Decides whether a touch of a passkey is good (`passkeycheck_touch`) and whether a new passkey may be stored
(`passkeycheck_new`), after WebAuthn Level 3, sections 7.2 and 7.1. No clock, no random numbers, nothing kept. The bytes
are read by `lib/fmt/passkeydata`, the signature is checked by `lib/io/es256`; as with that one, not for two threads.

The caller gives the question (our address, our one origin, the 32 bytes of the challenge and, for a touch, the stored
passkey), the answer of the browser, and a `passkeycheck_work` (10,528 bytes). Finding the passkey by its id, and using
a challenge only once and in time, is the caller's work.

## The checks

In this order; the first one that fails gives the code. After a refusal the result is all zero.

| Code `PASSKEYCHECK_E_` | Refused | Touch | New |
|---|---|---|---|
| `ARG` | an argument is missing; the address or the origin of the question is empty | yes | yes |
| `CLIENT` | client data that `passkeydata` does not read | yes | yes |
| `TYPE` | not `webauthn.get`, for a new passkey not `webauthn.create` | yes | yes |
| `CHALLENGE` | not exactly our 32 bytes; the comparison always looks at all of them | yes | yes |
| `ORIGIN` | not our origin byte for byte: another port, one that only begins like ours | yes | yes |
| `FRAME` | `crossOrigin` is true, or there is any `topOrigin`, also ours or an empty one | yes | yes |
| `DEVICE` | device data that `passkeydata` does not read; more than 256 bytes of it in a touch; an id of more than 1,023 bytes | yes | yes |
| `KEY_FORM` | a public key that is not in the one form of ES256 | yes | yes |
| `ADDRESS` | not the SHA-256 of our address | yes | yes |
| `NOT_PRESENT` | nobody touched the device | yes | yes |
| `NOT_VERIFIED` | no finger, face or PIN; this is always asked for | yes | yes |
| `BACKUP` | *is backed up* without *may be backed up* | yes | yes |
| `BACKUP_CHANGED` | *may be backed up* is not as stored | yes | |
| `SIGNATURE` | the signature does not fit the stored key, the device data and the hash of the client data | yes | |
| `COUNTER` | the stored or the new counter is not zero, and the new one is not larger: perhaps a copied key | yes | |
| `NO_KEY` | the flag for a new key is missing | | yes |
| `ID` | an id of fewer than 16 bytes | | yes |
| `POINT` | the public key is no point of the curve; in a touch the stored one | yes | yes |
| `INTERNAL` | the cryptography failed for another reason (never seen in tests) | yes | yes |

In a touch `POINT` comes from the check of the signature, so before `COUNTER`.

**The code is for the event, never for the outside.** Whoever answers the browser gives one same answer for all of them.

## The result

- `passkeycheck_used`: the counter and the flags as the device sent them. The counter is to be stored.
- `passkeycheck_passkey`: what is to be stored of a new passkey, and what a later touch gets back as `stored`. `key_id`
  points into the device data of the answer. A proof of the device's maker is neither asked for nor read.

## Tests

`tests/examples.c` holds the ten ES256 examples of chapter 16 of the standard, each with a new key and a touch. Two are
made inside a foreign frame and are refused. The standard leaves it open whether the person must be verified, we do not:
of the other eight, 3 touches and 4 new passkeys pass as they are, and the rest is refused with `NOT_VERIFIED`. With
that one flag set, all eight new passkeys pass, and the touches come as far as the signature.

In `passkeycheck_touch_test` and `passkeycheck_client_test` the touches are signed in the test
(`tests/passkeycheck_kit.c`). So a refused touch has exactly one thing wrong, and its signature is good, except where
the signature or the stored key is what is tested. A new passkey has no signature. `passkeycheck_order_test` puts
several wrong things into one answer and shows which code comes first; it also leaves out the arguments one by one.
`passkeycheck_phone_test` lets the pretend phones of `lib/sim/passkeysim` make a passkey and use it.

`passkeycheck_fuzz` changes bytes of an example of the standard: only the unchanged touch passes. That the comparison
of the challenge takes the same time for every challenge is not measured.
