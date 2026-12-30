# approval_look

Pure helper: what in the text of a post a person should look at before saying yes. It finds nothing itself (`text_look` does) and refuses nothing.

| Function | Purpose |
|---|---|
| `approval_look_show` | The lines of `approval_words_show_top` and `approval_words_show_rest`, and between them the look, when `room` is set and the post can still go out and is neither live nor over: the sum `look at N places before you say yes`, `look:` lines for links and contacts in the order of the text, one line for all links on the host of the image base, one line for all long dashes, and `look: and N more places` when room or the 16 kept finds run out. Nothing at all when `text.len + 4608` bytes would not remain in `buf`. With `is_apart` the finds only go into `room` and no line is written: the page writes them itself. |
| `approval_look_places` | How many places were found. |
| `approval_look_lines`, `approval_look_line` | The same lines one by one, for the page. A line answers how many places it covers. |
