# posting_page_said

Pure helper split out of `posting_page` that reads the lines of the answer of `posting.show` and emits notes for what
the rows of the page do not hold. Holds no state, depends on no event module, and never allocates.

## Functions

| Function | Role |
|---|---|
| `posting_page_said_walk` | Walks the sheet before `text:` / `text: none` and emits notes for unmatched or extra sentences (including `price` and `no_event`). |
| `posting_page_said_index_pubs` | Records up to `cap` `pub ` line spans before `text:` / `text: none`. |
| `posting_page_said_place_says` | Formats one `pub ` line into plain words for the place row, stripping the prefix, trailing address, and 32-hex ids. |
| `posting_page_find_line` | Returns the body of the first sentence starting with `prefix` before `text:` / `text: none`. |
| `posting_page_said_starts` | Reports whether `text` starts with `prefix`. |
| `posting_page_upper_ascii` | Uppercases one ASCII lowercase letter and leaves other bytes unchanged. |

## Bounds

- `posting_page_said_walk` (`src/posting_page_said.c`): single forward pass from byte 0 up to exact `text:` or
  `text: none`; `| ` continuation lines advance the same offset and never restart. Sets `overflow = 1` when `sheet`,
  `sheet->data`, `ctx`, or `ctx->show` is `NULL`. Table lookup scans a fixed table
  of 48 entries; `image:` scans at most 4 written pictures; `pub ` scans at most 16 written places; duplicate key
  numbering uses a fixed 49-slot array (`key_counts`).
- `posting_page_find_line` (`src/posting_page_said.c`): single forward pass via `posting_page_said_next` up to
  `text:` / `text: none`, checking `posting_page_said_starts` once per sentence.
- `posting_page_said_index_pubs` (`src/posting_page_said_pub.c`): single forward pass up to `text:` / `text: none`,
  recording at most `cap` (16 in `posting_page`) `pub ` line spans.
- `posting_page_said_place_says` (`src/posting_page_said_pub.c`): single forward pass over one `pub ` line; hex-id
  runs advance the offset by the full run length (never restarting at `pos + 1`). Strips prefix
  `pub <32hex> rev=<n> ch=<n> state=`, exact trailing ` address=<url>`, and leaves out `confirmed=0` only when
  followed by ` note=`, `action=none`, and duplicate `follow=withdrawn` when state starts with `withdrawn`. Maps
  `confirmed=0` without ` note=` to `, no look has seen it online`, `confirmed=1` to `, seen online`, `note=` to `, `,
  `action=` to `, next `, `follow=` to `, `, `superseded=1` to `, superseded`, `_` and `=` to space, and skips 32-hex
  tokens.
- `posting_page_said_check_part` / `posting_page_said_check_fact` (`src/posting_page_said_check.c`): single forward
  passes over the sentence body (no backtracking). `posting_page_check_blob` scans once for the last `" bytes="`.
  `posting_page_check_images` counts commas in one pass. `posting_page_check_image` scans at most
  `picture_written` pictures. `posting_page_check_pub` scans at most `place_written` places.
- `posting_page_upper_ascii` (`src/posting_page_upper_ascii.c`): O(1) lookup.

## Complete table of sheet line beginnings

Every line before `text:` or `text: none` (with any following `| ` continuation lines attached) is one sentence:

