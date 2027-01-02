# https: the driver through which every outside call leaves the host

`lib/drv/https` performs `outcall.request`: it fills the request's path, authorization and body templates with the
secrets held for the request's own host, makes one exchange through its transport, drops every secret from the
answer before anything is stored, and pushes `outcall.answered` into the subsystem that asked. It parses nothing and
decides nothing about the service. Two duties come first: no byte of a secret reaches the event file or a blob, and
`exchanged` is 0 only when no byte of the request left the host (any doubt is 1), because `outcall.queue` repeats
only a call with nothing sent.

Contract: `plan/wave5/host.md` 4.3 (the header and its rules), 4.4 (secrets and blobs, the three duties of the
HTTPS driver), 4.11 (`lib/fmt/cred`: fills, capture, the index), 3.8 (`outcall.request`, `outcall.answered`), 6.6,
6.7; rulings J2, J3, J4, J13, X2, AB1 to AB4, AC1, AE2, AE3. `https.h` is the block of 4.3 byte for byte.

## Files

| File | Concern |
|---|---|
| `src/https_queue.c` | `https_init` and its checks, `https_driver`, `take`, `busy`, `rests`, `calm`, `idle_ms`, `turn` |
| `src/https_request.c` | reading a queued request's fixed part and its seven tail parts; the budget and the answer room |
| `src/https_blobs.c` | splicing body chunks and path blobs from `blobs`; encoding and descriptor/segment validation live in `blobenc/` |
| `src/https_serve.c` | one request: the start-by, the wall clock, the fills, the index's end |
| `src/https_fill.c` | the lookup bound to the request's host, the three fills into `work`, the index of held values and forms |
| `src/https_store.c` | a key of the key store: asked once in a request, kept until the fills end, wiped; what a request answers without it |
| `src/https_headers.c` | extra header validation and the up to four header fills |
| `src/https_exchange.c` | the exchange, what its outcome and `exchanged` become, zeroing `work` and `answer` |
| `src/https_answer.c`, `src/https_capture.c` | the echo check of what would be stored, inline bodies, blobs, capture |
| `src/https_line.c` | operator lines through the config sink and the wipe (`memset` called through a volatile pointer) |

## Memory

Everything is in the driver's object, which the root declares `static` (`sizeof(https)` = 3,008,320 bytes): `held`
(one answer the host refused as full, 65,504), `queue` (8 requests of up to 65,504 bytes), `work` (the fills), `answer`
(1 MiB) and `index` (`cred_index`, 1,310,736). Nothing is allocated; the stack holds views, never a secret's bytes (a
decimal literal of a plain number is written on the stack and wiped).

`work` has one region per output, each twice its limit, since `cred_fill_forms` uses the free part of its buffer as
its work area: the path `CRED_PATH_MAX` (2,048) in 4,096 bytes from 0,000, the authorization `CRED_AUTHORIZATION_MAX`
(8,192) in 16,384 from 4,096, the body `CRED_BODY_MAX` (16,384) in 32,768 from 20,480, and the four extra header
fills of `OUTCALL_HEADER_VALUE_MAX` (128) in 256 bytes each from 53,248; 54,272 in all. The extra header work adds
1,024 bytes to `sizeof(https)` (3,002,440 before, 3,003,464 after) and 8 bytes to each `https_kinds` row (24 to 32); the list of identifiers adds 8 more.

## The driver port

