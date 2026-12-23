# posting_pictures

The pictures of posts: the check of a list of picture rows, the book of composed posts' pictures, and the choice of the
address behind a picture's name. A pure helper: no state of its own, no catalog, no clock, no I/O.
`editorial.posts` and `posting.content` each hold one `posting_pictures_book` and fold `editorial.post_images_set` into it with
the same functions, so both get the same addresses and the same content hash.

A composed post is a post written by a person, without a calendar event. Its event id carries the no-event mark
(`shared/posting_approval`). A calendar post takes its pictures only from `calendar.event_images_set`, a composed post only from
this book.

## A list of pictures

`posting_pictures_change` is the 24-byte head of `calendar.event_images_set` and `editorial.post_images_set` (same bytes) plus its
rows. `posting_pictures_change_of` builds one. Both folds hold static asserts on the layouts.

| Part | Rule |
|---|---|
| count | 0..4 for a composed post, 0..16 for a calendar event; the tail is exactly `count` rows of 296 bytes |
| `cut` | 0 or 1 |
| name | 1..32 bytes of `a-z`, `0-9`, `-` |
| address | 9..256 bytes, `https://` and a host, bytes 0x21..0x7E |
| spare bytes | zero: `reserved`, `pad`, and everything behind the name and the address |

`posting_pictures_post_list_check` names the first fault:

| Value | Name | When |
|---:|---|---|
| 0 | `OK` | the list can be stored |
| 1 | `HAS_EVENT` | the event id has no no-event mark |
| 2 | `TOO_MANY` | more than 4 pictures |
| 3 | `BAD_FORM` | `cut`, the length, or a spare byte |
| 4 | `BAD_NAME` | the name of a row |
| 5 | `BAD_ADDRESS` | the address of a row |
| 6 | `OUTSIDE_BASE` | only from `posting_content_pictures_check`: an address is not under the image base |
| 7 | `FULL` | the book has no row to give |

`posting_pictures_under_base` compares bytes and accepts the base only at a `/`. It never adds, removes or resolves anything.
`posting_pictures_take_base` stores a new base and says whether it is refused, the same as before, or really another one.

## The book

128 rows, one per composed post's event, 155,656 bytes. A list replaces the whole row. A list with count 0 frees it.
A full book makes room in this order: the oldest row whose posts are all closed (live, withdrawn or rejected), then the oldest
row no known post refers to. A row of a post that is not closed is never given up: the new list is refused.
The caller says which rows are held (`posting_pictures_hold`), from its own posts. "Oldest" is the order of the log.

## The address of a name

`posting_pictures_pick` takes the row with the name and the lowest `order`; the first one wins a tie. No row gives an empty address.
`posting_pictures_would_change` says whether a new list changes an address that the named pictures use.

The address is all this package knows. It does not know what a server returns for it.

## Tests

`posting_pictures_test` runs one table of cases (`tests/posting_pictures_kit.c`) through both checks; the tests of `editorial.posts` run the
same table through both folds. `posting_pictures_fuzz` covers the check and the book, `posts_pictures_match_fuzz` in `editorial.posts` compares
the two folds.
