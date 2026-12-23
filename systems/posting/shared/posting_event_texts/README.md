# posting_event_texts

The seven texts of one calendar event, cut out of one tail: who plays, the long and the short descriptions, the dress codes.
Plain values, no state and no events: `posting_content` keeps the texts and calls these functions.

- `posting_event_texts_head_of` reads the 40 bytes of `calendar.event_content_set`: the id, seven lengths in the order of the
  tail, the mask of cut texts. `posting_content` checks at build time that both have the same layout.
- `posting_event_texts_valid`: an id, every length within its room, only known bits in the mask, a tail of exactly the sum of
  the lengths, reserved bytes zero.
- `posting_event_texts_put` clears all seven rooms and copies each text into its own. Call it only after `valid`.

`tests/posting_event_texts_test.c` covers these; the folding is tested in `../posting_content/tests`.
