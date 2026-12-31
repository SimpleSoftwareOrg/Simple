# es256

Says whether a P-256 signature with SHA-256 (`ES256`, the kind that passkeys make) belongs to a public key and a
message. Public-key operation only, on the gate's vendored mbedTLS 3.6.7. No PSA call, no random generator, no clock.
Not thread-safe. A neighbour of `lib/io/rs256`.

## Key

`es256_key_set` takes the two coordinates, 32 bytes each, most significant byte first. `ES256_E_ARG`: a NULL.
`ES256_E_KEY`: not a point of the curve, a coordinate at or above the prime, or the zero point. The key changes only
on `ES256_OK`.

## Verify

The first match wins. `work->used` gets the bytes that were needed, 0 for the first two refusals.

| Result | When |
|---|---|
| `ES256_E_ARG` | a NULL: `key`, `work`, the bytes of `signature`; those of `message` or `work` with a size above 0 |
| `ES256_E_FORM` | the signature is not strict DER, see below |
| `ES256_E_MEMORY` | `work` is too small for the steps that ran |
| `ES256_E_KEY` | the key is not a point of the curve (a key that `es256_key_set` did not fill) |
| `ES256_E_BAD` | the signature does not belong to key and message; a number at or above the order of the group |
| `ES256_E_CRYPTO` | any other failure of mbedTLS (never seen in tests) |
| `ES256_OK` | the signature is good |

**Strict DER:** at most 72 bytes: one sequence of exactly two integers, no byte behind the end, no needless leading
zero, nothing negative, no zero, at most 32 bytes for each value. The second number may lie in either half of the
group, as WebAuthn asks for no half: from one good signature anybody can make a second one, so a signature is no name
for a message.

## Memory

`work` is a small heap for this one call. **The most it needed is 4,240 bytes**, for every example and for every input
of the fuzz target, which fails above it. `ES256_WORK_BYTES` is 8,192. A `work` that is not aligned to 16 loses the
bytes up to the next multiple of 16. `es256_key_set` needs 336 bytes and has them in
a room of the package itself.

mbedTLS has one allocator for the whole process. Both functions install the one of this package, and after the call it
refuses every request until another package installs its own. So neither may run between the connect and the close of
a `lib/io/tls_stream`, as with `rs256`. The one mutable static, `current_heap` in `src/es256_heap.c`, is there because
the allocator of mbedTLS gets no context.

## Tests

`tests/examples.c` holds the ten ES256 sign-ins of chapter 16 of WebAuthn Level 3: the public key of the printed
private key, `authenticatorData` with the SHA-256 of `clientDataJSON` behind it as the message, and the printed
signature.
