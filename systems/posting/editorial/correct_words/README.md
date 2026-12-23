# correct_words

Pure helper: may a person write a new text for this post, and if not, the sentence that says why. It holds no state; the caller fills
`correct_words_case` from the states it reads and says in `message` what became of the message of the post. `posting_ask` uses it for `edit`,
and for an `approve` whose message is gone.

| Function | Answer |
|---|---|
| `correct_words_is_draftable` | Whether a post in this state takes a new draft at any time |
| `correct_words_edit_is_open` | Whether `edit` makes a draft |
| `correct_words_why_not` | Why it does not, and what the person can do; nothing is written when there is no better sentence than the general one |

One rule for the whole life of a post that is online: `edit` makes a draft, a person approves it, and the message is changed in place,
until the event is over. That needs a message whose number Simple noted itself, on a channel that changes messages, at the place it was
sent to, and not reported gone. Otherwise the sentence says to correct it by hand; it names a new post only before the start.
