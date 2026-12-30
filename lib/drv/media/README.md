# media: the media byte path

`lib/drv/media` is the byte path for photos and videos (task F541a; design `design-media.md` of lane D with its
"Changes after the independent review"). Media bytes never pass through the event host: a later driver reads them
from its own connection and hands them to this library, and only small facts (hashes, sizes, ids) become events.
This task adds the library alone: no catalog entry, no event kind, no system, no route, and nothing links it into
`clubd` yet.

Every input is treated as hostile and from a public origin. The library allocates nothing, recurses nowhere, has
no writable static data, and does I/O only through the `ports_kfs_t` it is given. All memory is the caller's:
`media_store` (with its 1 MiB work window), `media_window` (1 MiB) and `media_work` (the token scratch) are meant
to be the composition root's `static`s.

| Part | Functions | File |
|---|---|---|
| path parser | `media_path_parse` | `src/media_path.c` |
| request head check | `media_head_check` | `src/media_check.c` (order, routes, bodies), `src/media_person.c` (who asks); grammar, origin and token rules in `lib/drv/webhead` |
| sniffing | `media_sniff`, `media_type_is_image`, `media_type_is_video` | `src/media_sniff.c` |
| store | `media_store_init`, `media_part_write`, `media_done`, `media_sweep`, `media_part_read` | `src/media_store.c`, `src/media_done.c`, `src/media_sweep.c`, `src/media_names.c` |
| room and removal | `media_admit`, `media_release`, `media_drop`, `media_clear`, `media_orphans`, `media_reap_step` | `src/media_space.c`, `src/media_walk.c`, `src/media_reap.c` |
| response heads | `media_answer_write` | `src/media_answer.c` |

## Caps

| Cap | Value | At the cap | One past |
|---|---|---|---|
| part body (`MEDIA_PART_BYTES_MAX`, and the largest `part_bytes` of a store) | 1,048,576 bytes | admitted, stored | 413 at the head; `MEDIA_REFUSED` at `media_part_write`; `media_store_init` false |
| parts per upload (`MEDIA_PARTS_MAX`) | 64 (part numbers 0..63) | `media_done` of 64 parts | part 64 is "not found" (404); `media_done` of 65 is `MEDIA_REFUSED` |
| whole upload (`MEDIA_TOTAL_BYTES_MAX`) | 67,108,864 bytes | | follows from the two caps above: every part but the last is exactly `part_bytes`, so an upload is at most 64 x 1 MiB (a compile-time check pins it) |
| open uploads of a store (`MEDIA_OPENS_MAX`) | 16 | admitted | `MEDIA_BUSY` |
| all files of a store with the open uploads (`cap_bytes`) | set by the root, above 0 | admitted | `MEDIA_FULL`, no byte stored |
| free space after every open upload is stored twice (`reserve_bytes`) | set by the root | admitted | `MEDIA_NO_ROOM`, no byte stored |
| request head (`MEDIA_HEAD_BYTES_MAX`) | 8,192 bytes, request line through the blank line's CRLF | admitted | 431 |
| JSON body of `open` and `done` (`MEDIA_JSON_BYTES_MAX`) | 512 bytes | admitted | 413 |

## Paths

`media_path_parse(bytes, len, &path)` accepts exactly these targets and returns `MEDIA_ROUTE_NONE` (answered 404)
for everything else; on `NONE` the path is all zero.

| Target | Route | `number` | `part` |
|---|---|---|---|
| `/media` | `PAGE` 1 | 0 | 0 |
| `/media/app.js` | `SCRIPT` 2 | 0 | 0 |
| `/media/open` | `OPEN` 3 | 0 | 0 |
| `/media/<upload>/<part>` | `PART` 4 | upload | part |
| `/media/<upload>/done` | `DONE` 5 | upload | 0 |
| `/media/<media>` | `ITEM` 6 | media | 0 |
| `/media/export/<export>` | `EXPORT` 7 | export | 0 |
| `/media/<media>/original` | `ORIGINAL` 8 | media | 0 |

