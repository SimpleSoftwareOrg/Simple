# pageserve

The driver behind the pages of an application: it takes requests from the tunnel on a loopback port, checks who asks, and answers with a fixed shell, our own files, or the lines of a page.
It knows connections, sign-in, addresses, turns and limits. It knows no page, no block and no drawing engine; what a page says comes from the callbacks in `config.asks`.
It keeps nothing: no event, no store. A restart loses only the requests that were open.

## Addresses

Every address needs somebody who is signed in for this page's own origin and audience.

- `GET /look?...`: the lines of one page (JSON, one value a line, sent as `text/plain; charset=utf-8`, a type that is compressed on the way), written by the callbacks.
- `GET /app/<mark>/<name>`: one of the files of the configuration, by its exact name.
- `GET /app/in`: a small page that says "You are signed in. Go back to the other page."
- `GET` of any other path of `a-z 0-9 / _ . -`, at most 128 bytes, without `..` or `//`, with or without a query: the shell. The bytes are the same for every address and every person.
- Never pages: what begins with `/ui/`, `/cdn-cgi/`, `/app/` or `/pic/`, and exactly `/look`, `/press`, `/text`, `/receipt`, `/pic-ok`.
- `POST /receipt`: what a page tells about its last taps when it is hidden, see "How long a tap took". 404 while the times of requests are off.
- `POST /press` (when `config.presses` is set): accepts one JSON press body (`lib/fmt/pressbody`), checks it through `webhead_write_check`, runs at most two presses at once (body included), and answers 200 `application/json` with `Cache-Control: no-store`. A `who` in the body is handed on as `press.who` with `press.has_who`; the driver does not judge it. When `config.presses` is all empty, `/press` stays off and answers 404 as before.

## The target of a look

`/look?at=/night/2026-12-26&from=/nights&wide=412&line=38&ground=1&holds=p3.9f2c0d1e2a3b4c5d.212.640.9120.7311`

The names stand in any order, each at most once; `at`, `wide` and `line` are needed. A value holds only letters, digits and `/ _ . , ? = -`; nothing is decoded.

- `at`: the address of a page, at most 128 bytes. What follows its `?` goes to the page as it is, parted by `,`. `from`: the page before, by the same rule, or empty.
- `wide`: 200 to 9,999. `line`: 6 to 80. `ground`: 1 for a coarse pointer, else 0.
- `again`: `1` when an open page looks again by itself. The answer is the same; `lib/io/reqtime` counts such a look as a measurement when it is the first name, so that
  it is in no count of what people ask for.
- `emoji`: `1` when the page claims its device draws emoji in colour. The page says it only after its first picture and after the file for emoji has arrived, so the first look of a page never carries it. If the file did not arrive, the page tries again after a later look, at most three times and at least 60 seconds apart. It is a claim, never a right: missing, repeated (even twice `1`) or any other value counts as no and does not refuse the look. A value still holds at most 16 visible ASCII bytes. It may decide only how something is shown and whether a question may be put on a page, never what somebody may do.
- `charts`: only `1`: the page has an engine that draws charts and knows a value that is not known. Without it charts come as text: a page kept from before, or one that could not load the part for charts. It decides only how something is shown.
- `holds`: up to two entries `surface.stamp.components.values.bytes.settings`, parted by `,`; at most 512 components, 2,047 values, 32,768 bytes and
  81,920 bytes of settings each, the most that `screenframe` lets the pages of a phone hold. The last number may be missing.
- `trouble`: what the drawing engine reported since the last look, digits 1 to 8 parted by `,`, each once: 1 signs, 2 unsent, 3 left, 4 other, 5 refused, 6 lost, 7 broken, 8 package.
- `was`: the numbers of presses whose end the page asks for, 1 to 8 parted by `.`, each exactly 32 lowercase hex signs, none twice; anything else, and an empty value, is a wrong look. It is handed to the application as it is (`ask.was`). A look that carries it is the page asking, not a visit: it stands in no count of people or pages of an hour or a night (what it reports in `trouble` is still counted), and it counts in the rate of looks like any other.
- `a2uiRendererCapabilities`: accepted with up to 4,096 visible bytes and passed over, because the engine adds it to every address.

