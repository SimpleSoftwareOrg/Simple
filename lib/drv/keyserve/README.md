# keyserve

The driver behind the page on which an owner types the access keys of outside services.
It takes requests from the tunnel on a loopback port, checks the person, changes the key book through `lib/drv/secrets` and tells the log.

A typed value goes to the key book and nowhere else.
No answer, event, operator line or error holds a value, a part of one, or its length.
A key is shown by the first four bytes of its fingerprint only.

## Requests

Every address needs an owner who is signed in through Cloudflare Access for this page's own origin and audience.

- `GET /keys`, `/keys/app.js`, `/keys/app.css`: the three files from the configuration.
- `GET /keys/list`: the caller's e-mail, the run and one row for each rule.
- `PUT /keys/<run>/<number>/<change>`: sets the key. The body is the value itself, 1 to 1,024 bytes.
- `POST /keys/<run>/<number>/<change>/back`: brings the previous value back. The body is empty.
- `POST /keys/<run>/<number>/<change>/remove`: removes the key. The body is empty.

- `GET /keys/screen`, `/keys/screen/again`: the key page as A2UI lines (`application/jsonl`), written by `config.screen`; `/again` sets `again`.
- `GET /keys/shell.js`: the bytes of `config.shell`.

The writer gets the caller, the run and, for each rule, the key's facts. It never gets a value.
It runs on the driver's thread, keeps nothing after it returns, and writes into the connection's text room (32,767 bytes), wiped like the list's.
`view.room` (`KEYSERVE_ROOM_BYTES`, aligned to 16) is the driver's memory for the writer to work in. It is the writer's during one call; what lies in it before is not defined.
Without a writer the screen addresses, and without a shell `shell.js`, answer 404.
A writer that returns false, a text that does not fit, or a key book that cannot be read gives 503 with `{}`: no part of the text is sent.
Reading has no rate limit; the limits count changes.

A change is answered with the key's new row and `logged`. `"logged":false` means: changed, but not yet in the log.
`PUT` and `POST` need `Content-Type: text/plain` and a `Content-Length`.

`<change>` is the change number the list showed for that key, and 0 for a key that was never set.
The number only goes up and is never used twice in one key book, so a request that is sent again is refused with 409.
`<run>` is 32 hex digits that the list showed: 16 random bytes, drawn at each start of the server and kept in memory only.
A lost key book counts from 0 again. A book is read at the start only, so after a loss the run is another one and an old request gets 409.
Both are compared before the body is read and again when the key is written.
After a lost answer the page gets 409, loads the list again and sees who changed the key and when.

## Answers

Every refusal has the body `{}`, with one exception under 503. Refusals before the change are given before a byte of the body is looked at.
A refusal without a known owner is closed at once, also when the client does not read it. So strangers hold no place.

- 400: a head that cannot be read for certain, a wrong length, or more bytes than told.
- 401: no token, a token for another page, or sign-in keys that are too old.
- 403: not an owner, another origin, or a request that this page's own script did not make.
- 404: no such address or key number. A missing or malformed run or change number is a wrong address.
- 405, 411, 413, 415, 431: wrong method, no length, too long, wrong type, head over 8,192 bytes.
- 409: the list has changed, the server has started again, the value is the same, or there is no previous value.
- 412: the bots of two accounts (live, test, staff) would be the same bot. Nothing is changed; the answer names no value.
- 422: the value has the wrong form for this key.
- 429: over the limits below.
- 503: nothing can be changed now. See the failure cases. The body `{"unknown":true}` means: not known whether the key was changed.

## Limits

- Four connections, one request each. The head and the body have ten seconds each.
- A client that takes no byte of an answer for ten seconds is cut.
- One change at a time. A change runs from the second check to the event without a pause.
- Ten changes and thirty refused changes in ten minutes for each person. Eight persons are counted.
  The counters start again with the server.
- The answer has room for 32 rules with the longest texts.

## Start

After the log is read, the driver compares the key book with what the log knows, one event a turn.

- The book has a higher number: `found at start`, with the person and the time from the book.
- The book has a lower number: `missing at start`, then `found at start`.
- The log knows a key and the book does not: `missing at start`, once.

Then it tells the page's address if the log has another one. Until all this is done, changes are refused with 503.

## Failure cases

- The clock is not known, disk space is low, or an event still waits: 503 before the key book is touched.
- The event of a change is not valid: 503 before the key book is touched. It is written and checked first.
- Writing the key book fails: the book is read again and what is really there counts.
  - The old book is there: 503, and the old key stays.
  - The new book is there (only the last sync failed): the change is in force, also a removal, and is answered with 200.
  - Neither can be shown: 503 with `{"unknown":true}`. The key is out of use until the server starts again.
    The other keys stay in use; the list and every change give 503 until then.
- The key book is damaged: the list and every change give 503. To start a new book, move the file away, create the
  empty file `keys.new` beside it (`lib/drv/rootkeys/README.md`) and start again.
- The server stops between the book and the event: the next start tells it as `found at start`.
- The host does not take a checked event after the book was written: 200 with `"logged":false`. The next start tells it.
- The key book is lost: numbers start again at 0, and the new run refuses every request from before.
- No random bytes at the start: `keyserve_init` fails and there is no page.
- After a failed last sync a power cut can still bring the old book back. The next start then tells it.

## Wiping

The body is wiped after success, refusal, a cut connection and a time-out.
Bytes of a body that arrive together with the head lie unread in the head's buffer, which is wiped with the answer.
Bytes that arrive after a refusal of an owner are thrown away and wiped at each read.
A closed connection's whole slot is wiped. The wipe writes through a volatile pointer, so the compiler keeps it.
Buffers of the kernel are out of reach. Core dumps and swap are closed by the service's unit, not here.

## Wiring

`keyserve_config` takes the ports and three questions about the log: who is an owner, which change is known, the known page address.
`events.changed` and `events.page` write the two events as bytes and return 0 for an event that is not valid.
`events.valid` runs the catalog's check of layout and values on those bytes. An event the host refuses would stop the server.
`random` must be the system's random source.
