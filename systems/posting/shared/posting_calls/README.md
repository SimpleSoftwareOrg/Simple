# posting_calls

Pure shared rule for `systems/posting`: what the start and the end of a call to a channel say about a message. Plain values, no state.
`posting_content` hands them over from `channels.started`, `outcall.go` and `channels.ended` and checks at build time that the numbers are the
catalog's.

| End of a call that makes a post | What the row keeps |
|---|---|
| online | the call counts as out until `editorial.pub_live` is there |
| unknown, but for a container | lost: the message may be online, until it is found, or a person says it is not there |
| anything else | nothing is left online by this call |

- A send or a publishing step is under way from `channels.started` on and has left with `outcall.go` (`posting_calls_note_left`); any end
  but online or unknown clears both.
- A lost call stays lost when a later call of the same message is refused, by the channel or before it was sent.
- A refusal without an answer of the channel (no HTTP status, never connected) says that nothing was sent (`POSTING_BOOK_CHANGE_UNSENT`).
- A change that has to wait (rate limit, full queue, sign-in) is not settled.
