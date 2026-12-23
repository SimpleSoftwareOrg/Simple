# Token refresh: capture and passages in the HTTPS driver

Status: capture and passages already carry a refreshed access token from a token host to an API host.
No product code change is needed in `lib/drv/https`, `lib/drv/secrets`, or `lib/fmt/cred`.
`channels/chan_sync` asks for the token of the Google channel before the first call that needs it, after every restart, and
before it runs out. The rules stand in its README under "First token".

## Finding

When a channel posts a refresh exchange to a token host and captures the new `access_token`, the driver stores it
under the token host and overwrites the prior value in place. A passage line in the credentials file lets requests
to the API host fill that captured value and keeps the API host's echo check searching for it. No secret byte
enters an event, an answer handed to a module, a blob, or an operator log line.

## What exists

1. **Request filling and passage lookup** (`lib/drv/https/src/https_fill.c`, `lib/drv/secrets/src/secrets_passage.c`)
   - `https_fill` fills path, authorization, and body templates in order through `fill_one` and `cred_fill_forms`.
   - `lookup_held` calls `secrets_taken_for_host` when `taken` is true (`CRED_TAKEN`), and `secrets_for_host` otherwise.
   - `secrets_taken_for_host` checks `secrets_taken` for the request's own host first. If absent, it calls
     `secrets_giver`, which scans `credfile_passage_at` for a passage listing the request's host as a further host,
     and returns `secrets_taken` for the passage's taking host (`hosts.host[0]`).
   - `add_forms` indexes every marked secret form from the filled outputs, and `add_held` walks `secrets_held_at`
     (which visits passed values through `held_for` in `lib/drv/secrets/src/secrets_taken.c`), so the echo check on
     the API host searches for the refreshed token too. Account and place numbers are not searched for
     (`lib/drv/https/README.md`, "Identifiers").

2. **Capture and in-place replacement** (`lib/drv/https/src/https_answer.c`, `lib/drv/https/src/https_capture.c`,
   `lib/drv/secrets/src/secrets_taken.c`)
   - `https_answer` routes any request with `capture_bytes > 0` to `https_answer_captured`, dropping the raw body.
   - `kept_from_body` calls `cred_capture` and then `https_plain_finds` to check every declared plain field against
     the host's echo index. On a hit, `https_refuse` drops everything and pushes `HTTPS_BAD_ANSWER` with status only.
   - When `cred_capture` returns `CRED_OK`, `keep_captured` calls `secrets_take` with the request's host.
   - `secrets_take` searches with `find_slot` for an existing `(name, host)` slot (name exact, host ASCII
     case-insensitive) or the first free slot among `SECRETS_TAKEN` (8). `fill_slot` calls `secrets_wipe` on the slot
     before writing the new value, so a refresh replaces the old token without consuming a second slot.
   - If capture fails (for example HTTP 400 without `access_token`), `keep_plain` skips `keep_captured`, sets
     `captured` to 0, keeps existing slots unchanged, and writes one line through `https_line_capture`.
   - `https_serve`, `https_exchange_once`, `kept_from_body`, `push_kept`, and `https_turn` wipe `filled`, `work`,
     `answer`, `index`, `captured`, and the queue slot after use.

3. **Retry and non-looping guarantees** (`lib/drv/https/src/https_exchange.c`, `lib/mod/outcall/README.md`)
   - `settle` keeps `exchanged` as 0 only for `HTTPS_UNREACHABLE`, `HTTPS_TLS`, or `HTTPS_TIMEOUT` when the transport
     also reports 0. Every answered exchange (including HTTP 400 and 401) carries `exchanged` 1.
   - `lib/drv/https` never retries on its own. `outcall.queue` never repeats a call with `exchanged` non-zero.
   - A failed refresh on one host leaves other hosts' configured secrets, taken slots, and queue state untouched.

4. **Outside-call boundary** (`docs/architecture.md` §9.6 and §12.1)
   - No secret is ever written to an event, blob, or log line.
   - Drivers perform I/O and return result events; they parse no HTTP status and make no retry or refresh decision.

## What is missing (not driver blockers)

- **No automatic 401 refresh in the driver.** By design (§12.1), `lib/drv/https` does not inspect HTTP 401 or trigger
  a refresh request. A channel's sync module reacts to status 401 and submits the refresh call via `outcall.queue`.
- **Passages are per taking host, not per secret name.** `<LABEL>_TAKEN_HOSTS=token.example,api.example` exposes every
  value captured from `token.example` to `api.example`, including a captured `refresh_token` if one is stored there.
