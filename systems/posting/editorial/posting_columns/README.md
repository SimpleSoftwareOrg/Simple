# posting_columns

Pure data-cell builders, `rows_table` definitions, state words and text helpers for `posting.waiting` and
`posting.show`. Depends only on `lib/` packages (`core`, `rows`, `face`, `jutf8`). Holds no state and does not depend
on `posting_facts`; callers pass plain structures (`posting_columns_item`, `posting_columns_waiting`,
`posting_columns_show`, `posting_columns_picture`, `posting_columns_place`).

Shapes: `POSTING_COLUMNS_SHAPE_WAITING` (2), `POSTING_COLUMNS_SHAPE_SHOW` (3), `POSTING_COLUMNS_SHAPE_PICTURE` (4),
`POSTING_COLUMNS_SHAPE_PLACE` (5), `POSTING_COLUMNS_SHAPE_NOTE` (6). Keys start at 1 in each shape; keys 1..18 are shared by `WAITING` and `SHOW`. A post gets a yes (`can_approve` 1) only when the real `approve` accepts it and every action advised in `step`, the list, `refused:`, or `online:` is `approve` (or `edit` when the writer marked `"approve this new text"`). Only `posting.show` decides and carries `can_approve`. `posting.waiting` only says what waits, using `"Needs a look"` instead of `"Waits for a yes"` (via `posting_columns_state_waiting`).

## States (`posting_columns_states`)

24 states (1..24) and `POSTING_COLUMNS_GROUPS` (21). `posting_columns_state_of_group` returns 0 for group 0 and for
every group >= 21. `posting_columns_state_word`, `_short`, `_long`, `_tone` return `NULL` / `0` for unknown numbers.
`face_states_check(&posting_columns_states, ...)` returns `FACE_SOUND`.

| No. | Group(s) / Name | Word of the cell | Short | Long | Tone |
|---:|---|---|---|---|---|
| 1 | 1, 2 | `needs_a_yes` | Needs a yes | Waits for a yes | needed (2) |
| 2 | 3 | `text_is_old` | Text is old | The event has changed, the text is old | needed (2) |
| 3 | 4 | `waits_for_the_others` | Waits for the others | Approved, waits for the others of the week | needed (2) |
| 4 | PLANNED | `planned` | Planned | Planned | normal (1) |
| 5 | SENDING | `being_sent` | Being sent | Is being sent | normal (1) |
| 6 | POSTED | `posted` | Posted | Posted | normal (1) |
| 7 | 6 | `not_sure` | Not sure | Not known whether it is online. Look at the channel first. | broken (3) |
| 8 | 11, 20 | `not_sent` | Not sent | Was not sent | broken (3) |
| 9 | 8, 16 | `stopped` | Stopped | The channel is stopped | broken (3) |
| 10 | 9 | `too_late` | Too late | Missed its time | broken (3) |
| 11 | TAKEN_BACK | `taken_back` | Taken back | Taken back | normal (1) |
| 12 | 7 | `by_hand` | By hand | To be posted by hand | needed (2) |
| 13 | 15 | `no_address` | No address | Nobody has said where it goes | broken (3) |
| 14 | 10 | `needs_a_new_yes` | Needs a new yes | Its approval no longer counts | broken (3) |
| 15 | 12 | `no_time_yet` | No time yet | Approved, no time yet | needed (2) |
| 16 | 13 | `has_begun` | Has begun | The event has begun | normal (1) |
| 17 | 14 | `out_of_date` | Out of date | Posted, but no longer wanted as it is | needed (2) |
| 18 | NO_TEXT | `no_text` | No text | No text could be made | broken (3) |
| 19 | 17 | `waits` | Waits | Waits until the older message is settled | needed (2) |
| 20 | 18 | `switched_off` | Switched off | The channel is switched off | needed (2) |
| 21 | 19 | `quiet_day` | Quiet day | Its day is a quiet day now | needed (2) |
| 22 | GONE | `gone` | Gone | The message is no longer on the channel | broken (3) |
| 23 | 5 | `needs_help` | Needs help | The sending stopped and waits for help | broken (3) |
| 24 | none | `still_online` | Taken back, but still online | Taken back, but still online. Somebody has to delete it on the channel. | broken (3) |
| 25 | none | `too_long` | Too long | Its text is longer than the channel takes | broken (3) |
| 26 | none | `no_key` | No key | The key for the channel is missing | broken (3) |