A number is 1 to 10 decimal digits without a leading zero, value 1..4,294,967,295; a part is 0..63 (`0` itself is
the one number with a leading zero). There is no decoding: `%`, `.` segments, `//`, a query, a fragment, a trailing
slash, other case and any other word are "not found" because no accepted shape holds them.

## The request head

`media_head_check(site, head, work, request)` reads `head->bytes[0 .. head->len)`, the bytes read so far (they may
run into the body). It finds the first CRLF CRLF within the first 8,192 bytes:

- none and `len < 8192`: `MEDIA_HEAD_NEED_MORE`, nothing written, the bytes untouched;
- none and `len >= 8192`: refused 431, and `bytes[0 .. len)` are zeroed;
- found: the head is `bytes[0 .. head_bytes)`; it is checked, then zeroed (the token never outlives the call), and
  the bytes after it are left as they were. `work->result` is zeroed too; the token check zeroes its scratch.

Then the first row that holds decides; a refusal writes only `status` (and `allow` for 405) into `*request`:

| # | Check | Status |
|---|---|---|
| 0 | `site`, `head`, `head->bytes` or `work` NULL, an empty origin, or a token configuration `edgetoken_config_ok` refuses (a NULL `request` is `REFUSED` with nothing written) | 500 |
| 1 | request line `token SP target SP HTTP/1.1 CRLF` (single spaces, target bytes 0x21..0x7E); header lines `token ":" OWS value OWS CRLF`, value bytes HTAB, 0x20..0x7E or above 0x7F; every line ends in CRLF (a bare CR or LF, NUL, a control byte, obsolete folding, a blank before the colon all fail) | 400 |
| 2 | any `Transfer-Encoding` or `Expect` line, or a second `Content-Length`, `Content-Type`, `Origin` or `Cf-Access-Jwt-Assertion` line, or a second `Sec-Fetch-Site` line on a method other than GET (names in any case) | 400 |
| 3 | GET: `Sec-Fetch-Site` missing (except for `/media/<media>`, see below), repeated, or neither `same-origin` nor `none` (`none` is an address typed or a bookmark; the page alone may also say `same-site` or `cross-site`, see below); `Origin`, when present, not byte-equal to `site->origin`. Every other method (POST, PUT and the rest): `Origin` missing or not byte-equal to `site->origin`, or `Sec-Fetch-Site` missing or not exactly `same-origin` | 403 |
| 4 | `Cf-Access-Jwt-Assertion` missing; `edgetoken_run` (enforce, always: no log mode) not `EDGETOKEN_OK` (forged, stale, unknown keys, unsynchronised clock: `now_utc` 0 or below) | 401 |
| 5 | the token passes but names no email (a service token) | 403 |
| 6 | the target is not one of the paths above | 404 |
| 7 | the method is not the route's: GET for page, script and media, POST for open and done, PUT for a part (`request->allow` names it) | 405 |
| 8 | GET with any `Content-Length` | 400 |
| 9 | POST or PUT without `Content-Length` | 411 |
| 10 | `Content-Length` not plain digits, with a leading zero, or 0 | 400 |
| 11 | `Content-Length` above 512 (POST) or 1,048,576 (PUT) | 413 |
| 12 | POST without `Content-Type: application/json` (case-insensitive, no parameters) | 415 |
| | otherwise `MEDIA_HEAD_ADMITTED`, status 200, with route, numbers, method, `range`, `head_bytes`, `body_bytes` and the verified email (`email`, `email_len`, NUL-terminated) | |

A GET of a media file may come without `Sec-Fetch-Site`: older iPhones do not send it, and it is not certain that
Safari's video player does. A GET changes nothing, still needs a valid token and the module's decision, and every answer
carries `Cross-Origin-Resource-Policy: same-origin`, so another site cannot use it. A header that is there and says
`same-site` or `cross-site` is refused. The page, the script, exports, POST and PUT always need the header.

The page `/media` is also given to a request that comes from another site: a browser that returns from the sign-in page, or
follows a link, says `cross-site`. The page holds no data, can't be framed and still needs a valid token. Everything it then
asks for is `same-origin`.

## Byte ranges

