# posting_approval

Pure shared helper for `systems/posting`: what an approval covers, the button's address, and the mark of a post without an
event. It holds no state and does no I/O. `posting.content`, `editorial.posts` and `editorial.posting_compose` use it.

## The approval's hash (version 3)

`posting_approval_hash(facts, out)` gives 32 bytes, two halves of 16. Each half is the start of a SHA-256 over the tag
`POSTHASH` 3, the half's number and the content hash. `posting_approval_content_hash` in `posting_content_digest.h` makes that one: text, pictures with
their addresses, language.

| Half | Covers besides | Checked by |
|---|---|---|
| 1 | nothing | `editorial.posts` in its fold, and `posting.content` |
| 2 | the button's status and address; whether the post has an event; the event's start; title and end where the channel sends them as fields | `posting.content`, which holds the event |

`posts` does not know the event, so it checks the first half with `posting_approval_covers_content`. An approval in an older
form (the content hash itself, or the form before it) is never equal to one of version 3.

On a channel that sends no event fields the stored hash of an approval does not hold the title and the end. `posting_approval_around` gives the
second half with them for every channel. `show` prints it as the second half of `content_hash` and `approve` takes no other
(`approval_words`), so an event renamed after `show` needs a new `show`. `posting.content` notes it when the approval is stored and
compares it before a call, so that an event renamed after the approval stops the send everywhere. It is in no event and changes no
stored hash.

The event's status is not in the hash. It is looked at when the approval is checked.

## Why an approval does not hold

`posting_approval_why` names the causes. `EVENT_BEGUN` stops only a send that is repeated after a lost answer. `UNCLEAR` means
that the answer to a send of another revision was lost: a send now could be a second message. `posting.content` finds them; the
words are in `editorial/approval_words`.

## Pictures

A post goes out with all its pictures or not at all. `posting_approval_pictures_why` in `posting_approval.h` answers with one of
two causes: more pictures than the channel sends in one post (`PICTURES_OVER`), or a picture without an address under the picture
base (`PICTURE_UNUSABLE`). `posting_approval_pictures_max` holds the most per service:

| Service | Most pictures |
|---|---|
| 1 Telegram, 2 Viber, 3 Google, 4 Facebook | 1 |
| 5 Instagram | 10, a story 1 |
| any other | no limit of its own |

The channel's own `image_max` can lower this number and never raises it.

## The button's address

`posting_content_button_of(base, slug, &button)` in `posting_button.h` is the only place an event page's address is put together.
`base` is the route id of kind 8 (`other`), `slug` is the event's slug. The address is base, slug, `/` (at most 121 bytes).

| `status` | When |
|---|---|
| `NONE` | no `base`: there is no button |
| `ADDRESS` | `address` holds `len` bytes |
| `BAD_BASE` | not `https://` host, optional numeric port and path ending in `/`; or it holds a user part, `?`, `#` or `\` |
| `NO_SLUG` | the event has no slug |
| `BAD_SLUG` | over 56 bytes, or a byte outside `[a-z0-9-]` |

## A post without an event

`posting_approval_mark_no_event` writes the 8 bytes `NOEVNT 0 0` at the start of an event id; `posting_approval_has_no_event`
finds them. Byte 6 is the version of a UUID and 0 is no version, so no calendar id has the mark. `posting_compose` is the
only writer, and `posts` refuses a marked id in a draft that no person wrote. An id without the mark that the calendar does not know is an
event that is gone.
