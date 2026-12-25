# webhead

The checks every signed-in page makes on a request head before it reads anything else. `lib/drv/media` uses it.

It gives:

- the end of the head, 8,192 bytes at most; a longer one is zeroed and reported;
- the request line (`HTTP/1.1` only) and the fields `Content-Length`, `Content-Type`, `Origin`, `Sec-Fetch-Site`, `Cf-Access-Jwt-Assertion`,
  `Transfer-Encoding`, `Expect`, `Range`, `If-Range`, `Host`, each with its first value and how often it came;
- exact and case-folded comparison;
- the single-field rule: no `Transfer-Encoding`, no `Expect`, no repeated field. `Range`, `If-Range` and `Host` may repeat (a caller that reads `Host` counts it itself), and `Sec-Fetch-Site` may when reading;
- the person check: the origin rule and then the token, both against one site. It gives a person's e-mail, or the viewer, or 401, or 403;
- the decimal length rule: 400 for anything but plain digits without a leading zero, 413 above the caller's limit. `0` passes only if the caller says so;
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

Limits: it knows no route, method or media type, and keeps nothing between calls. Fields point into the caller's head bytes and die with the wipe.