| Call | What it does |
|---|---|
| `take` | A payload shorter than `outcall_request` or longer than `HTTPS_REQUEST_MAX`, or one whose (system, kind) no row names, is dropped with an operator line (no answer can be addressed). Delivered `again`: never sent; `outcall.answered {AGAIN, exchanged 1}` is pushed at once. Queue full (8): `{BUSY, exchanged 0}` at once. Else the payload is copied into the queue. Always true for an initialised driver |
| `busy` | true while an answer is held, or while a request is queued and no gap turn remains (after every call that made an exchange, and not `indoors`, the driver leaves `HTTPS_GAP_TURNS` = 2 turns before the next call — even if the queue is empty then, so chained calls also get a gap; while an answer is held, the gap starts when it is given away — and reports `busy` false in them, so waiting requests are accepted, read and answered between calls; with an empty queue and nothing held, `busy` is false) |
| `rests`, `calm` | false while a request is queued or an answer is held, including during gap turns; true when initialised and empty (even if gap turns remain) or when uninitialised |
| `idle_ms` | 0 while a request is queued (and not `indoors`, or an answer is at hand) or an answer is held, including during gap turns (gap turns do not sleep), else `UINT32_MAX` (including when the queue is empty with gap turns left over; a call arriving after sleep spends those two turns without sleep) |
| `turn` | Retry the held answer; while it is still held, nothing else happens (J4). When a held answer is pushed, start a gap of 2 turns (if not `indoors`) and return. If a gap turn remains (whether the queue is empty or not), end the gap if `indoors`, else spend one gap turn and return without starting a call. Else serve the oldest request (or an `at_hand` one while `indoors`), one per turn, zero its slot, and if an exchange was made (not `indoors`, nothing held) start a gap of 2 turns |

A push inside `take` is made only when nothing is held; an answer due while another is held is dropped with the
line `https: a request of system <s> kind <k> was dropped: its answer found another answer held`. It costs nothing
that is owed: an `AGAIN` answer is redundant (the queue settled the call `UNKNOWN` at `rt.started`), and a `BUSY` call
ends `LOST` at the queue's deadline.

## One request

1. The request is read: `method_bytes` 1 to 16, `host_bytes` 1 to 253 and the seven parts adding up to the tail. A
   request that fails is answered `NO_SECRET`, `exchanged` 0, with `https: a request of system <s> is malformed;
   answered as no secret`. `budget_ms` 0 is 10,000 ms, above 15,000 is 15,000; `answer_max` above 1 MiB is 1 MiB.
2. **Start-by (AE2).** A request that waited 5,000 ms or more of the driver's monotonic clock since its `take`, or a
   wall clock that is not synced: `TIMEOUT`, `exchanged` 0, no exchange. `start_by_us` and `deadline_us` decide nothing.
3. **Fills.** The path, the authorization and the body are filled in that order with `cred_fill_forms`; the lookup gives
   `secrets_for_host` or `secrets_taken_for_host` for the request's host and nothing else, so a template that names a
   secret bound to another host, a local `ACCESS_*` value or a missing name fails. A captured value reaches a host other
   than the one it was taken from only through a passage of the credentials file (`lib/drv/secrets`, "Passages"; ruling
   BO, T547c); the walk then lists it for that host too, so the echo check searches for it there. After each fill the spans it marked as
   secret forms are added to the index. Any fill failure is `NO_SECRET`, `exchanged` 0, no exchange, `work` and the
   index zeroed, and the line `https: <host>: the <path|authorization|body> could not be filled (<code>); last
   secret asked: <NAME>` (or `; no secret was asked`): the code and a name, never a value or a length.
   After the three fills the index takes every value `secrets_held_at` gives for the request's host, except a value
   an `IDENTITY` leaf of this request filled (up to 4; ruling CW5): an identifier the service returns, such as Viva's
   merchant id, is not searched raw, while every other held value and every marked form (its base64 inside a Basic
   header) still is. The second exception is a number that is no secret, wherever the request got it from ("Identifiers").
4. **Exchange.** The index is sealed. One call of the transport with the request's method, host and content type
   as given, the three filled outputs, `deadline_ms` = now + budget on the monotonic clock, the answer area and its
   room: 1 MiB with `to_blob` or `answer_max` of 1 MiB or more, else the larger of `answer_max` and 65,400. Then
   `work` is zeroed, whatever the outcome.