## Order of checks

Head, sign-in and origin, address, method, no body, target, counters. Then the look waits for its turn. Every refusal has the body `{}`.

- 400: a head that cannot be read for certain, a body, a wrong target, or a name behind `?` that the page does not have (`begin` says no).
- 401: no token, a bad or old one, or one made for another page.
- 403: a look or a file asked for by another site, a token without an e-mail (but see The viewer), or a `Host` that is not exactly the one of the page's own
  origin, once and without a port; the proxy has to hand it on as it came. This is looked at after the token and before the person. A link from elsewhere may open the shell.
- 404: a reserved address without an answer. 405: another method than `GET`; before that its `Origin` is checked like that of
  every change, so `HEAD` or `POST` without the page's own `Origin` is 403. 431: a head over 8,192 bytes.
- 429 with `Retry-After: 10`: over a counter.
- 503 with `Retry-After: 2`: the sign-in keys are not loaded or older than a day, the time is not known, the log is not open, or the look failed or took too long.

Somebody who is signed in and whom the application does not know gets the shell and a look like everybody. `person.standing` tells the callbacks, and they write the page with the words for it.

## Counters

For each person in 60 seconds: 120 looks, 90 changes, 60 receipts, 200 pictures. None eats from another. The shell and the files are not counted, and a refused request is not counted.
The mark and `/receipt` are the receipts. 32 persons are counted at once; one more is refused with 429 until a counter is free. All persons with number 0 share one counter.
When `config.presses` is set, presses use `PAGESERVE_KIND_CHANGE` (90 in 60 seconds), and a refused press counts once the person is known.
There is no counter by address, because every request comes from the proxy.

## The viewer

`signin.site.viewer` may name the client id of one service token; NULL means that there is none, and then every service token is 403. This login is no person.
It may only look: the shell, `/app/in`, the files and `/look`, and only with `GET`. The list of these addresses is closed, so a new kind of address is 403 for it until it is
opened by name. `asks.person` is never called for it; the callbacks get the standing `PAGESERVE_VIEWER`, the number 0 and no e-mail.

- Its counters are its own: 10 looks and 60 other requests in 60 seconds, one look at a time, at most four of the eight connections; above that 429. No person's counter is touched.
- Each look that is let in is a line: `viewer 21:00: look 3`, with the count since the full hour. It is in no count of people, pages or troubles; only `failed` counts its failed looks.
- With more than one place for looks the last free one is never its own: a look of it waits until two are free. So a look of it that takes long or `PAGESERVE_WAITS` holds no person up.

## Turns

- One connection holds one request. A look that passed its checks gets a rising number; the lowest is worked on, and only one at a time.
- **A look that waits holds up nobody.** `step` says WAITS when it can do nothing now, such as a source that has not answered yet. Then it is asked again
  after 10 ms, and the next look begins meanwhile, in a place of its own: `asks.places` (up to 8) says how many looks the application can hold open, and
  `turn_to` names the place before every other call for a look. Without `turn_to` there is one place; the others wait, but the loop does not spin.
  How long a source may wait is the application's business (`pageblocks`: 1,000 ms); the five seconds of a look go on.
- **To connect an application, give it all 8 places**: `places` 8, one `pageblocks` (or the like) for each, and `turn_to` that only notes the number. Memory
  between two steps can be shared by all of them, because only one look is worked on at a time. With 8 places somebody waits for a place only when 8 looks
  wait for slow sources at once; then the ninth begins when the first of them ends. After `drop` nobody waits for
  the answers of that place any more: what no other place asks for is thrown away.
