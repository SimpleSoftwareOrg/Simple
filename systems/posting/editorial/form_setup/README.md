# editorial.form_setup

The `week_batch_add`, `week_batch_remove`, `route_story`, `route_form`, `image_form` and `test_account` kinds of `posting_rule_set`:
weekly batch rules, whether a route posts as a story, how the draft of one route looks, the picture prefix of a channel, and which bot
a Telegram channel posts with.
It has its own handler on `call_asked` of tool 18; `posting_setup` leaves these six kinds to it.
The week-batch and `route_story` kinds were merged here from `editorial.week_rule_setup` so `editorial` stays at 20 instances.

## Arguments

- `week_batch_add`, `week_batch_remove`: `channel` 1..16 (no other keys). `week_batch_add` requires a valid timezone rule and refuses a
  duplicate; `week_batch_remove` refuses when the flag is not set.
- `route_story`: `route_id` 0..64 (0 = channel default), `channel` 1..16 and boolean `story`.
- `route_form`: `route_id` 1..64, `channel` 1..16, `parts` (any of `title`, `date`, `short`, `full`, `lineup`, `dress`, `prices`; an empty
  list is an empty text, taken only for a channel described with service 3, a Google event post, whose title, date, button and
  picture are the post; a list with parts needs `title` or `date`), `date_style` `short` or `long`, `image_max` 0..4; optional `lang_two`, `text_max_chars` (0 = the channel's own limit, else 80..8192, with `lang_two` 167..8192), `variants` (at
  most 4 different names of `a-z`, `0-9`, `-`, 32 bytes each) and `enabled`.
- `route_form` with `"enabled":false` removes the form and takes only `route_id` and `channel`.
- `image_form`: `channel` 1..16 and `prefix`, at most 160 bytes; `""` clears it. A folder such as `as=jpeg/` stands before the
  picture's path; in `jpeg/*.jpeg` the `*` is that path. Any other `*` is refused.
- `test_account`: `channel` 1..16 and `enabled`: true is the test bot (`TELEGRAM_BOT_TOKEN_TEST`), false the live bot
  (`TELEGRAM_BOT_TOKEN`). A channel without this setting has the live bot. The same value again writes no new entry.

It writes `editorial.rule_week_batch_set`, `editorial.route_story_set`, `editorial.route_form_set`, `editorial.image_form_set` or
`editorial.channel_account`, one `editorial.setup_audited` (setting kind 18) and one reply. The reply
says in words what the next draft will look like, and how many drafts are written in the next seconds (`form_setup_ahead_words`, counted
with `drafting_look_ahead`; nothing at 0). `posting_setup` prints both settings in `setup_show`, using `:words` from here.

## Refused

- Not an active owner.
- A route that is not set, or set for another channel. A removal asks only that this form exists.
- A text limit under `draft_form_text_min` (`draft_form`): the longest title with its date line must fit.
- `lang_two` that adds no language: one of the two must be `bg` and the other not.
- When the channel is described: more pictures than it sends, fewer than it needs, or a text limit above its own (the caption limit when the
  form has a picture). A channel that is not described is not checked here; `approve` checks again.
- `test_account` true for a channel described with another service, or with a mode other than API.
- Another bot while posts of the channel are under way (`posting_content_busy_of`): waiting for their time, being sent, with a lost
  answer, or online before the event. A written post without an event counts until it is withdrawn. The answer says how many and names
  the first one. The mark is part of the place of a post, so an approval for one bot never holds for the other.

## Limits

No state. A module scratch of 8 KiB arena, 1 KiB text and 896 bytes for the sentence (10,112 bytes total, shared by all six kinds).
No allocation, no I/O, no clock.

## Differences preserved from `week_rule_setup`

- `week_batch_add`/`week_batch_remove`/`route_story` use `args_known`/`args_u64`/`args_bool`/`args_failing` (fixed literal replies, no
  sentence formatting), whereas `route_form`/`image_form`/`test_account` use `form_setup_only`/`form_setup_number`/`json_get_*`.
- `form_setup` requires `head != NULL` (needed for `head->time_us` in `route_form`), reads `editorial.rules` alongside `editorial.setup_owners`,
  `posting.content` and `editorial.drafting`, and initializes the full `text` buffer size (neither module reads `run->text` back).
- The `FORM_SETUP_KINDS` table checks the three week/story kinds before the three form/account kinds, matching the prior instance order.
