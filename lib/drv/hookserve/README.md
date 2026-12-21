# hookserve: the public webhook listener driver

`lib/drv/hookserve` listens on its own loopback port and serves the public webhook endpoint of
`docs/posting/reading.md` section "9a. The public webhook endpoint". It uses the request decision of `lib/drv/hooks`,
the secret holder of `lib/drv/secrets`, the blob store driver of `lib/drv/blobs` and the hooks catalog entry
`hooks.received` of `lib/mod/hooks/catalog`. It allocates nothing, uses caller storage and adds no global mutable state.

| File | Concern |
|---|---|
| `src/hookserve_port.c` | configuration checks, init, listen, driver port, turn |
| `src/hookserve_slots.c` | the 4 connection slots, accept, close, restart, service |
| `src/hookserve_request.c` | reading the head and the body, routing a request |
| `src/hookserve_secret.c` | fetching and wiping the secret and verify token, body and handshake decisions |
| `src/hookserve_store.c` | the rate window, `blobs_put`, the `hooks.received` push, wall time |
| `src/hookserve_answer.c` | exact answers through `hooks_answer_write`, the 429 answer, counters, sending |

## Configuration

`hookserve_config` names the host, the `plis_t` listener, the monotonic and wall ports, the secrets store, the blobs
store, the two path views for `hooks_config_t`, four credential names and the kinds. The kinds are the system index,
the `hooks.received` input kind (`received_kind`) and the stored kind of that system's blobs row (`blob_kind`).
`hookserve_init` copies the configuration and refuses a NULL or unsound one. `hookserve_listen` binds the configured
listener to a loopback port; `hookserve_driver` returns the `drv` port. The application chooses `--hooks-port` and the
driver row; this task links it nowhere.

## One request

1. Each connection is accepted into one of 4 slots and handles one request. The head is read for at most 10 s and
   checked by `hooks_head_check`. A refused head gets the library's answer and one counter.
2. A `GET` handshake fetches the verify token for its product by name, checks the query with
   `hooks_handshake_decide`, wipes the copy and answers the challenge or 403. It stores and pushes nothing.
3. A `POST` reads its body for at most 10 s. The whole request is bounded by 30 s. On an incomplete body the
   connection closes with no answer and one timeout counter.
4. On a complete body the app secret for the product is fetched by its configured name. `hooks_body_decide` checks
   the signature. The copied secret is wiped at once. A refused signature answers 403, stores nothing and pushes
   nothing.
5. On `HOOKS_BODY_STORE` the per-product rate window is checked. At most 60 bodies in any 60 s are stored per
   product. Over the limit answers 429 with `Retry-After: 2`, stores nothing, pushes nothing and counts `limited`.
6. The body is stored with `blobs_put` as `IO_SOURCE_DRIVER` into the configured system and stored kind, with the
   connection number as the stream. Failure answers 503 with `Retry-After: 2` and counts `internal`.
7. The wall port gives `arrived_utc`; one `hooks.received` record is filled with the blob hash, body length, arrival
   and product and pushed with `evhost_push`. A non-OK push answers 503 and pushes nothing more.
8. Only after an OK push is the stored 200 answer prepared. The body bytes are not logged and no header is copied.

Every successful body is stored once under its SHA-256 name; storing the same bytes again is a blob store no-op.
A crash after the blob and before the event push leaves the blob and no event. The retry stores no second blob and
pushes one event.

## Answers and counters

All ordinary answers come from `hooks_answer_write`, including 403, 404, 413, 500 and 503. The rate limit answer is
the fixed 429 response written by this driver. Every answer carries `Content-Length` and `Connection: close`.

`hookserve.counters` is readable by the caller. `counters.hooks` is the library's saturating result counters.
`counters.product[0]` and `counters.product[1]` hold per-product saturating `accepted`, `handshake`, `not_found`,
`forbidden`, `too_large`, `limited` and `timeout` counters. `counters.timeout_unrouted` counts a timeout before the
product is known. No field can hold a request byte, a header, a secret or a token.

## Limits and static memory

| What | Limit | At the limit | One past |
|---|---|---|---|
| Connections | 4 accepted, one request each | accepted | waits in the listener queue; after 30 s it is closed and counted |
| Request head | 8,192 bytes | admitted | 400 |
| Request body | 1,048,576 bytes | admitted | 413 |
| Head read | 10 s | accepted | connection closed, `timeout_unrouted` |
| Body read | 10 s | accepted | connection closed, product `timeout` |
| Whole request | 30 s | accepted | connection closed |
| Answer write | 10 s | accepted | connection closed |
| Stored bodies | 60 per product per 60 s sliding window | accepted | 429, `limited` |
| Secret and token copy | 4,096 bytes each | accepted | refused request |

`sizeof(hookserve)` is 4,236,256 bytes (4 slots of 1,057,704 bytes, 4,096 key bytes, 976 rate bytes, 176 counter
bytes and 168 config bytes). The caller declares it `static`. The blobs store and its two 1 MiB windows are separate
caller storage.

## Tests

`tests/fixture*.c` is a simulated listener, clock, blob store, event host and secrets store. The tests cover a good
signed POST for both products, the exact stored blob and pushed entry, the secret absent from blob and event and the
wiped key copy, a bad signature, malformed 400, unknown 404, too large 413 and blob failure 503, a slow head and a
slow body, a fifth connection waiting for a free slot, the rate limit at 60 and 61 and after the window, the
Instagram limit, a refused push and a crash between blob and event with a content-addressed retry, the handshake,
and configuration refusals. `tests/hookserve_stream_fuzz.c` (`hookserve_stream_fuzz`) splits its input into a header
of a connection count and per-connection chunk sizes plus the bytes sent on those connections in timed chunks.
`tests/hookserve_signed_fuzz.c` (`hookserve_signed_fuzz`) signs its input body with the fixed test secret and sends
a well-formed POST.