- One turn of the loop accepts up to eight connections, reads heads, makes **one** step of one look and sends what the clients take.
- `begin` gets the ask; its strings stay until the answer is written. `step` appends to the same text until it says DONE, at most 114,688 bytes in all. FAILED, an empty text or one that does not fit gives 503.
- `drop` is called when the client went away, the five seconds of a look were over, the text did not fit or the server started anew while the look was being worked on. It is never called after DONE or FAILED, nor after a `begin` that said no.
- The driver is never busy, so a look does not stop other drivers from taking work. With little disk space looks go on, because they write nothing.

## Lines for the operator

- `page <name>: a step took <n> ms`: a step over 20 ms, at most once a minute.
- `slow answer: page <name> <n> ms, outside calls <m> ms, own work <k> ms`: a look that was answered after more than 100 ms. `n` counts from the
  moment the connection was taken until the last step, together with the outside calls that kept the server away just before it was taken, because the
  client may have waited behind them (so `n` and `m` are at most what the client waited there). `m` is the time in which the driver for outside calls held the
  loop (`outside_ms` of `drv_turn`), `k` the sum of the steps. The page is named like below; a look of the look-only login is `viewer`.
  A line with `m` and `k` near 0 is a client that connected and asked late, or took its answer slowly; the server was not slow.
- `slow answers: <n> more in a minute, left out here`: at most 20 of the lines above are written in the 60 seconds that begin with the first one; this
  line follows when they are over, if there were more.
- At the first signed-in request after a full hour, if there were looks:
  `looks 21:00: tonight 14, night 6, menu 2, trouble 1:3 6:1` and
  `slow 21:00: page tonight 7000 us, read calendar.night 1400 us, failed 1, limited 0`.
- At the first signed-in request after noon, if there were looks: `night 2026-12-26: people 5, phone 40, wide 6, presses 12`.

The hours are those of `config.base_offset_s` with the summer time of the EU. A page is named by `asks.page_name` and a read by `asks.slowest_read` (which may be missing), both asked after the last step.
A name has 1 to 24 signs of `a-z 0-9 _`, for reads also `.`; any other is told as `other`, and so are refused looks, looks of people who are not known, and the 33rd name of an hour. So no line holds a day, a person or a searched word, as long as the application gives plain names.
The time of a page is the sum of its steps. The clock has whole milliseconds, so the last three digits of it are 0.
`phone` is a width under 600. `people` counts at most 128. `presses` is 0 until presses exist. A restart loses the hour and the night so far.

## The mark

The mark is the first 12 hex digits of SHA-256 over the SHA-256 digests of the files, in their order.
It is worked out at the start. `config.files_mark` holds 12 signs that stand in the shell for it, and every one of them is replaced; a shell without them does not start.
A file under the present mark may be kept by the browser. Under another mark the present file is given and may not be kept: a shell from before a restart must not stay without its script.

## A page that stands alone

A shell that holds the line `<meta http-equiv="Cross-Origin-Embedder-Policy" content="require-corp">`, byte for byte, is sent with that header. Together with
`Cross-Origin-Opener-Policy: same-origin`, which every answer has, its page is cross-origin isolated: shared memory and a finer clock. Browsers pass over the line itself.
Such a page starts a worker only from a file that was sent with the same header, and a kept file keeps the headers it came with. So every file has the header, whatever
the shell says, and the wish goes into the mark as one digest more: no file that a browser kept from before is asked for again. What the proxy serves (`/ui/`) needs the
header from the proxy, before the first browser takes those files. The way back is the line taken out of the shell.

## How long a tap took

Only while the listener has a line of [`lib/io/reqtime`](../../io/reqtime/README.md) (`plis_times`):

- Every answer to `/look` and `/press` of a person says `Request-Number: <n>`. `n` is `began_us` of its own row there, so it is the time at which the
  request came, and nothing about who asked. Each is higher than all before it since the program started, also when the clock is set back.
- A look may carry the header `Felt` ([`felt`](felt/README.md)): one to four finished taps, only numbers. Each is kept as one row of 112 bytes.
  A page that is hidden may send the same header with `POST /receipt`, without a body, and gets `{}`. A wrong `Felt` is passed over and costs the request
  nothing. It is read after every check of the request, so a refused one leaves none.
