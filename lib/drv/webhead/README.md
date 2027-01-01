# webhead

The checks every signed-in page makes on a request head before it reads anything else. `lib/drv/media` uses it.

It gives:

- the end of the head, 8,192 bytes at most; a longer one is zeroed and reported;
- the request line (`HTTP/1.1` only) and the fields `Content-Length`, `Content-Type`, `Origin`, `Sec-Fetch-Site`, `Cf-Access-Jwt-Assertion`,
  `Transfer-Encoding`, `Expect`, `Range`, `If-Range`, `Host`, `Cookie`, `Felt`, `Felt-Links`, each with its first value and how often it came;
- exact and case-folded comparison;
- the single-field rule: no `Transfer-Encoding`, no `Expect`, no repeated field. `Range`, `If-Range`, `Host`, `Cookie`, `Felt` and `Felt-Links` may repeat (a caller that reads `Host` counts it itself), and `Sec-Fetch-Site` may when reading;
- the person check: the origin rule and then the token, both against one site. It gives a person's e-mail, or the viewer, or 401, or 403;
- the decimal length rule: 400 for anything but plain digits without a leading zero, 413 above the caller's limit. `0` passes only if the caller says so;
- the writing-request rule (`webhead_write_check`): no `Transfer-Encoding`, no `Expect`, no repeated single fields, exact `Origin`, exact `Sec-Fetch-Site: same-origin`, method `POST`, case-folded `Content-Type: application/json` without parameters, and `Content-Length` from 1 to the caller's limit;
- the wipe of the head bytes and the token result, which the caller calls when it has finished with the fields.

Every check returns 0 to pass, or the status to answer with, and the compiler refuses a caller that ignores it. A refusal leaves the outputs empty.

Each rule counts the headers it relies on itself: a repeated `Origin`, `Sec-Fetch-Site`, token or `Content-Length` never passes, even if the
single-field rule was skipped. Writing and the token need their headers exactly once.

Origin rules. Writing needs `Origin` equal to the site's and `Sec-Fetch-Site: same-origin`. Reading refuses a different `Origin` and takes
`same-origin` or `none`. The caller says whether the asked address is the page itself (then `same-site` and `cross-site` pass too) and whether
a missing `Sec-Fetch-Site` passes. A zeroed `webhead_asked` means writing, the strictest rule.

One site is one pair of origin and audience. The person check never takes the origin from one and the audience from another. A page with two
sites chooses the whole pair; do not build a site from parts of two.

The e-mail goes into the caller's room with a NUL after it; an address that does not fit is 403. The scratch room and token result are zeroed
after the token is read.

A site may name one viewer: the client id of a service token (`site.viewer`, NULL for none). Then a token without an e-mail and with exactly this client id
passes for reading, sets `person.viewer` and gives no e-mail; for writing it is 403. Every other service token is 403, as without a viewer. Beside a named viewer a token
with an e-mail and a client id is 403 too; without one it counts as the person, as the token check says.

## Passkey sessions

`signer.sessions` is optional; without it nothing below holds. With it a good session (`lib/edge/sessioncheck`) names a person as a token
does. The origin rule comes first, for both.

| Token | Session | Answer |
|---|---|---|
| none | good | the address of the session |
| good | none, or of the same person | the address of the token |
| good | of another person | 403 |
| bad or repeated | any | 401 |
| none | none | 401 |

- The caller gives `address`, which opens the sealed address of a person; what it cannot open is no session. Letters are compared without case.
- A second `Cookie` line opens nothing, but it is no error: the token still counts.
- A site with neither issuer nor audience has no outside sign-in: only sessions count, and a token is not looked at. Ask
  `webhead_site_sound` at the start: it refuses a site with neither, a half one, and sessions with a hole.
- `now_utc` has whole seconds, so a session ends up to one second early, never late.
- A session in use is told to `used` of `sessioncheck`, which keeps it alive.
- Two people are 403, and the address of the token is zeroed in the caller's room.
- The viewer is a program: beside a session it is 403.
- `webhead_wipe` takes the cookie with the head. A copy that a caller made elsewhere is his to wipe.

Limits: it knows no route, method or media type, and keeps nothing between calls. Fields point into the caller's head bytes and die with the wipe.
