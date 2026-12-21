# lib/drv/hooks: the public webhook request decision

`lib/drv/hooks` is the pure decision layer of the public webhook endpoint described in
`docs/posting/reading.md` section "9a. The public webhook endpoint". It decides a request head, checks a signed
POST body, checks a subscribe handshake, writes the answer bytes and counts results. It allocates nothing, does no
I/O, holds no mutable static data and calls only `lib/fmt/hooksig`. The listener driver comes in a later task.

Section 9a fixes the signature header name `X-Hub-Signature-256`; this library matches that name in any ASCII case.

## Configuration and request head

`hooks_config_ok` accepts two paths, `page_path` and `instagram_path`. Each is 1 to 64 bytes of `[a-z0-9/_-]`
starting with `/`. The head check refuses an invalid configuration or a NULL argument with 500.

`hooks_head_check(config, bytes, length, request)` reads raw request bytes until the first `\r\n\r\n` within the
first 8,192 bytes. Bytes after the head are left alone. It returns `HOOKS_HEAD_NEED_MORE` while no terminator is
present and the length is below 8,192, with `request` zeroed. Otherwise the head is parsed and `request` is filled
or refused. `request.query` and `request.signature` point into the caller's head bytes and stay valid only while
those bytes do.

The head grammar is one request line `token SP target SP HTTP/1.1 CRLF`, then header lines `token ":" OWS value
OWS CRLF`, then a blank line. Header names are tokens; values are HTAB, 0x20..0x7E or above 0x7F. A bare CR or
LF, a control byte, obsolete folding, an empty head and a target outside 0x21..0x7E are refused with 400.

Routes and refusals, in the order of section 9a:

| Check | Result |
|---|---|
| NULL request, configuration or bytes, invalid configuration | refused 500 |
| no blank line within first 8,192 bytes and length at least 8,192 | refused 400 |
| malformed request line or header line | refused 400 |
| `POST` on `page_path` or `instagram_path` without a query | delivery route, product 1 or 2 |
| `GET` on either configured path, with or without a query | handshake route, product 1 or 2 |
| every other method, path or a `POST` with a query | refused 404 |
| `POST`: any `Transfer-Encoding` | refused 400 |
| `POST`: no `Content-Length` or more than one | refused 400 |
| `POST`: `Content-Length` empty, leading zero, non-digit, 0 or above 1,048,576 | refused 400 or 413 |
| `POST`: more than one signature header line | refused 400 |
| `POST`: no signature header line | admitted with an empty signature; the body check refuses 403 |
| `GET`: any `Transfer-Encoding` or `Content-Length` | refused 400 |

A `POST` admits exactly one `Content-Length` of 1..1,048,576; a larger value is 413, and a missing, repeated or
malformed value is 400. A `GET` ignores a signature header. A configured path matches byte for byte; no decoding
happens. If both configured paths are equal, the page route matches first.

## Body check

`hooks_body_decide(request, body, secret)` requires an admitted delivery request, a body whose length equals
`request.body_bytes` and is 1..1,048,576, and valid pointers. It calls `hooksig_check` with the single signature
header value, the raw body and the app secret bytes. It returns `HOOKS_BODY_STORE` with product 1 or 2, or
`HOOKS_BODY_REFUSED_SIGNATURE` with product 0. A missing, malformed, repeated or bad signature is refused by the
head check or here; both end as 403. The secret may be empty.

## Handshake check

`hooks_handshake_decide(query, verify_token, out)` calls `hooksig_challenge` with the raw query bytes and the
configured verify token bytes. On `HOOKSIG_ANSWER` it copies the decoded challenge, at most 256 bytes, into
`out->bytes` and sets `out->length`, returning `HOOKS_HANDSHAKE_CHALLENGE`. On any refusal it sets `out->length`
to 0 and returns `HOOKS_HANDSHAKE_REFUSED`. A NULL `out`, a NULL pointer with non-zero length, or `out->bytes`
NULL with positive capacity is refused. An empty challenge fits a zero capacity with NULL bytes.

## Answers