`request.range` is read for `/media/<media>` only, never for an original. `media_range_parse` takes one range of the unit `bytes`
(`bytes=2-9`, `bytes=2-`, `bytes=-7`); anything else (malformed, several ranges, another unit), a repeated `Range` and
any `If-Range` (no answer carries a validator) is no range, so the whole file is sent. `media_range_apply(range, total)`
gives `WHOLE`, `PART` with `first` and `bytes` (cut at the end of the file) or `PAST`, which is answered 416.

A PUT's `Content-Type` is not read: the sniffed type decides. The status is chosen from these fixed numbers only and
no request byte is ever copied into an answer. Ordering choice: everything structural and the origin come before the
token's RSA check, and the token comes before anything that depends on the path, so a caller without a passing
token learns nothing about routes.

`edgetoken_run` installs mbedTLS's allocator hook: the caller must never call `media_head_check` between a TLS connect
and its close (as `lib/edge/access`).

## Sniffing

`media_sniff(bytes, len)` looks at the first bytes only: JPEG `FF D8 FF` (1), PNG `89 50 4E 47 0D 0A 1A 0A` (2), WebP
`RIFF` at 0 and `WEBP` at 8 (3), WebM `1A 45 DF A3` (5), checked in that order. A file with `ftyp` at 4 is decided by
its main brand, the four bytes at 8, from a fixed list: `isom`, `iso2` to `iso6`, `mp41`, `mp42`, `avc1`, `M4V `,
`MSNV`, `3gp4` and `3gp5` are MP4 (4), `qt  ` (an iPhone's `.mov`) is QuickTime (7). Every other brand is unknown, so
the pictures of that family (HEIC, AVIF) are never taken for a video. Anything else, too short or NULL is
`MEDIA_TYPE_UNKNOWN` (0). Images are 1..3, videos 4, 5 and 7; 6 is an export and never sniffed.

## The store

The root gives the store one `ports_kfs_t` on `<data>/media`. Names are rendered only from integers and hashes, never
from request bytes:

| File | Name | Content |
|---|---|---|
| a staging part | `part-<upload, 8 hex>-<part, 2 hex>` (16 bytes) | the whole body of one PUT, written with `replace` (so it is always whole: old or new, never torn), mode 0600 |
| a stored part | the 64 lower-case hex digits of its SHA-256 | the part's bytes, written only with `replace`, mode 0600 |

- `media_store_init(store, config)`: every port entry the store uses non-NULL and `part_bytes` 1..1,048,576 (the
  production value is 1 MiB; tests and fuzzing use smaller parts) and `cap_bytes` above 0. It counts the stored files
  (`store->used`) and forgets every admission. A store that did not start refuses everything.
- `media_admit(store, upload, bytes)`: before the first byte of an upload, with its whole size (1..64 MiB). The stored
  files and all admitted uploads must fit `cap_bytes`, else `MEDIA_FULL`; twice the admitted bytes (a part exists as
  staging file and as stored file until `media_done` ends) must fit the free space above `reserve_bytes`, else
  `MEDIA_NO_ROOM`. At most 16 uploads are admitted at once, else `MEDIA_BUSY`. An upload admitted twice is
  `MEDIA_REFUSED`. `media_done` that stored the upload, `media_release` and a restart end an admission.
- `media_part_write(store, {upload, part}, body, len)`: upload 1..4,294,967,295, part 0..63, len 1..`part_bytes`, and the
  part must end within the bytes admitted for the upload, else `MEDIA_REFUSED`. Free space must hold `reserve_bytes + len` (`free_bytes` of the port), else `MEDIA_NO_ROOM` and
  nothing is written. A full disk is `MEDIA_NO_ROOM`, any other port failure `MEDIA_DISK`. Writing a part again
  replaces it whole.
- `media_done(store, upload, part_count, &stored)`: part_count 1..64. First every staging part is probed: present,
  parts `0 .. count-2` exactly `part_bytes`, the last 1..`part_bytes`, else `MEDIA_INCOMPLETE` and nothing is written.
  Then each part is read into the store's work window, hashed (SHA-256, and the whole file incrementally) and kept
  under its hash: a file already under that name with the same bytes (compared in 4 KiB chunks) is left alone,
  anything else under the name is replaced (damage), after the same free-space check. Only then are the staging
  files removed; a removal that fails sets `stored.staging_left` and the sweep takes the file later. `stored` gets
  the part hashes, the whole-file hash, the byte count, the part count and the sniffed type of part 0. On any
  outcome but `MEDIA_OK`, `stored` is all zero. `stored.added` has a bit for each part whose file was
  not there before. Staging parts past `part_count` are left for the sweep.
- `media_finish_begin(store, &finish, &stored)` and `media_finish_step`: the same in steps, for a server with one thread.
  `finish` names the upload and its part count. `begin` probes the parts. Each step then stores one part, or removes one
  staging file once all are stored, until `media_finish_ended`. `stored` is complete (`part_count` not 0) after the last
  part. The caller lets nobody write parts of this upload in between. A step that fails leaves the hashes and `added` of the
  first `finish.stored` parts, so the caller can drop them. `media_done` is a loop over these steps.
- `media_sweep(store, open, count)`: removes every `part-` file whose upload is not in `open[0 .. count)`, and every
  `part-` name the store never writes (wrong length, upper-case or non-hex digits, upload 0, part above 63). Run it at
  start (with the open set the module re-issues) and on idle expiry. Other names are untouched.
- `media_part_read(store, hash, window, &bytes)`: the file named by the hash into the caller's window, returned only
  when its bytes hash to the name asked for (as `blobs_window`): a changed, short, longer, missing or larger-than-1-MiB
  file is `false` with `*bytes` 0.

- `media_drop(store, hash)`: removes the file of that hash and gives its room back; a file that is not there is
  `MEDIA_OK`, so a drop can be repeated. A file whose size cannot be read goes too. After such a drop,
  and after one that failed, the store is counted again from its listing; when the listing fails too, it keeps the old
  count and counts again with the next drop. The store doesn't know who still uses the file: see "For
  the next task".
- `media_reap_begin(&reap)`, `media_reap_step(store, &reap, unwanted)`: one pass over the stored files in steps of 256 names.
  It drops each file whose hash `unwanted->known` confirms, asked right before the drop, at most 8 in a step. Staging files and
  other names are left alone. A file that cannot be removed is counted in `reap.missed` and the pass goes on behind it.
  `reap.running` is false after the last step, and after a listing that failed (`MEDIA_DISK`).
- `media_clear(store)`: removes every stored and staging file and every admission, and leaves other names alone. It is
  for exports, which are emptied at every start.
- `media_orphans(store, index, &usage)`: counts the stored files (and their bytes) whose hash `index->known` doesn't
  know. It removes nothing.

Crash safety: a stored part is written only by `replace` (temp, fsync, rename, directory fsync), so after any crash a
name never holds bytes whose SHA-256 differs from it; staging parts are written by `replace` too, so they are whole or
absent (or the older whole body); `done` removes staging files only after every part is durable under its hash. A
crash in the middle of `done` leaves the finals already written and the staging parts not yet removed; a later
`done` finishes (the dedup compare writes nothing again), or reports `MEDIA_INCOMPLETE` once a staging part is gone,
in which case every final of the upload is already durable.

A crash in the middle of a drop leaves the file whole or gone, and `media_store_init` counts again; a `clear` that was
cut off is finished by the next.

## Response heads

`media_answer_write(answer, out, capacity)` writes one whole head and returns its length, or 0 (nothing usable)
when the answer does not hold together or does not fit. Every head has `Content-Length`, `X-Content-Type-Options:
nosniff`, `Cache-Control: private, no-store`, `Cross-Origin-Resource-Policy: same-origin`, `Referrer-Policy:
no-referrer` and `Connection: keep-alive` or `close`. The body is the caller's.

| Kind | Status | Lines |
|---|---|---|
| `PAGE` | 200 | `text/html; charset=utf-8`, CSP `default-src 'none'; script-src 'self'; connect-src 'self'; img-src 'self'; media-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'` |
| `SCRIPT` | 200 | `text/javascript; charset=utf-8`, CSP `default-src 'none'; frame-ancestors 'none'` |
| `JSON` | 200 | `application/json`, CSP `default-src 'none'; frame-ancestors 'none'` |
| `MEDIA` | 200, 206 | `Content-Type` from the type code only, CSP `default-src 'none'; sandbox`, `Content-Disposition` with a file name made of the number and the type: `inline` for the picture and video types of the fixed list (`media-123.jpg`), so that the page can show them without a file on the phone, `attachment` for everything else (`export-123.txt`) and for every original, `Accept-Ranges: bytes` (an export or an original: `none`); 206 adds `Content-Range: bytes <first>-<last>/<total>` |
| `ERROR` | 400, 401, 403, 404, 405, 409, 411, 413, 415, 416, 429, 431, 500, 503, 507 | CSP `default-src 'none'; frame-ancestors 'none'`, no body; 405 adds `Allow` with the one allowed method, 416 `Content-Range: bytes */<total>`, 503 `Retry-After: 2`, 429 `Retry-After: 60` |

Refused: an unknown kind, type, method or status; a status other than 200 for a non-error or 200 for an error; an
error with a body; `allow` set without 405 or 405 without `allow`; a media answer without a known type or a
number, a type or a number on any other kind, a 206 that does
not lie within `total`, is empty or is an export's, `original` on anything but a whole file, a 416 without `total`, and `first` or `total` on any other status.

## For the next task (the listener)

F541b wires a separate listener with its own connection slots (design change 5: slow PUTs and GETs must not starve
`/mcp`), shipping disabled unless its settings key is present. It reads at most 8,192 bytes until
`media_head_check` stops saying `NEED_MORE`, answers a refusal with `media_answer_write` (`ERROR`, `allow` from the
request) and closes; on admission it reads exactly `body_bytes` more (a body longer or shorter is refused and nothing
is stored), passes PUT bodies to `media_part_write`, the email to Front (never enrolling an unknown one), and serves
GETs part by part with `media_part_read`. Memory it owns: one `media_store`, one `media_work`, a 1 MiB body buffer and
a `media_window` per slot that streams.

Two directories: `<data>/media` (uploads, in the backup) and `<data>/exports` (not in it) each get their own
`media_store`, so neither store's sweep, clear or count can touch the other's files.

Dropping a file: a drop can arrive between "the file is stored" and "the item that uses it is recorded", because the
same content may have been uploaded again. The driver therefore keeps the hashes of every upload it has finished and not
yet seen recorded, and answers a drop of one of them without removing it. The file then belongs to the new item; if the
record never comes (a restart), it is an orphan, which is counted and never removed.

Origin rule: browsers send no `Origin` on a same-origin GET (only CORS and non-GET requests carry it) and send
`Sec-Fetch-Site: none` when the page is opened from the address bar or a bookmark, so a GET of the page, the script or
media needs only `Sec-Fetch-Site` (`same-origin` or `none`) and an `Origin` that, when sent, is the configured one.
POST and PUT change state and keep the strict rule: `Origin` equal to `site->origin` and `Sec-Fetch-Site: same-origin`.

## Tests

| File | Proves |
|---|---|
| `tests/media_path_test.c` | the seven shapes; numbers 1 and 4,294,967,295 found, 0 and 4,294,967,296 not; parts 0..63 and not 64; leading zeros, signs, escapes, dots, `//`, queries, fragments, trailing slashes, other words and depths not found |
| `tests/media_head_test.c` | grammar: admitted heads, `NEED_MORE` for every prefix, 8,192 admitted and 8,193 refused 431, 8,191 bytes without an end wait and 8,192 are 431, the head ends at the first blank line, every broken request and header line |
| `tests/media_rules_test.c` | each route and its method, 405 with `allow`, 404, the JSON and part lengths at 1, the cap and one past, 0, missing, non-digits; the JSON type; GET with a length; `Transfer-Encoding`, `Expect`; repeated fields; the fixed order of the checks |
| `tests/media_token_test.c` | the verified email; a service token 403; missing, empty, changed tokens 401; `exp` + 59 / + 60 and `nbf` - 60 / - 61; unknown clock; missing and stale keys; GET with `same-origin` or `none` and with or without `Origin`, GET refusing other, missing and repeated fetch-site values, a media file alone read without the header (but never without the token) and a wrong `Origin` on every GET route, POST and PUT keeping the strict rule, other methods strict; the head and the result wiped; bytes waiting untouched; bad arguments 500 |
| `tests/media_range_test.c` | a range at the start, in the middle, at the end, past the end, malformed, several, longer than 64 bits; only a media file's request carries one; a repeated or conditional range left out |
| `tests/media_sniff_test.c` | each signature, at its exact length and one byte short, one changed byte, the free bytes of WebP and MP4, each brand on the list and the picture brands that are not, HTML and SVG unknown, images vs videos |
| `tests/media_store_test.c` | init limits (`part_bytes` 1, 1,048,576 and 1,048,577), missing port entries, a store not started, staging names and mode, rewrite, part sizes at the cap and one past, upload and part bounds, the reserve at the byte, a full or failing disk |
| `tests/media_done_test.c` | hashes and counts; the sniffed type; two full 1 MiB parts; 64 parts and not 65; missing or misfit parts write nothing; parts past the count; the same content again writes nothing; a damaged final is replaced; no room for a final keeps the staging; failing writes and removals; the read rule case by case, a file above the window |
| `tests/media_sweep_test.c` | removal without an open set, open uploads kept, foreign `part-` names removed, listing pages, refusals and a failing disk |
| `tests/media_reap_test.c` | only confirmed files are dropped, 8 in a step, listing pages, a file that stays is counted and the pass goes on, a listing that fails ends it; the files an upload added |
| `tests/media_space_test.c` | the cap at the byte with stored files and open uploads, the floor at the byte with two copies, 16 open uploads and not 17, no part without an admission or past it, the same content counted once, a new count at init, drop (again, failing), clear over two listing pages with a foreign name kept, orphans counted and kept |
| `tests/media_crash_test.c` | `SIMFS_FAULT_DIE` at every step of `done` (12 steps: two `replace`, two `remove`), of a part write (a new and an existing name) of a sweep (3 removals), a drop and a clear: after reopening no final is unsound, staging parts are whole (old or new) or gone, and `done` or the sweep run again finish the work |
| `tests/media_answer_test.c` | every head byte for byte, every error line, `Allow` for each method, `Content-Range` and `Retry-After`, every refusal, a buffer one byte short |

Fuzz targets (each run once on `toolchains//:linux_fuzz` as the `c_fuzz` test, `-seed=1 -runs=200000`):

| Target | Checks |
|---|---|
| `media_range_fuzz` | any bytes and any length: no range is the whole, a part is not empty and lies within the file, past is past |
| `media_path_fuzz` | any bytes: a found path renders back to exactly the input; a refused one is all zero |
| `media_head_fuzz` | raw head bytes, alone or with a request line, header lines or a target put into a valid head: `NEED_MORE` exactly when no blank line ends within the first 8,192 bytes of a shorter input (bytes untouched); otherwise a known status, an admitted request consistent with its route, method, lengths and the fixture's email, the head (or all bytes on 431) zeroed and nothing after it changed, scratch and result zero |
| `media_sniff_fuzz` | any bytes against an independent model of the signatures and brands |
| `media_store_fuzz` | sequences of part writes, `done`, sweeps, drops, reads, `DIE` at any of the next 9 steps and tight free space on `simfs`, against a model of the staging files: exact outcomes when nothing is armed, a reconciled model after every death, and after every operation no unsound final, no foreign name, every staging file equal to the model every stored hash readable and the count equal to the files |

A run repeats only from the locally built binary with address randomisation off:
`setarch -R buck-out/.../media_store_fuzz__bin -seed=1 -runs=200000 -reload=0 -artifact_prefix=<scratch>/` (the same
for `media_range_fuzz__bin`, `media_path_fuzz__bin`, `media_head_fuzz__bin`, `media_sniff_fuzz__bin`).