5. **Outcome and `exchanged`.** `exchanged` is 0 only when the transport says 0 for `UNREACHABLE`, `TLS` or
   `TIMEOUT` (a connect, a handshake or a wait that sent nothing); for every other outcome and every other value it is
   1. Transport faults: an outcome outside `ANSWERED` to `BAD_ANSWER` (the driver's own outcomes `NO_SECRET` to
   `AGAIN`, or no outcome at all) and an answer with a status above 599 become `BAD_ANSWER`; a body longer than the
   room becomes `TOO_LARGE`; both with `exchanged` 1. A failed exchange carries status 0 and no body.

   **The rule for a transport** (the production one is T551's): it reports `exchanged` 0 only when it knows that no
   byte of the request left the host, which is a connect or a handshake that failed before any write. A transport
   that cannot tell a failed connect from a failed write (a socket API that reports both alike) must report 1 for
   every failure after the connect call began. The driver trusts a 0 only with `UNREACHABLE`, `TLS` or `TIMEOUT`, so
   a transport that breaks the rule makes a sent request look unsent, and `outcall.queue` may repeat it.
6. **Answer**, below. Then `answer` is zeroed over the room and the index is wiped whole, as `cred_index_wipe` does, with the driver's own wipe.

## Echo check and answers

What would be stored is searched with `cred_index_finds` (rulings AB1 to AB3, `host.md` 4.3): without capture rules
the whole body, before it is pushed inline or put in a blob; with capture rules, after `cred_capture` and before any
`secrets_take`, every `GIVEN` or `CUT` plain text as returned and the decimal literal of every `GIVEN` number. A host
with no secret and no form gives a sealed empty index, which finds nothing without reading.

| Case | Pushed |
|---|---|
| a hit (AB4) | `BAD_ANSWER`, `exchanged` 1, the status, `retry_after_s` 0, every length and count 0, no tail; no blob, no `io.blob_stored`, nothing taken; one line `https: <host>: answer refused (<n> bytes): it shares a run with a secret held for the host` (AE3: the length only there) |
| capture rules met | `ANSWERED`, each secret field kept with `secrets_take` under the request's host, `captured` their number, the plain fields (`plain_count`, `plain_state`, `plain_number`, the texts as tail parts); the body is dropped |
| capture rules not met | the same with `captured` 0 and the line `https: <host>: the capture rules were not met (<code>); nothing captured`; a body that is not one JSON object has every plain field absent |
| a take refused (8 slots full) | `captured` 0 and the line `https: <host>: a captured value could not be kept (<code>); captured is 0` |
| no capture rules, not `to_blob`, body up to 65,400 | `ANSWERED` with the body inline |
| `to_blob`, or a body up to `answer_max` | `blobs_put` with the row's `stored_kind`, `IO_SOURCE_DRIVER` and the stream `go_seq` (the blob driver pushes `io.blob_stored` first), then `ANSWERED` with `in_blob` 1 and `blob_hash`. With status 200 and a `settle` in the row, the blob holds what `settle` made of the body (below) |
| a put refused | `NO_ROOM` with the status |

`settle` (`https_kinds`, may be `NULL`) gets the body after the echo check and may change bytes in place and make the
body shorter; a longer length is ignored. It exists so that an answer that says nothing new can be the blob that is
already there. An inline body, a captured answer and every status other than 200 are never given to it.

## Body parts from blobs

A subsystem enables `outcall.request_blobs` by setting both `blob_request_kind` and `blob_answered_kind` on its
`https_kinds` row (same scope as `answered_kind`, distinct from each other, `answered_kind`, and `stored_kind`, with
`blob_reserved` zero). Leaving both zero keeps the row on `outcall.request` alone.

At most one active blob part may have encoding `4` (`OUTCALL_BLOB_ENC_PATH_SEGMENT`), the added value of the widened
`blob_encoding` range. Its `blob_place` is a byte offset in the path template: the path template splits there into a
prefix and a suffix, each filled with `cred_fill_forms` like a body chunk, and the validated raw segment is spliced
between the filled forms in `driver->work`. The segment is 1 to 128 bytes of letters, digits, `-`, `.`, `_` or `~`,
and is neither `.` nor `..`; no byte is transformed. The final path must be at most `CRED_PATH_MAX` bytes after
insertion, else the path fill fails as too long (`NO_SECRET`, `exchanged` 0). An empty, missing, corrupt,
length-mismatched, invalid or overlong segment refuses before any connection as `HTTPS_BAD_BLOB` (10), `exchanged` 0,
and its line carries only the host and category. The prefix fill is staged in `driver->answer` and wiped after
splicing; the final path stays only in `driver->work`, wiped after the exchange, and never enters an event or state.

The codec writes the body slice as `blob_count + 1` separate `cred` templates placed back to back, with each
`blob_place[i]` marking the byte offset where template `i` ends (non-decreasing, at most `body_bytes`). For each step
from 0 to `blob_count`, the driver expands template `i` with `cred_fill_forms` in `driver->work` (sharing one
`CRED_BODY_MAX` template budget across all chunks so `cred_index` bounds stay unchanged), copies the filled bytes
into `driver->answer`, wipes the body region of `driver->work`, and then (for `i < blob_count`) reads blob `i` with
`blobs_window`, checks its SHA-256 and expected length, and encodes it directly into `driver->answer`. Because
`cred_fill_forms` never receives blob bytes, a blob can never trigger secret expansion or break out of its encoding.

Encodings: `1` `json_string` (JSON string content only, no outer quotes; escapes `"`, `\`, and bytes below 0x20 as
`\u00xx`; rejects invalid UTF-8), `2` `base64` (RFC 4648 standard alphabet, `=` padding, no line breaks), `3`
`urlencoded` (RFC 3986 unreserved kept, every other byte `%XX` upper-case), `4` one raw path segment as above. No
`raw` body encoding exists.

The encoded body reuses `driver->answer` (1,048,576 bytes), adding 0 bytes to `sizeof(https)` (3,002,440 bytes before
and after) and 8 bytes per `https_kinds` row (at most 32 bytes for 4 rows). Transports must finish reading
`wire->body` before writing `exchange->answer` (as `lib/io/httpsx` and `lib/sim/hostsim` do). Any malformed ref,
missing blob, hash or length mismatch, invalid UTF-8, or encoded body past 1,048,576 bytes refuses the call with
`HTTPS_BAD_BLOB` (10) and `exchanged` 0 before any byte is sent, wipes `driver->work`, `driver->answer`, and
`driver->index`, and emits an operator line with only the host and failure category (never a blob or secret byte).
After any exchange, `driver->answer` is wiped over `max(capacity, encoded_body_len)`.

The path-segment part adds no field or buffer to `https`: its filled prefix borrows `driver->answer` and its final
path borrows the `CRED_PATH_MAX`-bounded path region of `driver->work`, both covered by the existing wipes.

## Extra request headers

A subsystem enables `outcall.request_headers` by setting both `header_request_kind` and `header_answered_kind` on its
`https_kinds` row (same scope as `answered_kind`, distinct from each other, `answered_kind`, `stored_kind` and the
blob pair, with `header_reserved` zero). Leaving both zero keeps the row on `outcall.request` and the blob pair alone.
The request fixed part is `outcall.request_headers` (80 bytes, prefix 0..56 matching `outcall.request`); its tail is
method, host, path, type, auth, capture, body, then the four header names, then the four values/templates. Unused
slots carry zero lengths and flags. The answer is pushed as `outcall.answered_headers` (outcome 0..11) and has the same
104-byte fixed layout as `outcall.answered`.

Checks happen in this order before any byte is sent. 1. The fixed part and the seven base parts are read with their
bounds; a bad length or reserved byte is malformed (`NO_SECRET`, 0). 2. `header_count` above 4 is refused
`HTTPS_BAD_HEADER` (11). 3. Each active name is checked: 1..40 letters, digits or hyphen; compared without case
against the closed deny list `host`, `content-length`, `transfer-encoding`, `connection`, `authorization`, `cookie`,
`proxy-authorization`, `upgrade`, `te`, `trailer`, `expect`, `content-type`, `accept`, `user-agent` (the builder writes
`Host`, `Content-Type`, `Authorization`, `Content-Length`, `Accept`, `User-Agent` and `Connection` itself); and compared
without case against earlier names of the request for duplicates. 4. A literal value is 0..128 bytes of 0x20..0x7E; a
secret value is one `cred` template of 0..256 bytes that passes `cred_check` (the literal text is never run through
`cred`, so a template marker inside a literal is refused as a control byte, or sent verbatim when it is plain ASCII).
5. Start-by and wall-clock checks run. 6. The base fills run, then each secret header template is filled with the
host-bound lookup into its `work` region; the expanded bytes must be 0x20..0x7E and at most 128 bytes (a control byte
or overlong secret refuses `HTTPS_BAD_HEADER`; a missing secret refuses `NO_SECRET`). 7. The span forms of every secret
header are added to the echo index, and the index also holds every secret of the host, so an answer echoing a header
secret or any form of it is refused `BAD_ANSWER` with no body stored. 8. The index is sealed and the exchange runs.
Every refusal wipes `work`, `answer` as far as filled, and the index, and its operator line carries only the host and a
fixed reason, never a name value or secret byte.

The driver never builds a header line. It passes each checked pair as a name slice and a value slice in `https_wire`
(`header_names`, `header_values`, `header_count`); `lib/io/httpsx` checks them again and writes `Name: value\r\n`
itself from the two slices. No name can contain colon, space, CR or LF (token grammar) and no value can contain CR, LF,
NUL, a control byte or a byte above 0x7E, so no part can end its line or start another header or the body.

## A captured value that is a key of the request

An answer could name a key that the request itself carried as the value to capture, and a `_TAKEN_HOSTS` line would then hand it to another
host. So a captured value that equals a key of the request, from the store (with the bot tokens compared) or from the credentials file, is
not kept: nothing of that answer is kept, `captured` is 0, and one line says so. For this a request with capture rules remembers the
SHA-256 of each key it fills in (`used`, `HTTPS_USED_KEYS`, 12; with more, nothing is kept) until it ends. Not compared: values taken from a
host before (a host may give the same token again), `IDENTITY` names, a key held but not used, and a key inside a longer or encoded value.

## Keys from the key store

`https_config.keystore` (`NULL`: no store, and nothing here runs) is the driver of `lib/drv/keystore`. A name it serves comes from the store
only, never from the credentials file, also when the file has a line of that name.

- **When.** The fill that meets the name asks the store, so each request asks anew and a replaced key is in the next one. Two uses in
  one request ask once. A request has room for `HTTPS_STORE_KEYS` (4) different keys; a fifth is a missing key.
- **Every account has a bot of its own** (`lib/drv/secrets`), also here. A request that uses a bot token of the table asks the store for the
  bot tokens of the accounts that come first too (`secrets_bot_beside`; for the live account there is none, so it asks for its own alone),
  and the token is not used when its bot is one of those (`secrets_bot_yields`), there or in the credentials file: `NO_SECRET`, nothing sent. A token that is not there
  is no obstacle. If one of them has not the form of a token, or the store cannot answer for it, or there is no room for it, nothing is sent, and the line of the
  store names that one. They are wiped with the key. So a table with bots of more than four accounts sends none of them.
- **Where to.** The store's driver gives a name only to a host of its rule and does not ask the store for another one
  (`keystore_allows`). A token fetched only to compare keeps to its hosts too.
- **How long.** The value lies in `fetched` while the fills run. `https_fill` wipes it at its only end, before the exchange. During the
  exchange the key is only in `work`, as part of the request, and its runs are in the index; both are wiped as for any other secret.
- **Echo.** The value and its filled forms go into the index like a held value, with the same two exceptions (`IDENTITY`, "Identifiers").
  The bot tokens asked for to compare are in the index too, so an answer with one of them is refused. **Not caught:** any other
  key of the store that this request does not use. It is not asked for only to search for it: the program does not have it.
- **Captured values.** A value captured with an earlier key stays held when a person replaces that key in the store, until the
  credentials file is read again; the store tells this driver nothing about a replacement, and no key of today's table captures anything.
- **No key.** Nothing is sent and `exchanged` is 0. A key the store does not have or does not let us read answers `NO_SECRET`: a person has to act.
  A locked store answers `KEY_LOCKED`, and a store that gives no answer, a bad one or has used up its share of the loop's time `KEY_AWAY`: the caller waits and counts
  no try. The same holds for a key asked for only to compare. One more line says why:
  `https: <host>: the key store gave no <NAME> (locked)`. The table `OUTCOME_WITHOUT_KEY` in `src/https_store.c` is the one place that
  says which outcome each answer becomes.

A fetch waits inside `turn`, at most as long as `lib/drv/keystore` promises (2.6 s in any 5 s). The budget of the exchange begins after it.

## Identifiers

An outside service repeats its account and place numbers in every good answer. When such a number also stands in the credentials
file for that host, the answer would look like a leak. `https_config.identifiers` (0 to `SECRETS_KEYS` names, kept by pointer) is the
program's closed list of the names of such numbers; no file can add to it. A held value is left out of the search only when its
line has a name of the list **and** the value is digits only. It is decided line by line, by what the value is, not by where a
request used it:

| Held | Searched |
|---|---|
| a number under a listed name | no |
| the same number under any other name, also when it stands under a listed name too | yes |
| anything else than digits under a listed name (a token typed on the wrong line) | yes |
| a captured value, whatever its name | yes |
| a form a request filled with `SECRET` | yes |

Refused at init: a count without a list, more than `SECRETS_KEYS` names, a NULL or empty name.

## Kinds rows

`https_config.kinds` (1 to `HTTPS_SYSTEMS` rows, kept by pointer, so the table must outlive the driver) names, per
asking subsystem, its system and the kinds of its `outcall.answered` and `io.blob_stored`. A request belongs to the row
of its system whose `answered_kind` lies in the request kind's scope (`kind / EV_SCOPE_KINDS`): a subsystem lists the
`outcall` library once, so its request and answer share a scope. Refused at init: a system at or past
`EV_MAX_SYSTEMS`, `answered_kind` equal to `stored_kind` or in another scope, a non-zero `reserved`, two rows of one
system and scope.

## Choices where the contract is silent

- `https_slot` has no field for the take time or the row: `used` holds the low 32 bits of the monotonic
  millisecond of the `take` (the wait is their unsigned difference, exact below 49 days), and `reserved[0]` holds the
  index of the request's kinds row. Both are the driver's own memory, never stored.
- `starts` keeps the host's start count of the last turn.
- Operator lines go through `https_config.sink` (ruling AW1): `context` and `say(context, error, line)`, the shape of
  the root's `say`. Every line is said with `error` true, its text as before but without the closing line feed (the
  sink ends the line). A NULL `say` writes nothing; the driver never writes to standard error itself. Bytes of a host
  outside 0x21 to 0x7E print as `?`.

## Tests

`https_turn_test` (inline answers, the wire, start-by at 4,999 and 5,000 ms, a wall clock set back or unsynced, the
deadline per budget, one exchange per request), `https_gap_test` (three queued 500 ms calls and a chain of three 500 ms calls each queued by the previous answer letting a waiting request and a three-turn page leave before the second call, gap turns not sleeping and not calm or resting, flood still starting before `HTTPS_START_BY_MS`, one call at a time in queue order, held answer staying busy and holding gap, `indoors`, empty queue and leftover gap turns, refused call without exchange starting no gap, and replay giving the same end), `https_exchanged_test` (`a_failed_connect_is_not_exchanged`,
`a_failed_handshake_is_not_exchanged`, `a_write_failing_after_one_byte_is_exchanged`, any doubt, transport faults,
`again`, `BUSY`, holding), `https_fill_test` (each output at its limit and one byte over, host binding, local and taken
values, identical records for every fill failure, the fill line, `another_host_cannot_obtain_a_secret`),
`https_identifier_test` (the table of "Identifiers", and the same number refused without the list),
`https_echo_test`, `https_hit_test` and `https_short_test` (each class at its minimum and one below, escapes, hex case,
captured values, Basic and percent forms, MACs stored, blob-bound bodies, plain fields, the hit line,
`short_secret_is_not_searched_its_encoded_form_is`, `an_answer_from_a_host_without_secrets_is_not_searched`,
`the_index_is_zero_after_every_turn`), `https_capture_test` (`a_view_is_not_used_after_a_take`), `https_passage_test` (T547c: a token captured from one host
is the bearer at the host a passage names, at no other host and not the other way; the echo check at the second host
searches for it, filled or not), `https_blob_test`,
`https_init_test`, `https_sink_test` (`the_operator_line_goes_through_the_sink`, `a_null_sink_writes_nothing`),
`https_wipe_test` (`no_secret_byte_outside_the_store_after_a_turn` with a stack probe and its control),
`https_store_test` (a made-up store: asked for each request, a replaced key, another host, an echoed key, every fault, every ending),
`https_apart_test` (one bot in two entries, a bot the store cannot answer for, no room, the credentials file, an echoed other bot),
`https_own_key_test` (a captured key of the request, an identity and a listed number of the store),
`https_headers_test` (the four extra headers, a secret and literal marker, hostile names and values, denied names in
mixed case, duplicates, five headers, an expanded control-byte secret with no leak, a missing secret, a header secret
echoed in an answer and its encoded form, kinds rows, a short request), `https_path_blob_test` (a path segment from
a blob beside a body blob part at its place, a secret path template around it, each refused segment class before any
connection, empty, missing, overlong and over-limit path, and no segment byte in the log or driver state after the
call), and the fuzz targets `https_fuzz`, `https_headers_fuzz` and `https_req_blobs_fuzz` (names, values and secret
bytes checked before send, the sent wire parsed through the httpsx builder as exactly the expected header lines,
refused requests send zero bytes), and `https_path_fuzz` (path segment bytes and lengths at every boundary against
the segment rule, the final path on the wire when valid, refusal before any exchange otherwise). The tests run a real
host over `lib/sim/simfs` with the blob driver and the secrets holder, and a scripted transport; nothing opens a socket.

`https_fuzz` (with `tests/fuzz_model.c` and `tests/fuzz_net.c`, target `https_fuzz_kit`) holds its own model and
checks the driver against it after every operation. Each input binds the five fixture secrets to random sets of three
hosts (a secret with no host is local) and then runs up to 16 operations: a generated request, raw bytes, a burst of
up to 12 plain requests, a turn with a scripted or a plain exchange, a clock step, a step to one millisecond before, at
or after the oldest request's start-by, and a host run. The simulated transport counts the request bytes that leave:
a failed connect or handshake sends none, a write fails at offset 0, 1, the middle, the last byte or any other, a read
fails after all of them, and an answer may come with a wrong `exchanged` or an outcome the driver must not trust. The
model says, per request: `AGAIN`, or `BUSY` from the ninth queued; served in order; `NO_SECRET` without an exchange
for a malformed request or a template naming a secret not bound to the host; `TIMEOUT` without an exchange when the
monotonic clock has passed the start-by, to the millisecond; otherwise one exchange, its outcome, and `exchanged`
equal to "a request byte left". Every answer must arrive once (answers dropped while the inlet holds are predicted
from the inlet), and no answer may share a run (the rule of `lib/fmt/cred`, computed by the model) with a secret bound
to its host: in the inline body, in each plain text, in each plain number, and in a body put in a blob. At the end the
index, `work` and `answer` are zero and no secret that no answer carried is anywhere in the stored files.

While a turn says `indoors` no request begins an exchange; it stays queued and `idle_ms` does not count it (`indoors_no_exchange_begins`).
The one exception is a request whose answer the transport holds already (`https_transport.at_hand`, asked with the path as it was written): it is served, also
from behind others that wait (`indoors_a_request_with_its_answer_at_hand_is_served`).
