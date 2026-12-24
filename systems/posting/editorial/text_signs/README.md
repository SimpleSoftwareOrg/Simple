# text_signs

Signs in the text of a post that nobody can see. Pure functions, no state. `compose`, `edit` and `show` use it, so that all
three have one rule.

| Sign | `compose`, `edit` | `show` |
|---|---|---|
| tab | becomes one space | named |
| CR LF | becomes one line break | named |
| any other character below U+0020 but the line break, U+007F, a CR alone, every character `json_utf8_hidden` names (U+0080-009F, U+2028, U+2029, zero-width and direction signs, soft hyphen, byte order mark, ...), U+2800 | refused | named |
| U+FE0F and U+200D where an emoji has them (`json_utf8_in_emoji`) | kept | not named |
| one U+FE0F right after any whole emoji: a picture, a skin tone, a flag, a key with its cap | kept | not named |
| the six tag signs of the flags of England, Scotland and Wales, each flag whole | kept | not named |
| spaces that leave a gap one can see (U+00A0, U+2000-200A, U+202F, U+205F, U+3000) | kept | not named |

- `text_signs_look(text)` counts them and gives the place of the first one and of the first refused one. A byte that is not
  UTF-8 counts as seen: the caller refuses such a text by its own rule.
- `text_signs_clean(text, room, bytes)` writes the text without tabs and CR LF into `room` and points `text` there. The result
  is never longer. False, and `text` as it was, when a refused sign is in it or the room is shorter than the text.
- `text_signs_say_refused` names the line, at most the last 24 characters before the sign that one can see, the number and the
  kind of the sign, how many follow, and how to get rid of it.
- `text_signs_put_stored` writes the stored text whole, or says that it is too long for the answer and that `show` has it.
- `text_signs_say_changed` says what `text_signs_clean` changed. `text_signs_say_unseen` is the line of `show`, for a text
  that was stored with such signs. Both write nothing when there is nothing to say.

A phone keyboard writes a U+FE0F after emoji that need none, and nobody would understand a refusal of that. A second one, one
between the two letters of a flag, and a flag that is cut or of another place are refused.

Known limit: U+FE0E is refused.
