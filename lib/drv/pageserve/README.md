# pageserve

The driver behind the pages of an application: it takes requests from the tunnel on a loopback port, checks who asks, and answers with a fixed shell, our own files, or the lines of a page.
It knows connections, sign-in, addresses, turns and limits. It knows no page, no block and no drawing engine; what a page says comes from the callbacks in `config.asks`.
It keeps nothing: no event, no store. A restart loses only the requests that were open.

## Addresses

Every address needs somebody who is signed in for this page's own origin and audience.

- `GET /app/<mark>/<name>`: one of the files of the configuration, by its exact name.
- `GET /app/in`: a small page that says "You are signed in. Go back to the other page."
- `GET` of any other path of `a-z 0-9 / _ . -`, at most 128 bytes, without `..`, with or without a query: the shell. The bytes are the same for every address and every person.
- Never pages: what begins with `/ui/`, `/cdn-cgi/`, `/app/` or `/pic/`, and exactly `/look`, `/press`, `/text`, `/receipt`, `/pic-ok`.

## The mark

The mark is the first 12 hex digits of SHA-256 over the SHA-256 digests of the files, in their order.
It is worked out at the start. `config.files_mark` holds 12 signs that stand in the shell for it, and every one of them is replaced; a shell without them does not start.
A file under the present mark may be kept by the browser. Under another mark the present file is given and may not be kept: a shell from before a restart must not stay without its script.

## Limits

- Eight connections, one request each; sixteen more wait in the listener. The head has 8,192 bytes and ten seconds.
- A client that takes no byte of an answer for ten seconds is cut, and every answer ends after thirty seconds. Time in which the server itself was away is not counted against a client.
- A refusal to somebody who is not signed in is closed at once, also when the client does not read it. So strangers hold no place.
- At most 8 files; the shell has at most 4,096 bytes.
