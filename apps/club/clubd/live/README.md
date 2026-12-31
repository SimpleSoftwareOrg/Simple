# `live`: the watcher of the pages at work

`clubd_page_live` holds the watcher (`apps/club/clubd/pagewatch`), the reader of the event log and its buffer. It stands in the room of the page, so each
application of an exchange has its own. `told` forgets everything; the log is not open yet then, so the first question begins.

- `clubd_page_live_mark`: catches up with the log and gives the mark, 0 when it is not sure. `/look` asks it before it reads its page, the open line four times
  a second.
- `clubd_page_live_state`: the same catching up, then whether a page this person holds is the same, changed or gone. Passing minutes are no change.

It begins at the end of the log and never reads it whole (`evfollow_args.after`). When the log cannot be read there is no mark until the next minute; then it
begins again at the end, and all marks are higher than before. The tests are `page_line_test`, `file_line_test` and `page_line_cost_test` in `apps/club/clubd`.
