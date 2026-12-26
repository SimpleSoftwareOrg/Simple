# lib/view/doorpages

Five small plain pages for signing in, a new passkey, one act, what waits and an invitation, each with one clear button (the act has two). They work on phones and computers, show an act whole and only as text, and say in clear words what went wrong.

## Files and addresses

The package embeds seven static files with no outside address, no frame, no inline style and no inline script. `doorpages_at` returns each row and `doorpages_headers` holds the response headers (`Content-Security-Policy` including `trusted-types 'none'` and `frame-ancestors 'none'`, `Permissions-Policy`, `Cache-Control: no-store`, `Referrer-Policy: no-referrer`, `X-Content-Type-Options: nosniff` and `Cross-Origin-Resource-Policy: same-origin`).

| Index | Address | Content type | Number behind |
|---|---|---|---|
| 0 | `/door` | `text/html; charset=utf-8` | no |
| 1 | `/door/add` | `text/html; charset=utf-8` | no |
| 2 | `/door/act/` | `text/html; charset=utf-8` | yes |
| 3 | `/door/waiting` | `text/html; charset=utf-8` | no |
| 4 | `/door/invite` | `text/html; charset=utf-8` | no |
| 5 | `/door/door.js` | `text/javascript; charset=utf-8` | no |
| 6 | `/door/door.css` | `text/css; charset=utf-8` | no |

The application gives the bytes to the driver; a driver may not use `lib/view`.

These pages are opened by an ordinary link, never inside a frame.

## Rules

Text from the server is always placed as text only (`textContent`), never as HTML. Elements are created with `createElement`. An invitation code behind `#` is read into memory and removed from the address line at once with `history.replaceState`. If a step inside `runWork` throws, `runWork` catches it, sends no error text to the page or the server, shows the words for an unsupported browser (`TypeError`) or trying again (other errors), and frees the buttons again. Links use `--link` in both colour schemes so they reach a contrast ratio of at least 4.5 on their backgrounds; buttons keep `--go` unchanged (`#fff` on light `--go` is 4.10).

## The talk with the driver

Every request but the `GET` is a `POST` with JSON. Every answer has a JSON object as body, at least `{}`. Bytes are base64url without `=`.

| Address | Sent | Answer 200 |
|---|---|---|
| `/door/begin` | `{"for":"signin"}` | `challenge`, `rpId`, `timeout` (ms), `allow` (empty list) |
| `/door/begin` | `{"for":"act","act":N}` | the same, `allow` filled, `text`, `beside` (list of lines, may be empty), `asker` (words, "an agent" for an agent), `until` (seconds since 1970, the end that `acts_end_asked` gives) |
| `/door/finish` | `id`, `clientData`, `authData`, `signature`, `user` (`""` when the device gives none) | `next`, an address to go on, may be missing |
| `/door/add/begin` | `{"way":"code","address":A,"code":C}`, `{"way":"invite","code":C}`, `{"way":"second"}` or `{"way":"second","act":N}` | `challenge`, `rpId`, `user` {`id`, `name`}, `exclude`; for `second` without `act` only `{"act":"N"}`: touch that act first |
| `/door/add/finish` | `id`, `clientData`, `authData`, `name` (of the device) | `next`, as above |
| `/door/act/N/refuse` | `{}` | `{}` |
| `GET /door/waiting/list` | | `{"acts":[{"act":"N","text":T,"asker":W,"until":S}]}`, at most 64 |
| `/door/invite` | `address`, `name` | `link` |

- `beside`: the text of an act names people, machines and papers by number only, and the page writes the name beside it (`lib/mod/acts/catalog`). The driver opens the names and gives one line for each, such as `Person 7: Ada`. They are not part of the text that is signed.
- Other answers: 400 not accepted (one answer for every reason), 401 not signed in, 403 may not (`text` may say why), 404 over or never there, 409 changed, 429 too many, all others: not now.
- A touch that does not count: `/door/finish` for an act answers 200 only after `acts.accepted`. After `acts.not_counted` it answers by `why`: 1 is 403 with `text`; 2, 3 and 4 are 404; 5 is 409; 6 is 503.
- An act number is a string everywhere in the script. It has up to 19 digits, more than a number of JavaScript can hold. Only in the two bodies above it stands as a number without quotes, joined by `withAct` rather than `JSON.stringify`. Every act number, from the address, from `?act=` or from an answer, must fit `/^[1-9][0-9]{0,18}$/` before it is used.

## Tests and pictures

`doorpages_files_test.c` checks the seven table rows, forbids outside addresses and unsafe DOM sinks in the embedded files, checks that text colours in `door.css` (other than the unchanged `#go` button) reach a contrast ratio of at least 4.5 in both schemes, and compares `doorpages_headers`.

`test_doorpages.py` needs a Chrome, and the checks of the repository do not run it: whoever changes a page runs it.

To run the browser tests and write the 30 pictures (5 pages at 320, 768 and 1,440 px, light and dark):

    DOORPAGES_PICTURES=/path/to/pictures python3 -B lib/view/doorpages/tests/test_doorpages.py -v

Set `DOORPAGES_BROWSER` if Chrome is not at `/usr/bin/google-chrome`.
