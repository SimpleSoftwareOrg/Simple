# switch_look

Pure editorial helper: may a channel be switched on? It joins `switch_source` (what waits) and `switch_list` (words and code).

`switch_look_agrees(ask, text, sum)` is true when nothing would go out by itself, or when the code of the ask is the code of
the whole list and the ask starts at its first line. Otherwise it is false, and `text` holds the list from line `from`, with
its code on the last page. A line behind the end shows the list from its start. An ask for a later page never agrees, also with
the right code. A list that cannot be read or does not fit into `text` agrees to nothing and says so.

Each call reads the `SWITCH_SOURCE_PLACES` (6144) places at most three times: for the sum, for the first line and for the page.
