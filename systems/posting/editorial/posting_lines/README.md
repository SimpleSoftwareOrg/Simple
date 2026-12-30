# posting_lines

Stateless line helpers of `editorial.posting_view`:

- a bounded text buffer (`posting_view_buf`). A piece that does not fit sets `overflow` and is not written. Numbers, ids, days, lengths of time, and text with
  control bytes turned into spaces.
- optional part spans (`posting_parts`, attached at `buf->parts`, NULL by default): `posting_view_buf_part`, `posting_view_buf_part_end`,
  `posting_view_buf_part_of`, `posting_view_buf_part_cstr`, `posting_view_buf_part_id`. Each call closes the previously open part at `used`,
  writes the label, and records the first span of that part. A repeated part (other than `POSTING_PART_OTHER`) sets its bit in `twice` and
  keeps the first span. `POSTING_PART_OTHER` closes the previous part without recording `twice`. On overflow or out-of-bounds spans (including
  after rewinding `used`), `posting_view_buf_part_of` returns an empty slice.
- `posting_lines_wait.c`: plain-value waiting-row helpers moved from `posting_facts` (`posting_lines_text_is_kept`, `posting_view_put_no_step`,
  `posting_lines_put_text`, `posting_lines_put_wait_head`, `posting_lines_put_wait_ids`, `posting_lines_put_todo`, `posting_lines_put_missing`,
  `posting_lines_put_leaving_step`, `posting_lines_gone_todo`, `posting_lines_put_too_late`,
  `posting_lines_put_row_end`).
- All part lookups are O(1) with fixed-size span storage (`POSTING_PARTS = 15`, `posting_parts` is 128 bytes with `uint32_t twice`, `uint8_t against_yes`, and `uint8_t flags`). `against_yes` is 0 when no step was decided, 1 when the step's action is `approve`, and 2 when any step's action is not `approve` (or missing). `posting_view_buf_mark_step(buf, action)` belongs only to the `POSTING_PART_DO` sentence opened directly before it (or an unmarked `POSTING_PART_ACTION` when there is no `do=` sentence); opening another part while a `DO` sentence is unmarked turns `against_yes` to 2 permanently. `posting_view_buf_mark_action`, `posting_view_buf_mark_online`, and `posting_view_buf_mark_said_approve` record `action=`, `online:`, and `"approve this new text"` marks in `flags`.
- `posting_lines_actions.c`: one fixed table of all 19 action words (`approve` is `POSTING_ACTION_YES`, `edit` is `POSTING_ACTION_ONLY_IF_SAID`, the other 17 are `POSTING_ACTION_NO`: `channel_set`, `clear`, `complete_challenge`, `desk_claim`, `fix_desk_content`, `manual_posted`, `none`, `refresh_auth`, `reject`, `resolve`, `review`, `route_ids_set`, `rule_set`, `schedule`, `show`, `switch_set`, `withdraw`). Any word not in the table is `POSTING_ACTION_UNKNOWN`, counts as NO and sets `POSTING_COLUMNS_UNREAD_SENTENCE`. `posting_lines_decide_yes` combines the step mark, `action=`, `online:`, `"approve this new text"`, and the list action into `can_approve`, `unread`, and fallback source hints (`fill_needs_from_refused`, `fill_needs_from_online`, `fill_step_from_list`, `fill_needs_from_list`). A step counts as a reason only when its mark is not `POSTING_STEP_FOR_YES`; `has_needs` counts only when `ask->can_approve == 0`. `posting_lines_too_late_todo` is the one source for the too-late todo wording.
  Values 8..14 are `POSTING_PART_STATE`, `POSTING_PART_HASH`, `POSTING_PART_BUTTON`, `POSTING_PART_PLACE`, `POSTING_PART_AFTER`, `POSTING_PART_WRITTEN` and `POSTING_PART_ONLINE`.
  `posting_view_put_no_step` marks `POSTING_PART_DO`, `posting_lines_put_text` and `image:` lines mark `POSTING_PART_OTHER`, and `posting_lines_put_row_end` ends the open part before writing `\n`.
- `posting_lines_event`: the calendar event `posting.content` holds for an id, or none.
- `posting_lines_append_images`: one `image: <variant> <https address>` line per picture name (32-byte slots). The address is the one
  the service gets, with the channel's picture prefix (`posting_content_picture_out`). A picture that will not go out says so:
  `image: <variant> (no address)` for a post of a calendar event; for a composed post `(will not be sent: ` and one of
  `no picture of this name is stored)`, `no picture folder is set)`, `its address is outside the picture folder)`. A stored address that
  is too long with the prefix, or is the picture folder itself: `(will not be sent: its address cannot take the channel's picture prefix)`.
- `posting_lines_place_of`, `posting_lines_put_place`: a place as a person may read it: its kind and the last four characters of a number
  that has at least eight, such as `chat ending in 1234`; a shorter number is only called short.
- `posting_lines_put_moved`: where a sheet was shown for, if it is known, and where the post goes now, each with the test bot, and the
  channel's own name. `posting_lines_pack_moved` and `posting_lines_read_moved` carry the same in a line of `approve_period`:
  `<kind><T or L><ending>` of the new place, and after a space that of the old one.
- `POSTING_LINES_PERIOD_*`: a line of the answer of `approve_period`: the post id in hex, a blank, 1 for approved or 0 for refused, a blank,
  the reason, and what belongs to it.
- `posting_view_put_look_first`: the one sentence before every step that a person does by hand on a message whose number a person typed.
  Every module that names such a message uses it.
- `posting_view_put_past_end`, `posting_view_put_more`: the lines of a paged list; and the narrowing helpers.
- `posting_lines_moved.c`: pure helpers moved unchanged from `editorial.posting_view` (`posting_lines_stream_from_hash`,
  `posting_lines_put_blob_ref`, `posting_lines_has_looks`, `posting_lines_is_moved_line`, `posting_lines_messages_age_s`,
  `posting_lines_put_messages`, `posting_lines_put_address`, `posting_lines_image_name_bytes`).

It holds no state and reads only what the caller gives it. `posting_lines_images_test`, `posting_lines_place_test`, `posting_lines_parts_test`, `posting_lines_actions_test`, `posting_lines_parts_fuzz` and the tests of `editorial.posting_view` cover it.
