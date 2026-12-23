# sent_place

Pure helper: does the place a publication was sent to still count as its place, and which is it? It holds no state and emits nothing.

| Function | Answer |
|---|---|
| `sent_place_of` | true when the place still holds, and the place as a `message_number_place`; `is_unknown` when it does not hold or has no id to compare with |
| `sent_place_holds` | only the yes or no of `sent_place_of`, for a caller that compares no number |
| `sent_place_channel_can` | true when the channel runs through its API and has the flag (`CAN_EDIT`, `CAN_DELETE`) |

A message number means nothing without its place. At Google the kept number is short: under another location it names nothing, and "not
found" there would count as deleted while the old message stays online. So every caller that asks a channel to change or delete a message
asks here right before it: `pub_follow` for an approved edit, a withdrawal and an operation offered again, `posting_ask` for a deletion
asked once more. It goes on only when the answer is true. A caller that also compares a number goes on only when `is_unknown` is 0 too.
Otherwise no call goes out and a person is told to do it by hand.

Unknown counts as not held: no content, another channel, a publication or post that is no longer in the book, a route that is gone. A
place that was changed and changed back holds again.

`sent_place_source` names what the answer is read from; today that is the route. A call that already waits in `chan_sync` when the route
changes is not covered here.
