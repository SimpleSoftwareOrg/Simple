# posting_length

How long a post's text is on a channel, and whether the channel holds it. It holds no state and does no I/O.

- `posting_length_units(service, text, units)`: Telegram (`service` 1) counts UTF-16 units, so an emoji counts as 2;
  every other service counts characters. False for text that is not UTF-8.
- `posting_length_fits(desc, text, pictured, size)`: with a picture the descriptor's `caption_max_chars` limits the text,
  or `text_max_chars` when it has none; without a picture `text_max_chars`. A limit of 0 is no limit. `size` gets the
  length, the limit used and the limit without a picture.

- `posting_length_caption_over(content, draft, text, words)`: true when the draft has a picture and its text does not
  fit under it on the channel; writes the sentence a person reads.
  For a live post on a channel that can edit, the picture online counts, not that of the draft.

`compose` and `edit` call it, so a text the channel would refuse at sending is refused before it can be approved.
