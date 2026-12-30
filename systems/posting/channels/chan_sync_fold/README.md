# posting.channels chan_sync_fold helper

Pure state folds for the channel sync module in `systems/posting/channels/chan_sync`. They apply the channel
`channels.started`, `channels.ended`, `channels.carousel_item_ready`, `channels.switch_set` records and the
started, ended, carousel and switch events of subsystem `channels` to a caller's `chan_sync_book`. The module
`chan_sync` includes `chan_sync_fold.h` and calls `chan_sync_book_on_*`; no event is emitted here and no state
is owned here. The header defines `CHAN_SYNC_FOLD_CLASS_LISTING` and `CHAN_SYNC_FOLD_TWO_STEP_FLAG`; static
assertions in `chan_sync` keep both equal to the editorial catalog constants.

## What it folds

- `chan_sync_book_on_switch_set`: person and channel bounds, `enabled` 0 or 1; when switched on, clears
  the halt whatever its reason, the failure streak and the refresh flags. The wait and the last refresh time stay.
- `chan_sync_book_on_started`: validates channel, service and operation; quota checks (zero pub id) set
  `quota.call`; other calls find or allocate an item and record call, operation, attempt, step and flight phase;
  token refresh (never two in the book) sets `refresh_used`, clears `refresh_pending` and records the head time.
- `chan_sync_book_on_carousel_item_ready`: looks up the publication item, requires a matching channel, adds the
  item through `posting_media_carousel_ready_add` and advances the stage to the next carousel item or the
  carousel container.
- Token of a service that fetches it: `channels.ended` `REFRESHED` stores the usable life from `wait_s` in `token_use_s`; a
  refused refresh, `UNAUTHORIZED`, `NOT_CONFIGURED` and `rt.started` clear it. A refresh ended with a wait frees its item and
  holds the channel for `wait_s`, without a halt.
- `chan_sync_book_on_ended`: records success or failure, re-arms `refresh_used` on an authorized answer, records a
  live post in the quota ring, and applies the result to the item: live/refreshed free it, container ready keeps
  its id up to 31 bytes and moves to publish, wait results schedule a retry or hold, unknown halts an
  unauthorized channel and schedules a listing check, a refused key halts the channel and
  keeps the item queued, other terminal results free it. A refusal of our own (HTTP status 0 with `CONTENT_REFUSED` or
  `NOT_CONFIGURED`) and a refused edit or deletion leave the failure streak as it is. A new post that is live or may be out sets `last_post_utc`. A
  quota call (a look with a zero publication id) belongs to no item; when it ends without a reading only its number is cleared. A
  `QUEUE_BUSY` with a zero publication id and no call is the room signal: it clears that `no_room` bit and starts the 60 s hold.
- `chan_sync_book_on_quota_read`: stores the reading; a full one holds the channel, one with room ends a hold for the quota.
- `chan_sync_book_on_quota_failed`: forgets the reading; a refused key halts the channel, every other result holds it for a while.
- `chan_sync_book_on_check_wanted`: puts the item to wait for the look with that number.
- `chan_sync_book_on_check_result`: counts the look; `ABSENT` makes the item due again.
- `chan_sync_book_on_outcall_go`: notes that the call of an item has left; `chan_sync_ends_at_start` says whether a restart ends that item.
- `chan_sync_book_on_picture_wanted`, `chan_sync_book_on_picture_said`: hand the question and the answer about a picture to its row.
- `chan_sync_book_on_alert`: an alert that stops halts the channel; `UNKNOWN_GAVE_UP` frees the item.
- `chan_sync_item_set_stage`: sets stage, step, operation and resets call, wait, fresh, checks and retry count.
- `chan_sync_item_leaves_as`: the step a send leaves with, taken from the service in `channels.started`; a whole post (`SINGLE`) starts anew, without stage, album and container.

## Limits and failure cases

- Out-of-range channel numbers, invalid event fields and unknown publication ids are ignored; the book is unchanged.
- A remote id tail is clamped to 128 bytes for `last_ok_remote_id` and to 31 bytes for `container_id`.
- Unknown reasons are clamped to `CHANNELS_UNKNOWN_RESTART`; steps above `CHANNELS_STEP_MAX` become
  `CHANNELS_STEP_SINGLE`; failure streaks saturate at `UINT32_MAX` and retry counts at `UINT8_MAX`.
- A listing item is kept for a check only while `checks_done < CHAN_SYNC_CHECKS_MAX`; otherwise it is freed.
- No allocation, no writable static data, no I/O, no recursion.

## Layout

- `chan_sync_fold.h`: public fold declarations and included type headers.
- `src/chan_sync_fold.c`: the folds of calls, carousel items and the switch, with their helper functions.
- `src/chan_sync_fold_looks.c`: the folds of quota readings, looks and alerts.
- `tests/chan_sync_fold_test.c`, `tests/chan_sync_fold_looks_test.c`: direct tests of every fold function.
- `tests/chan_sync_fold_refused_test.c`: a refused edit or deletion never counts towards a halt, a refused post does.
- `tests/chan_sync_fold_fuzz.c`: fuzz target over arbitrary event and tail bytes.