`hooks_answer_write(answer, out, capacity)` writes the exact answer and returns its byte count, or 0 when the
answer is invalid or does not fit. No answer carries a server name or a header other than those listed here. Every
answer has `Content-Length` and `Connection: close`, ends in `\r\n\r\n`, and sends a body only for the listed cases.
`Content-Type` is `text/plain; charset=utf-8` when a body is sent. `503` adds `Retry-After: 2` per section 9a.

| Kind | Status | Body |
|---|---|---|
| `HOOKS_ANSWER_STORED` | 200 | none, no `Content-Type`; `Content-Length: 0` |
| `HOOKS_ANSWER_CHALLENGE` | 200 | the challenge bytes, 0..256, with `Content-Type` |
| `HOOKS_ANSWER_REFUSAL` | 400, 403, 404, 413, 500, 503 | one fixed body per status |

Refusal bodies, identical for every cause of the same status:

| Status | Body |
|---|---|
| 400 | `Bad Request\n` |
| 403 | `Forbidden\n` |
| 404 | `Not Found\n` |
| 413 | `Content Too Large\n` |
| 500 | `Internal Server Error\n` |
| 503 | `Service Unavailable\n` |

An answer is refused (0) for an unknown kind or status, a stored answer with a body or non-200 status, a challenge
with status other than 200 or more than 256 body bytes, a refusal with status 200 or an unsupported status or a
body, a NULL answer or output, or a buffer one byte short. The writer never writes past `capacity`.

## Counters

`hooks_counters_t` is caller-owned and holds one saturating `uint64_t` per result: `bad_request`, `not_found`,
`too_large`, `forbidden`, `internal`, `accepted`, `handshake`. `hooks_counters_note(counters, result)` increments
the matching field and stops at `UINT64_MAX`; a NULL struct is ignored. It takes only the result enum, so no byte
of a request can enter the counters. The listener keeps its own `limited` and `timeout` counters, which this
library does not decide.

Result mapping: head 400 -> `bad_request`, 404 -> `not_found`, 413 -> `too_large`, 500 -> `internal`; body
`STORE` -> `accepted`; handshake `CHALLENGE` -> `handshake`; body `REFUSED_SIGNATURE` and handshake `REFUSED` ->
`forbidden`.

## Limits

| Limit | Value | At the limit | One past |
|---|---|---|---|
| request head | 8,192 bytes | admitted | refused 400 |
| POST body | 1,048,576 bytes | admitted | refused 413 |
| configured path | 64 bytes | accepted by config | invalid config, 500 |
| challenge and output | 256 bytes | accepted | refused 403 |
| signature value | 71 bytes | checked by `hooksig_check` | refused 403 |
| handshake query and token | 2,048 and 256 bytes | accepted by `hooksig_challenge` | refused 403 |

## What the caller must hold and wipe

The caller owns the head bytes, body bytes, challenge output buffer and counters. It must treat every result other
than `HOOKS_BODY_STORE` as unauthenticated and every handshake refusal as refused. It must never log the app secret,
the verify token, the signature header value or the body. It must wipe its copies of the secret and verify token
with a volatile store loop after use; this library never copies the secret or token into persistent storage.
`hooksig_check` wipes its key material and `hooksig_challenge` wipes its 256-byte scratch on every return.

Stack size of the largest function: `hooks_head_check` uses 152 bytes in the release build; `hooks_answer_write`
uses 104 bytes.

## Tests

`tests/hooks_head_test.c` covers both delivery and handshake routes, not-found methods and paths, 8,192 and 8,193
byte heads, 1,048,576 and 1,048,577 byte bodies, duplicated and chunked framing, every bad length, signature
header rules, malformed heads, configuration and argument rules. `tests/hooks_body_test.c` covers good page and
Instagram signatures, bad tag, wrong key, wrong body, missing and malformed signatures, non-delivery and bad
arguments. `tests/hooks_handshake_test.c` covers good and bad handshakes, query errors, capacity and arguments.
`tests/hooks_answer_test.c` pins the exact bytes of every answer and every unsound refusal.
`tests/hooks_counters_test.c` covers each result, accumulation, saturation and NULL. `tests/hooks_head_fuzz.c` fuzzes
the head check; `tests/hooks_request_fuzz.c` fuzzes the whole request path.
