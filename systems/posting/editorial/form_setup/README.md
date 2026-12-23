# editorial.form_setup

The `route_form` and `image_form` kinds of `posting_rule_set`: how the draft of one route looks, and the picture prefix of a channel.
It has its own handler on `call_asked` of tool 18; `posting_setup` leaves these two kinds to it.

## Arguments

- `route_form`: `route_id` 1..64, `channel` 1..16, `parts` (any of `title`, `date`, `short`, `full`, `lineup`, `dress`, `prices`; an empty
  list is an empty text, taken only for a channel described with service 3, a Google event post, whose title, date, button and
  picture are the post; a list with parts needs `title` or `date`), `date_style` `short` or `long`, `image_max` 0..4; optional `lang_two`, `text_max_chars` (0 = the channel's own limit, else 80..8192, with `lang_two` 167..8192), `variants` (at
  most 4 different names of `a-z`, `0-9`, `-`, 32 bytes each) and `enabled`.
- `route_form` with `"enabled":false` removes the form and takes only `route_id` and `channel`.
- `image_form`: `channel` 1..16 and `prefix`, at most 160 bytes; `""` clears it. A folder such as `as=jpeg/` stands before the
  picture's path; in `jpeg/*.jpeg` the `*` is that path. Any other `*` is refused.

It writes `editorial.route_form_set` or `editorial.image_form_set`, one `editorial.setup_audited` (setting kind 18) and one reply. The reply
says in words what the next draft will look like, and how many drafts are written in the next seconds (`form_setup_ahead_words`, counted
with `drafting_look_ahead`; nothing at 0). `posting_setup` prints both settings in `setup_show`, using `:words` from here.

## Refused

- Not an active owner.
- A route that is not set, or set for another channel. A removal asks only that this form exists.
- A text limit under `draft_form_text_min` (`draft_form`): the longest title with its date line must fit.
- `lang_two` that adds no language: one of the two must be `bg` and the other not.
- When the channel is described: more pictures than it sends, fewer than it needs, or a text limit above its own (the caption limit when the
  form has a picture). A channel that is not described is not checked here; `approve` checks again.

## Limits

No state. A module scratch of 8 KiB arena, 1 KiB text and 768 bytes for the sentence. No allocation, no I/O, no clock.
