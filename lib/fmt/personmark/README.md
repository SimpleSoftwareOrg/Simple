# lib/fmt/personmark

Is this the same person in another application? Two programs number their people differently. What they have in common
is the mail address that each of them has checked itself. `personmark_make` turns address and version into a mark of 32
bytes, `personmark_is` says whether a mark belongs to an address. Pure: no allocation, nothing is kept.

The mark is HMAC-SHA256 (`lib/fmt/hmac`) with a key that our applications share, over these bytes:

| Bytes | What |
|---:|---|
| 8 | the words `person 1` |
| 32 | digest of the version |
| 1 | length of the address, 1 to 254 |
| 1 to 254 | the address, its 26 ASCII letters made small, every other byte as it is |

Marks lie in stored events, so these bytes never change; `personmark_pinned_test` holds three of them.

- Two addresses are equal here when `caller_email_equal` of the front door says so. One difference: an empty address is
  nobody here. So is one above 254 bytes.
- A mark fits one version only, so the marks of two releases cannot be laid side by side.
- When `personmark_make` says no, the mark is all zeros, and zeros are nobody. This needs no line of its own in
  `personmark_is`: no address with such a mark is known, and nobody can search for one without the key.
- The mark is compared over all its bytes, without an early end, and always with both keys.
- The mark is no secret and gives no right. It only chooses a version.

## The key

32 random bytes. Without a key, or with one of another length, no mark is made and none is tested: the change is on for
nobody. The caller says the reason once, at its start.

`personmark_keys` holds the *current* key and at most one *other*. Marks are made with the current one and compared with
both; each of the two counts by itself. So a key is changed without losing a person:

1. Every application gets the new key as the *other* one.
2. When all have it, the new key becomes *current* in all, and the old one the *other*.
3. When no release with a mark of the old key runs any more, the old key is destroyed. Its marks are nobody from then on.

Inside a step the order of the applications does not matter. After a theft, step 3 is done at once, and running releases
for one person begin anew. Old marks are never made again.

## Rules for callers

- The address comes only from the identity that the front door has checked for this request. Never a claimed address
  (`log` mode), a header, a cookie or an argument.
- A program with the local token is no person: it gets the old version.
- The key lies in the store of secrets of each application. Never in an event, a saved state, a log line or a setting
  that is printed. Only drivers and the front door hold it. A module gets the finished mark or the number of the person.
- Somebody who has another address in the application is not found, and the change is on for nobody.
