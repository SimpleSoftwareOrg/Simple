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

- `SWITCH_LIST_WAITS_NOTHING`, `_ENABLED`, `_PLACE`, `_QUIET_DAY`, `_TOO_LONG`, `_WORD`, `_KEY`, `_TIME`.
- `_TIME`: an approved post that nobody planned yet. It has nothing else to wait for and goes out when
  its week or a person gives it one.
- `has_no_time` stands beside every other wait of such a post, and `switch_list` says both.
- A thing waits for its turn; `place_sum` hashes the far-side place (new post or text now, deletion as sent), 0 when none.

Bounds of each search: a read touches at most one post slot or one publication slot directly; a post row scans at
most 4096 publications twice (its kind and a publication row), and a publication row finds its post in at most 2048
slots. A place hash walks at most 7 id kinds and 4 ids. A quiet check reads at most 64 quiet dates and 7 weekdays. A full
read walks at most 6144 places, so every loop inside a loop is bounded by these fixed capacities. No recursion, allocation or
writable static data.

## Strict proof and wait proofs

`posting_switch_source_test` checks the list against the call log of each story. A row with
`SWITCH_LIST_WAITS_NOTHING` whose time has come needs a call after the switch of the same post, kind and,
for a new post or new text, revision. Only a row marked under way may be met by a call from before the
switch. A call without a row is allowed only when it is a deletion of a post that stands in the list as under way and the story has
withdrawn it or cancelled its event. A row with `_TIME` may be met by a call or not; every other wait may not.

A channel that stopped itself for a missing key does not go on when the key is back: a person switches it on again, and the list says
what leaves then. The key story does the same, stopping the channel in at most 16 passes and 8 settle turns.

The proof keeps a page of at most `SWITCH_PROOF_ROWS` (64) rows and `SWITCH_PROOF_CALLS` (128) calls; a
story that brings more makes its case red. Each case plays at most `SWITCH_PROOF_PER_CASE` (32) of the
generated stories, refuses at most the fixed base list's strings, and prints the refused letters sorted.
Its loops are bounded by `SWITCH_SOURCE_PLACES` (6144), `SWITCH_PROOF_ROWS`, `SWITCH_PROOF_CALLS`, the
fixed story table `SWITCH_PROOF_MAX_STORIES` (768), and the two-day run `SWITCH_PROOF_STEPS` (288) of
600 seconds. The wait proofs play three stories for each cause, run the same two days of
`SWITCH_WAIT_DAY_STEPS` (288) passes, and stop at `SWITCH_WAIT_UNTIL_STEPS` (64) passes of 1800 seconds;
each search reads at most `SWITCH_SOURCE_PLACES` places. The quiet compare test checks all
`POSTING_LAST_LOOK_WEEKDAYS` (7) weekdays and one date with an older and a newer order.
