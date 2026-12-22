# posting_route

Pure shared helper for `systems/posting`: the routes of the channels, the places they name on the far side, and which of them
holds for one post. `posting.content` keeps the table in its state.

- `posting_route_matches(route, subject)`: does the route ("events of this brand and kind go to this channel") fit the post?
  `drafting` asks it before it writes a draft and `posting.content` before a post goes out: one function, so that a post goes to
  the place of the route it was written for. Brand 0 fits every post. Flag 2 (`EXTRA_BRANDS`) also looks at the event's extra
  brands, one bit for each brand from 1 to 8. Flag 1 (`NEEDS_NAME`) asks for a named event.
- `posting_route_ids_for(table, subject)`: the ids of the first fitting route that has its own, else those of the channel.
- `posting_route_story_for(table, subject)`: 1 when a fitting route says story, 0 when one says feed post, else what the channel
  says. `posting_route_story_of(table, route_id, channel)` asks one route.
- `posting_route_read_ids(input, ids)`: up to 4 ids of kinds 1 to 8, each 1 to 64 printable bytes; all of them or none.
- `posting_route_id_of(ids, kind)`: the id of one kind, or an empty text.
