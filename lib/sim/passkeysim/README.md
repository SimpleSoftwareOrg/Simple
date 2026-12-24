# lib/sim/passkeysim

Pretend phones and hardware keys with passkeys, for tests: no real device, no browser. Never for product code: the
secrets come from a seed and lie open in the struct.

- `passkeysim_init(sim, seed)`: every random number comes from `lib/sim/simrng`, so the same calls after the same seed
  give the same bytes.
- `passkeysim_add(sim, kind, &device)`: up to 16 devices. `PASSKEYSIM_SYNCED`: the counter is always zero, both backup
  flags are set. `PASSKEYSIM_SINGLE`: the counter starts at 1 and goes up with each touch, no backup flag.
- `passkeysim_make(sim, device, request, answer)`: a new key for `request->address`, up to 8 on one device. The answer
  has no signature, as in a browser that is asked for no proof of the maker.
- `passkeysim_touch(sim, device, request, answer)`: signs the challenge with the key `request->id`, or with the newest
  key of the address when it is NULL.

The answer has the bytes that a browser gives: `id`, `client` (JSON), `device` (`authData`) and `signature` (DER over
`device` and the SHA-256 of `client`). `origin` goes into the JSON as it is, so give one without `"` and `\`.

## Faults

`request->fault` orders one fault for this one answer. Everything else in the answer is as it would have been, and the
signature is good for what was sent.

| Fault | What changes |
|---|---|
| `PASSKEYSIM_OTHER_ORIGIN` | the origin: `.other.example` stands behind it, so it still begins like ours |
| `PASSKEYSIM_OTHER_ADDRESS` | the hash of the address: it is the hash of something else |
| `PASSKEYSIM_NOT_VERIFIED` | the flag *person verified* is missing |
| `PASSKEYSIM_COUNTER_STILL` | the counter of the answer before; only a touch of a single device |
| `PASSKEYSIM_WRONG_BACKUP` | *is backed up* without *may be backed up* |
| `PASSKEYSIM_SIGNATURE_BIT` | the last bit of the signature; only a touch |
| `PASSKEYSIM_OLD_CHALLENGE` | the challenge of the request before, on this device |
| `PASSKEYSIM_FOREIGN_FRAME` | `crossOrigin` is true and there is a `topOrigin` |
| `PASSKEYSIM_NO_ANSWER` | nothing comes: `PASSKEYSIM_SILENT`, the answer is all zero, the counter stands |

A fault that would not show is refused with `PASSKEYSIM_E_FAULT` and does nothing: a test that orders it would prove
nothing.

## Memory

mbedTLS makes keys and signatures. Its memory is one static block in `src/passkeysim_curve.c`, so one call at a time. As
with `lib/io/es256`, its allocator refuses every request after the call until another package installs its own.
