# switch_source

Pure editorial helper: the switch list of one channel, read from `posting.content` with the judgement of `goes_out`.
The caller gives `goes_out_facts` (content, held clock, keys, rules and `refuses`) and a channel.

`switch_source_read(facts, place, &item)` maps places `0..POSTING_CONTENT_POSTS_CAP-1` to the slots of `posts` and the
slots behind them to `pubs`. It returns false for an unused slot, a place behind the end, a bad channel or a channel
worked by hand. Which slots belong to the channel, one thing standing once, deletion runs, under way and a new post
whose event has begun stay here. Everything else is `goes_out_when_open` asked once per new post or new text with its
due time and the quiet day from `posting_last_look`; the answer is translated by one table over all `goes_out_why`.
A disabled channel gives `_ENABLED` first, then a missing bot key gives `_KEY` when nothing else waits, and a call out
or a lost answer stands in the list whatever the judge says.

- `SWITCH_LIST_WAITS_NOTHING`, `_ENABLED`, `_PLACE`, `_QUIET_DAY`, `_TOO_LONG`, `_WORD`, `_KEY`.
- A thing waits in the list for its turn; the list shows its words, order and code through `switch_list`.

Bounds of each search: a read touches at most one post slot or one publication slot directly; a post row scans at
most 4096 publications twice (its kind and a publication row), and a publication row finds its post in at most 2048
slots. A quiet check reads at most 64 quiet dates and 7 weekdays. A full read walks at most 6144 places, so every
loop inside a loop is bounded by these fixed capacities. No recursion, allocation or writable static data.