- **Separate configured and taken namespaces.** `CRED_SECRET` reads only `secrets_for_host` and `CRED_TAKEN` reads only
  `secrets_taken_for_host` (`lib/drv/https/src/https_fill.c`). A file-provisioned initial refresh token cannot fall
  back into `CRED_TAKEN` or be overwritten by a captured rotation.
- **In-memory lifetime.** Taken slots live only in memory (`lib/drv/secrets/README.md`). A restart clears them; the Google
  channel then fetches a new token before its next call.
- **The review reader has no first token.** `reviews_in` refreshes only after a 401, and a missing token is not a 401. It works
  while the Google channel holds a token.
- **One Google sign-in for posts and reviews.** `GBP_*` and `GMB_*` keys capture `access_token` from the same host into one slot,
  the newer over the older. Both sets must belong to a Google account that may do both.
- **No refresh-failure event in the driver.** `chan_sync` turns the answer into `channels.ended`, `posting_alerts` into the alert
  `refresh_failed`, which names the key that is wrong.

## How a channel declares a refresh exchange

1. **Credentials file** (`lib/fmt/credfile/README.md`)
   - Bind the token-host credentials (for example `REFRESH_KEY` and `REFRESH_KEY_HOSTS=token.example`).
   - Declare a one-way passage with no matching `_TAKEN` secret key:
     `SERVICE_TAKEN_HOSTS=token.example,api.example` (up to 3 further hosts; no chaining; one giver per host).
   - Bind other services to their own hosts (for example `OTHER_KEY_HOSTS=other.example`).

2. **Refresh request** (`lib/fmt/cred/cred.h`, `lib/mod/outcall/catalog/outcall_catalog.h`)
   - Emit `outcall.request` with method `POST`, host `token.example`, and content type
     `application/x-www-form-urlencoded`.
   - Build the body (or auth header) template with `CRED_SECRET` (or `CRED_TAKEN` for a previously captured token),
     wrapping form values in `CRED_PERCENT`.
   - Build capture rules with `CRED_TAKEN` for `access_token` (and up to 3 more secret paths, `CRED_RULES` 4), plus
     optional `CRED_PLAIN_NUMBER` (for example `expires_in`) and `CRED_PLAIN_TEXT` (for example `error`, up to 4).

3. **API requests**
   - Build the authorization template as `GROUP(LITERAL "Bearer ", TAKEN access_token)` with host `api.example`.
   - When the channel observes `http_status` 401 on `outcall.answered`, it queues one refresh exchange through
     `outcall.queue`, waits for `outcall.answered` with `captured` 1, and submits the next API request.

## Where a failed refresh is reported

- **Event answer** (`outcall.answered` in `lib/mod/outcall/catalog/outcall_catalog.h`):
  - HTTP 400 without `access_token`: `outcome` `HTTPS_ANSWERED` (0), `exchanged` 1, `status` 400, `captured` 0,
    `body_bytes` 0, and declared plain fields (echo-checked).
  - Plain field echoing a held secret: `outcome` `HTTPS_BAD_ANSWER` (5), `exchanged` 1, `status` 400, `captured` 0,
    zero plain fields, zero tail.
  - Missing or unbound refresh secret: `outcome` `HTTPS_NO_SECRET` (6), `exchanged` 0, `status` 0, nothing sent.
  - Full taken store (8 slots): `outcome` `HTTPS_ANSWERED` (0), `exchanged` 1, `status` 200, `captured` 0.
- **Operator sink** (`lib/drv/https/src/https_line.c`, never containing secret bytes or lengths):
  - `https: <host>: the capture rules were not met (<code>); nothing captured`
  - `https: <host>: a captured value could not be kept (<code>); captured is 0`
  - `https: <host>: answer refused (<n> bytes): it shares a run with a secret held for the host`

## Verification

Tests in `lib/drv/https/tests/https_refresh_test.c` run over the driver's simulated host, storage, and transport:
- `expiry_refresh_and_retry_carry_the_new_token_without_leaking`: 401 on `api.example`, POST refresh on
  `token.example` returning a new token, retry on `api.example` sending the new token and succeeding, with event
  storage, blob storage, all delivered answers, captured operator lines, and driver memory scanned clean.
- `failed_refresh_reports_host_only_and_does_not_loop`: 400 on `token.example` reports failure for that host only,
  issues no retry, leaves `api.example` without a token, and leaves `other.example` working.
- `failed_refresh_keeps_prior_token_and_blocks_echoed_error`: 400 echoing the old token is refused with
  `HTTPS_BAD_ANSWER`, leaves the prior slot intact, and leaks no token bytes.
