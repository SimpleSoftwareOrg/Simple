# webhead

The checks every signed-in page makes on a request head before it reads anything else. `lib/drv/media` uses it.

It gives:

- the end of the head, 8,192 bytes at most; a longer one is zeroed and reported;
- the request line (`HTTP/1.1` only) and the fields `Content-Length`, `Content-Type`, `Origin`, `Sec-Fetch-Site`, `Cf-Access-Jwt-Assertion`,
  `Transfer-Encoding`, `Expect`, `Range`, `If-Range`, each with its first value and how often it came;
- exact and case-folded comparison;
- the single-field rule: no `Transfer-Encoding`, no `Expect`, no repeated field. `Range` and `If-Range` may repeat, and `Sec-Fetch-Site` may when reading
  (the reading rule then refuses it);
- the origin rules;
- the token check: a person's e-mail, or 401, or 403 for a token without one. The token result and the scratch room are zeroed afterwards;
- the decimal length rule: 400 for anything but plain digits without a leading zero, 413 above the caller's limit;
- the wipe of the head bytes and the token result, which the caller calls when it has finished with the fields.

Origin rules. Writing needs `Origin` equal to the site's and `Sec-Fetch-Site: same-origin`. Reading refuses a different `Origin` and takes
`same-origin` or `none`. The caller says whether the asked address is the page itself (then `same-site` and `cross-site` pass too) and whether
a missing `Sec-Fetch-Site` passes.

Limits: it knows no route, method or media type, and keeps nothing between calls. Fields point into the caller's head bytes and die with the wipe.
A page with two origins or two audiences asks once for each and takes the first that passes.
