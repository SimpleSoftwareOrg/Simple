# posting_route

Pure shared helper for `systems/posting`: the routes of the channels, the places they name on the far side, and which of them
holds for one post. `posting.content` keeps the table in its state.

- `posting_route_matches(route, subject)`: does the route ("events of this brand and kind go to this channel") fit the post?
  `drafting` asks it before it writes a draft and `posting.content` before a post goes out: one function, so that a post goes to
  the place of the route it was written for. Brand 0 fits every post. Flag 2 (`EXTRA_BRANDS`) also looks at the event's extra
  brands, one bit for each brand from 1 to 8. Flag 1 (`NEEDS_NAME`) asks for a named event.
- `posting_route_ids_for(table, subject)`: the ids of the first fitting route that has its own, else those of the channel.
- `posting_route_ids_before(table, subject)`: what the same row held before its ids last named another place. Nothing after one change
  only: a row that was set once has none. It serves only words: no decision reads it.
- `posting_route_place_of(ids, account, digest)`: the digest of a place with one of the two bots, as `posting_route_apply` writes it.
- `posting_route_story_for(table, subject)`: 1 when a fitting route says story, 0 when one says feed post, else what the channel
  says. `posting_route_story_of(table, route_id, channel)` asks one route.
- `posting_route_apply(table, subject, &applied)`: all that holds for a post now: a digest of its place (the ids of kinds 1 to 7;
  kind 8 is the button's base, which the approval's hash covers), feed post or story, whether a route fits at all, and whether
  its brand has a place of its own on this channel. A channel that posts with the test bot (`posting_route_take_account`) has another
  digest and `is_test`; the digest of every other channel is the same as before there were accounts. A subject with `needs_route` and without a fitting route has no place.
- `posting_route_note(setup, applied, time)`: compares it with what held at the approval and marks a post whose place or form is
  another one. A mark stays, also when the old value comes back. The same value again marks nothing.
  An approval given while there was no place takes over the first place of the same account and marks nothing; the next change marks.
- `posting_route_names_place(ids)`: the ids hold one of kinds 1 to 7, so there is somewhere to send to.
- `posting_route_same_place(left, right)`: both name the same ids of kinds 1 to 7. The button base (kind 8) and the order do not count.
- `posting_route_marks(setup, counts, pictures)`: these marks and those of the picture folder (posts with pictures), the picture
  prefix (posts with calendar pictures) and the time zone (every post). They are counted, because they hold for all posts.
- `posting_route_read_ids(input, ids)`: up to 4 ids of kinds 1 to 8, each 1 to 64 printable bytes; all of them or none.
- `posting_route_id_of(ids, kind)`: the id of one kind, or an empty text.

## The form of a post

`posting_route_form` says how the draft of a route is built: parts, date style, second language, length, pictures. It is 140 bytes,
the same as `editorial.route_form_set`, so that no catalog is needed here. The caller checks the values
(`editorial_route_form_valid`) before `posting_route_take_form` keeps them; `enabled` 0 removes the form of that route.

| Function | Answer |
|---|---|
| `posting_route_form_of(table, route_id, channel, &form)` | the form of one route; false: none, or it was set for another channel |
| `posting_route_form_for(table, subject, change, &form)` | the form of a post: of the first fitting route that has one |

Two routes of one channel and language that fit the same event make one post. `form_for` gives both the same form. `change` holds
what was just heard and is not in the table yet: a new row of a route, a new form, or neither (NULL).

## The address of a picture

A channel can have a picture prefix (at most 160 bytes, `editorial.image_form_set`): the picture host then returns the form the
service accepts. `posting_route_outgoing(table, channel, picture, &address)` turns `<base>/<path>` into `<base>/<prefix><path>`.
A prefix that does not end in `/` has a `*` where the path stands: `jpeg/*.jpeg` gives `<base>/jpeg/<path>.jpeg`, and a query stays last.
Whether a rule or a real file answers there does not matter here. In an older prefix that ends in `/`, a `*` is a plain letter.

- No prefix, or a path that ends in `.jpg` or `.jpeg` (any case, before `?` or `#`): the stored address, byte for byte.
- Longer than 256 bytes with the prefix, or no path behind the base: false, and no address.
- The caller has checked that the stored address is under the base.
- Viber is the exception: it takes only an address that ends in `.jpg` or `.jpeg`, so a prefix before a `.webp` does not help there; `jpeg/*.jpeg` does.
  `approve` refuses such a post and says why, and the Viber request is refused with `CONTENT_MISSING` before any call
  (rule: `shared/posting_picture_form`). On the other services the same rule refuses a
  `.webp` at `approve` only while the channel has no prefix.

`posting_route_prefix_changes(table, channel)` counts up only when the prefix really becomes another one.

`posting_route_take_ids` and `posting_route_take_story` keep the ids and the feed-post-or-story choice of a route, or of a whole
channel when `route_id` is 0. A route above 64 or a channel outside 1..16 is refused and nothing changes.