| Beginning | Function | Counterpart |
|---|---|---|
| `cut: none` | `answer_words_cuts` | exact empty line (covered) |
| `publications: none` | `append_show_pubs` | exact empty line (covered) |
| `publications:` | `append_show_pubs` | exact empty line (covered) |
| `state: ` | `posting_answer_lines_put_show_head` | part `state_says` (exact match) |
| `needs: ` | `posting_view_put_need` | part `needs` (exact match) |
| `do: ` | `posting_view_put_no_step`, `posting_view_put_need`, `posting_view_put_lost_plan` | part `step` (exact match) |
| `proposed: ` | `posting_view_say_proposed` | part `leaves_words` (exact match, bit 2 clear) |
| `after approve: ` | `approval_words_put_after` | part `deed_words` (exact match, bit 512 clear) |
| `content_hash: ` | `approval_words_show_top` | part `hash` (exact match, bit 1024 clear) |
| `button: ` | `approval_words_show_rest` | part `button` (exact match, bit 64 clear) |
| `place: ` | `approval_words_place_line`, `approval_words_show_rest` | part `goes_to` (exact match, bit 1 clear) |
| `written: ` | `posting_answer_lines_put_written` | part `written` (exact match) |
| `post: ` | `posting_answer_lines_put_show_head` | fact `post` (exact 32-hex id) |
| `event: ` | `posting_answer_lines_put_show_head` | fact `event` (exact 32-hex id) |
| `channel: ` | `posting_answer_lines_put_show_head` | fact `channel` (non-empty + digits) |
| `lang: ` | `posting_answer_lines_put_show_head` | fact `lang` (2-byte ASCII case-insensitive match) |
| `revision: ` | `posting_answer_lines_put_show_head` | fact `revision` (exact number) |
| `title: ` | `posting_names_append_show` | fact `title` (non-empty masked match, bit 4 clear) |
| `date: ` | `posting_names_append_show` | fact `day` (present, bit 8 clear) |
| `starts: ` | `approval_words_times` | fact `starts` (> 0, bit 16 clear) |
| `ends: ` | `approval_words_times` | fact `ends` (> 0, bit 16 clear) |
| `channel_name: ` | `posting_names_append_show` | fact `channel` (<= 32 bytes, normalized match via `posting_columns_channel_words`) |
| `text_blob: ` | `posting_lines_put_blob_ref` | fact `text` (`bytes=<n>` matches `text.len`, bit 128 clear) |
| `images: ` | `answer_words_images` | fact `pictures` (comma count matches written rows, bit 256 clear) |
| `image: ` | `posting_lines_append_images` | fact `pictures` (exact `<name> <address>` row, bit 256 clear) |
| `pub ` | `append_pub_row`, `posting_answer_lines_put_pub_prefix` | fact `places` (matching `id`, `version`, non-empty `says`) |
| `more_publications=` | `posting_answer_lines_put_more_pubs` | fact `rows_rest` of `places` (exact count) |
| `plan lost` | `posting_view_put_lost_plan` | note `plan_lost` |
| `not sent` | `posting_view_put_lost_plan`, `approval_words_show_rest` | note `not_sent` |
| `refused: ` | `posting_view_put_refused` | note `refused` |
| `week: ` | `posting_view_put_week` | note `week` |
| `unseen: ` | `text_signs_say_unseen` | note `unseen` |
| `hidden: ` | `approval_words_show_rest` | note `hidden` |
| `online: ` | `approval_words_show_rest`, `posting_page_put_taken_down`, `posting_answer_lines_put_wanted_again` | note `online` |
| `no room: ` | `approval_words_refuse` (never in the answer of `posting.show`) | note `no_room` |
| `not settled: ` | `approval_words_show_rest` | note `not_settled` |
| `wait: ` | `approval_words_show_rest` | note `wait` |
| `cannot go out: ` | `approval_words_show_rest` | note `cannot_go_out` |
| `This post has no text, as the form of its route says:` | `approval_words_bare` | note `no_text` |
| `picture: ` | `approval_words_picture_stays`, `approval_words_picture_unknown` | note `picture` |
| `cut: ` | `answer_words_cuts` | note `cut` |
| `kept: ` | `answer_words_kept` | note `kept` |
| `choose: ` | `answer_words_choose` | note `choose` |
| `check: ` | `answer_words_choose` | note `check` |
| `edited_text_new_time` | `answer_words_new_time` | note `edited_text_new_time` |
| `new_text` | `answer_words_new_text`, `answer_words_no_new_text` | note `new_text` |
| `look first: ` | `approval_words_show_rest` | note `look_first` |
| `settle first: ` | `approval_words_show_rest` | note `settle_first` |
| (anything else) | fallback | note `other` |
| (post made without an event) | `posting_approval_has_no_event` | note `no_event` (`no event: this post was made without one`), bits 4/8/16/32 not set |
