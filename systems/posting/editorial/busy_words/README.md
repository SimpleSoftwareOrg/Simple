# busy_words

One refusal for the settings of a channel that must stay while posts of it are under way: the service (`posting_setup`,
`posting_channel_desc_set`) and the bot (`form_setup`, `test_account`). Values only: no state, no events, no module is read.

`busy_words_refuse(out, busy, kept)` returns false and writes nothing when `posting_content_busy_of` found no post. Otherwise it
returns true and writes that the channel keeps its `kept`, how many posts wait for their time, are due, being sent or without an answer, are
online, or are withdrawn but not yet deleted there, what ends each of these, and the first post for `show`.

The chat of a route is not held by this: a wrong chat number is repaired while a post of the stopped channel is due, and the place that
was approved (`../../shared/posting_route`) already stops a post for another chat.
