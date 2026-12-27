# lib/edge/sessioncheck

Who is behind this request? A request with a good session gets its person, every other one gets nothing. Pure: the lists of sessions and
people, the time and the function `used` come in; nothing is kept between calls.

`sessioncheck_run(setup, request, person)` is true only when all of this holds. Otherwise it is false, `person` is all zero, and `used` is
not called. It gives no reason.

| Rule | Detail |
|---|---|
| The setup is whole | `sessions`, `members` and `used` are there. Without `used` sessions would end after 30 days although they are used |
| The time is known | `now_known`, and `now_us` (microseconds since 1970) above 0 |
| A change comes from our own page | `Origin` exactly once and equal to `origin`, `Sec-Fetch-Site` exactly once and `same-origin`, as in `lib/drv/webhead`. Without an own `origin` nothing can be changed |
| One cookie `__Host-door` | one `Cookie` field, and the name once in it, also when one of two has no value |
| 43 signs of base64url | no other length, no other sign, no quotes; the two spare bits of the last sign are zero, so each token has one spelling |
| The session is known | the SHA-256 of the 32 bytes stands in `passkeys_sessions` |
| It has not ended | `until_us` is later than now; at exactly its end it is over |
| Its person is still there | in `people_members`, with an address no longer than its room |

A zeroed request asks for the strictest rule: something is changed. **With `reading` the origin is not looked at**; the caller has its own rule for
reading.

**What it gives.** Person, session, kind of session, passkey, address, and the row of the person (`member`). The address is given *as it is
held*: normally sealed, because the events hold no address in plain text (`lib/mod/members/catalog`). Who needs it plain opens it with the key of
the person; `member` has the version of that key and the keyed digest. `member` and `address` point into the state and are good as long as it is not
changed.

**Keeping a session.** A session ends 30 days after its last use (`SESSIONCHECK_LIFE_DAYS`). So when 29 days or less are left, its end has not been
moved for a day, and `used(used_context, session)` is called. It is called again at each request until the state shows the moved end; the driver
behind it writes one `passkeys.session_kept` a day. This package writes no event.

**Same time.** Each request compares the digest with every session in the list, all 32 bytes, and stops nowhere early. No test measures this time.

`sessioncheck_wipe(bytes, len)` takes the whole request, after its fields were read and before anything of it is stored. The fields point into the
same bytes, so the cookie is gone from them too.

- In the head (all bytes, when its end is missing) each value behind `__Host-door=` becomes zeros, up to the next `;` or the end of the line.
- 43 signs are looked for in the whole request, body included, and wiped there as well: those of the first cookie with exactly this name and a
  value that is long enough; without one, of the first such value above. For further values this is not done, so many cookies cost no extra work.
- Everything else stays as it is, also a body that only talks about the cookie.

Limits: it reads no HTTP head. The caller gives each field with how often it came; a caller that knows only the first of two must not say 1.

Tests: `sessioncheck_person_test`, `sessioncheck_state_test` (damaged or missing state), `sessioncheck_cookie_test`, `sessioncheck_origin_test`,
`sessioncheck_used_test`, `sessioncheck_wipe_test`, and `sessioncheck_cookie_fuzz` for the cookie line. People and tokens in them are invented.
