# switch_look

Pure editorial helper: may a channel be switched on? It joins `switch_source` (what waits) and `switch_list` (words and code).

`switch_look_agrees(ask, text, sum)` is true when nothing would go out by itself, or when the code of the ask is the code of
the whole list and the ask starts at its first line. Otherwise it is false, and `text` holds the list from line `from`, with
its code on the last page. A line behind the end shows the list from its start. An ask for a later page never agrees, also with
the right code. A list that cannot be read or does not fit into `text` agrees to nothing and says so.

More than `SWITCH_LOOK_MOST` (128) waiting things agree to nothing: nobody reads that many before a yes. The answer says so and
asks to reject the posts that shall not go out.

Cost: one walk over the `SWITCH_SOURCE_PLACES` (6144) places for the sum and one for each page up to the asked one, so at most
nine. Counted in user instructions of a release build with a full book of 2,048 posts: nothing waits 0.7 M (empty book), 10
wait 62 M, 20 wait 103 M (second page 126 M), 128 wait, last page, 1,800 M.
