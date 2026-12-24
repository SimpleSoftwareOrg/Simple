# lib/fmt/passkeydata

Reads the two kinds of bytes that a browser hands over after a touch of a passkey (WebAuthn Level 3). Pure: no
allocation, no writable static data. The result points into memory of the caller. Nothing is judged here: neither a
value, nor a flag, nor a signature. After a refusal the struct is all zero.

## Device data (`authData`): `passkeydata_device_read`

| Bytes | Field |
|---:|---|
| 32 | `address_hash` |
| 1 | `flags`: `PASSKEYDATA_PRESENT`, `VERIFIED`, `MAY_BACK_UP`, `BACKED_UP`, `NEW_KEY`, `MORE`; the other two bits are kept |
| 4 | `counter`, big-endian |
| 16, 2, 0 to 1,023, 77 | only with `NEW_KEY`: `model`, the length of the id, `id`, the public key (`x`, `y`) |

- Without `NEW_KEY` these pointers are NULL.
- The public key has one form: the 77 bytes of an ES256 key with its fields in the fixed order. Any other form is
  `PASSKEYDATA_E_KEY_FORM`, so there is no general CBOR reader. Whether the point is on the curve is for
  `lib/io/es256`.
- Bytes behind it must be there when `MORE` is set, and must not be there without it. They are not read.
- A wrong length, or an id of more than 1,023 bytes, is `PASSKEYDATA_E_SIZE`.

## Client data (JSON): `passkeydata_client_read`

At most 1,024 bytes, read with `lib/fmt/jpull`. The caller lends `PASSKEYDATA_SCRATCH_BYTES`. The four strings stand
there, decoded: the result is good until the scratch is used again, so two results need two of them. The text may go.

- `type`, `challenge`, `origin` must be there (`PASSKEYDATA_E_MISSING`). `crossOrigin` is false when it is missing;
  `top_origin.ptr` is NULL when `topOrigin` is missing.
- One of these five given twice is `PASSKEYDATA_E_TWICE`, also when one of the two names is written with an escape.
- A wrong type is `PASSKEYDATA_E_VALUE`.
- Escapes are decoded in all four strings. Google Play services on Android was seen to write
  `"https:\/\/door.example"`. A signature is over the text as it came, not over the decoded strings.
- Unknown keys are passed over, whatever is in them, also when they come twice.
- `challenge` stays text. It is strict base64url: no other sign, no padding, no spare bit (`PASSKEYDATA_E_BASE64`).
  `claims_decode` of `lib/fmt/claims` turns it, and any other base64url field of a request, into bytes.

## Tests

`tests/examples.c` holds what the browser sends in the ten ES256 examples of chapter 16 of WebAuthn Level 3, for each
a new key and a sign-in, made from the seeds that the chapter gives.
