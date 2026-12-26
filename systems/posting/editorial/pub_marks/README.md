# editorial.pub_marks

Pure state module for `systems/posting` subsystem `editorial` (scope 1).
It folds the watcher's `channels.gone` entry into one bounded table of publication gone marks and serves the
gone time of each `(pub_id, channel)`. It holds no writable static data, does no I/O, reads no clock, and allocates nothing.
Its single-publication question helpers also read `pub_follow` (and `pub_follow_book`), `publications`, and `posting_words`; the two that write use `posting_answer_lines`.

The publication itself stays `live` in `editorial.publications` and keeps its `remote_id` and address, so no
publication path sends it again. A later `channels.confirmed` answer for the same post does not clear the mark;
the post stays shown as gone until a person says that the message is there (`editorial.pub_live` with the actor person; the word of
the system or of a desk run does not count), withdraws it, or publishes a new approved revision. A later `channels.gone` sets the mark again.

## Public interface

| Function | Purpose |
|---|---|
| `pub_marks_init` | Clears caller-owned `pub_marks_state` to empty. |
| `pub_marks_fold` | Folds one `channels.gone` or `editorial.pub_live` record; rejects invalid length, kind, channel, absent count, reserved bytes, or zero id. |
| `pub_marks_count` | Number of stored gone marks, clamped to 4,096. |
| `pub_marks_ignored` | Gone records dropped or rejected during folds. |
| `pub_marks_at` | Stored mark by slot index. |
| `pub_marks_find` | Stored mark for one `(pub_id, channel)` or NULL. |
| `pub_marks_seen` | The mark that a person has cleared, with `seen_by` and `seen_utc`, or NULL. A later `channels.gone` makes it a gone mark again. |
| `pub_marks_service_has_no` | True when the gone record had `absent_count` of 3 or more: the service answered for this one post. |
| `pub_marks_gone_utc` | UTC second the publication was found gone, or false when no mark exists. |
| `pub_marks_is_typed` | True when the publication's remote number was typed by a person. |
| `pub_marks_was_not_found` | True when `books->marks` is set and holds a gone mark for `(record->pub_id, record->channel)`. |
| `pub_marks_pub_service_has_no` | True when the follow mark is withdrawn and the service answered it no longer has the post. |
| `pub_marks_message_is_there` | True when a live publication has no follow mark and is either typed or not marked gone. |
| `pub_marks_left_words` | Suffix saying whether the message is still on the channel or it is not known. |
| `pub_marks_pub_word_kind` | Shared verdict (`PUB_MARKS_WORD_STORED`, `WITHDRAWN`, `GONE_CHANNEL`, `GONE_SERVICE`, `TYPED_UNSEEN`) for a publication row's display word and cell state. |
| `pub_marks_gone_word_kind` | Shared verdict for a live publication marked not found (`GONE_SERVICE`, `TYPED_UNSEEN`, `GONE_CHANNEL`, or `STORED`). |
| `pub_marks_missing_kind` | The same, but `STORED` while something else decides: the message was replaced or withdrawn, or its deletion waits for an answer. Then no word of a person is taken. |
| `pub_marks_pub_word` | Display state word for one publication: calls `pub_marks_pub_word_kind` and returns service gone, withdrawn, or `posting_view_pub_state_name`. |
| `pub_marks_put_gone` | Writes what became of a live publication that was marked not found; false and nothing written for any other. |
| `pub_marks_put_seen` | Writes that a look did not find the message, and which person saw it and when; false and nothing written without such a word. |
| `pub_marks_put_left` | Writes whether a message of a withdrawn post is still on its channel. |

`pub_marks_module` exposes selector `editorial.pub_marks` folding `channels.gone` only, with state
`pub_marks_state`.

## State and layout

| Part | Bytes | Content |
|---|---:|---|
| `records` | 163,840 | 4,096 marks of 40 B: `pub_id[16]`, `gone_utc` i64, `seen_utc` i64, `seen_by` u32, `channel` u8, `used` u8, `is_certain` u8, `seen_live` u8 |
| `index` | 16,384 | 8,192 `uint16_t` slots mapping `(pub_id, channel)` to `slot + 1`; zero is empty |
| `count` | 4 | used mark slots |
| `ignored` | 4 | rejected or dropped records, saturating |
| total | 180,232 | fits `EV_MAX_STATE_BYTES` |

## Limits and failure cases

- Marks: 4,096 (`PUB_MARKS_CAP`); past the cap new marks are dropped and `ignored` rises.
- Duplicate `(pub_id, channel)`: the first `gone_utc` is kept; later records add nothing and are accepted.
- Invalid records: wrong kind or length, channel outside 1..16, `absent_count` outside 1..16, non-zero reserved
  bytes, or all-zero `pub_id` are ignored and increment `ignored`.
- Index: 8,192 slots (twice the cap); a full index drops the mark and increments `ignored`.

## Files

| File | Content |
|---|---|
| `pub_marks.h` | public types, constants, module descriptor, fold and selectors |
| `src/pub_marks_internal.h` | internal slot lookup and fold declarations |
| `src/pub_marks_fold.c` | validation, hash index, stored mark insertion, fold and init |
| `src/pub_marks_select.c` | bounded selectors |
| `src/pub_marks_pub.c` | single-publication questions over `pub_marks_books` (`marks`, `follow`, `pubs`) |
| `src/pub_marks_glue.c` | `ev_module` descriptor, fold thunk, selector row |
| `tests/pub_marks_fold_test.c` | fold, duplicate, invalid record, capacity, and replay equality tests |
| `tests/pub_marks_select_test.c` | selector bounds and lookup tests |
| `tests/pub_marks_pub_test.c` | unit tests for `pub_marks_books` questions and `pub_marks_pub_word` including NULL books |
| `tests/pub_marks_fuzz.c` | fuzz target folding extreme stored `channels.gone` records |