Group 5 is every sending that waits for a person. `posting_page` tells them apart by why they wait: a lost answer is state 7, and only a post that
somebody has to post is state 12.

`posting_columns_channel_state_word` maps 1..5 to `on`, `off`, `stopped`, `by_hand`, `disabled`, and returns `NULL`
for any other value (both `channel_state` and `channel_state_words` omitted). `channel_state_words` carries `On`,
`Off`, `Stopped`, `By hand`, `Disabled` from the same table entry.

## Columns

Shared (`WAITING` 1..18, `SHOW` 1..18): `id` (Number, identity, 3), `open` (Open, link, 1), `post` (Post, identity,
3), `pub` (Publication, identity, 3), `title` (Event, words, 1), `night` (Night, day, 1), `channel` (Channel, words,
1), `state` (State, state, 1), `state_words` (State, words, 1, `words_of` = `state`), `leaves` (Goes out, moment, 1), `leaves_words` (When,
words, 2), `needs` (What is missing, words, 1), `step` (Next step, words, 1), `step_kind` (Kind of step, number, 3),
`picture` (Picture, picture, 1), `picture_state` (State of the picture, number, 3), `lang` (Language, words, 2),
`test` (Test, switch, 1). All class `open`.

`WAITING` extra: `beginning` (Text, words, 1, key 20).

`SHOW` extra (keys 19..37): `can_approve` (May be approved, switch, 3), `event` (Event number, identity, 3), `revision` (Version, number, 3), `goes_to` (Goes to,
words, 1), `day` (Day, day, 2), `starts` (Begins, moment, 2), `ends` (Ends, moment, 2), `prices` (Prices, words, 2),
`button` (Button, words, 2), `deed` (Deed, number, 3), `deed_words` (What happens, words, 1), `written` (Written by,
words, 2), `text` (Whole text, words, 1), `hash` (Text number, identity, 3), `state_says` (In words, words, 1),
`channel_state` (Channel is, state, 2), `channel_state_words` (Channel is, words, 2, `words_of` = `channel_state`), `can_delete` (Can be deleted,
switch, 3), `unread` (Could not be read, number, 3).

Lists inside `SHOW`:
- `pictures` (`PICTURE`, 4): `id` (Number, identity, 3), `picture` (Picture, picture, 1), `name` (Name, words, 1).
- `places` (`PLACE`, 5): `id` (Number, identity, 3), `channel` (Channel, words, 1), `state` (State, state, 1),
  `state_words` (State, words, 1, `words_of` = `state`), `since` (Since, moment, 1), `address` (Address, words, 2),
  `version` (Version, number, 3), `says` (Said about this place, words, 1).
- `notes` (`NOTE`, 6): `id` (Number, identity, 3), `text` (Said about this post, words, 1).

## `posting_columns_before_yes(shape, name)`

One static table in `src/posting_columns_table.c` marks every column and list of `posting_columns_show_table` that must be
seen before approving. Lists are queried with their parent shape (`POSTING_COLUMNS_SHAPE_SHOW`) and list name (`"notes"`).
True: `title`, `channel`, `leaves`, `leaves_words`, `goes_to`, `day`, `starts`, `ends`, `prices`, `event`, `button`,
`deed`, `deed_words`, `text`, `channel_state`, `can_delete`, `test`, `picture` (both `SHOW` and `PICTURE`), `needs`, `step`,
`state_says`, `unread`, list `notes` (`SHOW`), and `text` (`NOTE`). Every other column or list returns `false`.

Every words column of these (without `words_of`) has `whole` = 1: a page keeps its line breaks, says when it holds signs that
the page cannot show, and says when it is cut. A page that asks for a yes reads both marks (`words_changed`, `words_cut`) and
asks for none when one is set. They are `title`, `channel`, `leaves_words`, `needs`, `step`, `goes_to`, `prices`, `button`,
`deed_words`, `text`, `state_says` (`SHOW`) and `text` (`NOTE`).

## `unread` bits

