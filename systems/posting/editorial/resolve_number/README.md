# resolve_number

The number of the message that a person names when they answer `resolve`. Values only: no state, no events, no module is read.
`posting_ask` hands over the place (`../sent_place`) and what the person gave; the forms of a number are in `../message_number`.

| Function | Answer |
|---|---|
| `resolve_number_of_send` | the number of a first send, or the sentence of `../resolve_words` that says why it is refused |
| `resolve_number_of_edit` | an edit keeps the number Simple knows; a number or an address given with it must name the same message. With `is_corrected` (the known number was typed by a person and the change was refused) another number may take its place |

Whether another live post has the number already is asked of the book: `pub_follow_number_owner`.
