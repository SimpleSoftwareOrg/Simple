# posting_reply_pages

Pure helper shared by `../posting_view` and `../posting_watch` for routing, sending replies, emitting list blobs,
and paging inline vs blob answers. Holds no state and reads no tables; callers pass their glue emit functions and
caller-owned buffers.

- `posting_reply_pages_is_watch_answer`: the single routing predicate (`outcome == POSTING_OUTCOME_OK` and action is
  `POSTING_TOOL_ALERTS` or `POSTING_TOOL_WHERE`).
- `posting_reply_pages_send_reply`, `posting_reply_pages_send_text`, `posting_reply_pages_send_unavailable`: send
  `call_reply` rows through the caller's glue emit callback.
- `posting_reply_pages_emit_blob`: hash a payload with SHA-256 and emit `io_blob_part` and `io_blob_close`.
- `posting_reply_pages_render`: render a paged list inline or as a list blob with head, inline slice, `truncated=1`
  when capped, and `more=...`.

Bounded loops: `posting_reply_pages` has no loops of its own. Tests live in `tests/posting_reply_pages_test.c`.