| Bit | Constant | Suppressed cells |
|---:|---|---|
| 1 | `POSTING_COLUMNS_UNREAD_GOES_TO` | `goes_to` |
| 2 | `POSTING_COLUMNS_UNREAD_LEAVES` | `leaves`, `leaves_words` |
| 4 | `POSTING_COLUMNS_UNREAD_TITLE` | `title` |
| 8 | `POSTING_COLUMNS_UNREAD_DAY` | `day`, `night` |
| 16 | `POSTING_COLUMNS_UNREAD_STARTS` | `starts`, `ends` |
| 32 | `POSTING_COLUMNS_UNREAD_PRICES` | `prices`; a cut list stays in the cell and ends with `and N more` |
| 64 | `POSTING_COLUMNS_UNREAD_BUTTON` | `button` |
| 128 | `POSTING_COLUMNS_UNREAD_TEXT` | `text` (also set when `text.len > 8192`) |
| 256 | `POSTING_COLUMNS_UNREAD_PICTURES` | `picture`, `picture_state` |
| 512 | `POSTING_COLUMNS_UNREAD_DEED` | `deed`, `deed_words` |
| 1024 | `POSTING_COLUMNS_UNREAD_HASH` | `hash` (set when `can_approve != 0` and hash is invalid/empty, or when a non-empty hash is > 64 bytes or not lowercase hex) |
| 2048 | `POSTING_COLUMNS_UNREAD_SENTENCE` | none (set when a sheet sentence could not become a note row or the sheet overflowed) |

In `posting_columns_put_show`, after `unread` is finalized (including bits 128 and 1024), any non-zero `unread` forces
`can_approve` to `0`.

## Text helpers and bounds

- `posting_columns_channel_words(name, channel, place, room)`: single forward pass over `name.len` (stops at
  `min(room, 32)` bytes, never splits a valid UTF-8 sequence, keeps invalid bytes as-is). Replaces `_`, `-`, space and
  control bytes with a single space, trims ends, uppercases initial ASCII `a..z`, falls back to `Channel <channel>`.
- `posting_columns_beginning(text, place, room)`: single forward pass over `text.len` (stops after 120 normalized
  UTF-8 letters or when `room` fills), skips invalid UTF-8 bytes, cuts at the last space inside the 120 when present,
  appends `…` (U+2026) only when something was left out. Backing up for `…` scans at most the bytes written in
  `place` once (never exceeds `room`).
- `posting_columns_names_amount(text)`: single forward pass over `text.len` (fixed 7-token table: `€`, `лв`, `евро`, `leva`, `euro`, `eur`, `bgn`). Allows at most one space, one line break, or one U+00A0 no-break space between digit and currency token; Latin and Cyrillic words match upper and lower case and must neither follow nor precede a Latin or Cyrillic letter (digits are allowed, e.g. `20лв`). Not found: Cyrillic `лева`, `лев`, `USD`, `$`, `£`, tabs, or two spaces/line breaks/no-break spaces.
- `hash` validation: rejects `NULL`, length `0`, or length `> 64` before looping, so it inspects at most 64 bytes for
  lowercase hex (`0..9`, `a..f`). Today `approval_words_put_hash` writes `EDITORIAL_HASH_BYTES` (32) as 64 lowercase
  hex letters.
- `prices` writing: `posting_columns_put_prices` writes `rows_text` when `prices` contains `\n` (callers such as `posting_page` clean control bytes inside each ticket name before joining with `\n`), and uses `ROWS_MASK_SPACE` when there is no `\n`.

## Left out on purpose

- No existing reply is changed and no module is wired to this package.
- Missing `has_item_id` begins no row; missing `has_post_id` omits both `post` and `open`.
- Empty text cells and moments <= 0 are omitted; `title` presence is the caller's choice.
- Every text cell except `text`, picture addresses (`picture`), ids and validated `hash` uses `ROWS_MASK_SPACE` (also
  `needs`, `step`, `leaves_words`, `goes_to`, `prices`, `button`, `deed_words`, `state_says`, `address`, `lang`);
  `text` is written as-is up to 8,192 bytes.
- `POSTING_COLUMNS_DEED_BY_HAND` (3): "Simple changes nothing online, a person has to change the post there".
- No channel message text is touched.