- The last 1,024 numbers are held in memory with the person who got each. A number that this person was not given, or that is no longer held (also after a
  restart), is written as 0; the times of the tap stay. No row says who told it.
- The login that only looks gets no number, and its `Felt` is passed over.

Without the line there is no number, `Felt` is passed over and `/receipt` is 404. The body of a look is the same in every case.

## Presses

When all callbacks of `config.presses` (`begin`, `step`, `drop`) are given, `/press` accepts `POST` only (anything after `/press`, including a query, is 400; another method gets 405 with `Allow: POST`, a typed address too; wrong `Content-Type` gets 415; length over 16,896 gets 413). When off, `/press` stays 404.
Order of checks: head, sign-in and origin/host, look-only login (403 for every `POST` and for `/press`), person (not known, left or paused: 403 at once), rate, method, `webhead_write_check`, disk space, place, body (5 seconds in all from the end of the head, however slowly it comes; extra bytes after `Content-Length` get 400).

| Refused because | Status | Answer |
|---|---|---|
| little disk space (`turn.low_space`), asked at the head and once more right before `begin` | 503, `Retry-After: 60` | `{"outcome":"busy","words":"No press can be taken just now. Look at the page in a minute."}` |
| this person has a press at work already, counted from the end of its head | 409, `Retry-After: 1` | `{"outcome":"busy","words":"One moment, the first is still running."}` |
| both places are taken by two others | 503, `Retry-After: 1` | `{"outcome":"busy","words":"One moment. Look at the page, and press again if it is still open."}` |

None of the three says that nothing was changed: the server does not know whether the same number was done before, only the taker does.

`PAGESERVE_PRESS_PLACES` (2) is for two people who may press. It grows with the people let in: with one press a person, a place is needed for each who presses at the same moment.

**Rules for whoever takes the presses:**
- A second `begin` comes while the first press is still open. `begin`, `step` and `drop` all name the press by its `pageserve_press_handle` (ticket, person, place). Keep what an open line needs for each `place` and never ask which press was the last one.
- `step` writes into `answer->text` and puts the handle **from its own record of that press** into `answer->handle`. The server compares it with the press of this connection and person before it writes one sign. When they differ, nothing of the answer is sent, the person reads "unknown" and the journal says that it happened.
- `ticket` grows by one with each look and press and is new after a start; with `starts` it names one press.
- `drop` means only that nobody listens any more. The press itself goes on and must not be undone.
- `drop` frees the place at once, so the next `begin` may name the same place, or the same person, while the dropped press is still at work. Keep the state of work that runs by `ticket` until it ends, never in the state of the place; what is kept for a `place` serves only the answer to an open line.
- The server lets one press a person through at a time, but counts open lines, not work. Whoever cuts the line and presses again has two at work: a `begin` for a person whose earlier press still runs is the taker's to refuse, with words in the answer.
- The person is looked up at the head. Up to 10 seconds pass until `begin` and the answer, so the module that writes asks for the right again.

No refusal reads the body into the program or echoes any part of it.
Presses and looks take turns so a press never waits behind more than one look.
`FAILED`, empty output, overflow, a refused `begin`, or no answer after `PAGESERVE_WORK_MS` answers 200 `application/json` with `{"outcome":"unknown"}`.
`drop` is called once when the line is cut during `PAGESERVE_WORKING`, when the time is over, and at a restart.
No name, number, body or address of a press is written to the journal; `presses` in the night line counts presses handed to the taker.

## Limits

- Eight connections, one request each; sixteen more wait in the listener. The head has 8,192 bytes and ten seconds.
- A client that takes no byte of an answer for ten seconds is cut, and every answer ends after thirty seconds. Time in which the server itself was away is not counted against a client.
- A refusal to somebody who is not signed in is closed at once, also when the client does not read it. So strangers hold no place.
- A look has five seconds from the moment it waits, else 503.
- At most 10 files; the shell has at most 4,096 bytes.
