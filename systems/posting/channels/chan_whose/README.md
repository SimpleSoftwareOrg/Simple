# Whose post an id is (`systems/posting/channels/chan_whose`)

A far side's list holds posts of ours and posts of others. This pure helper says to which publication the id of a listed post
belongs. It reads `posting.content` and keeps no state.

`chan_whose_of(look, remote_id)`:

- `OWN`: `posting.content` holds this id for the publication that is looked for.
- `OTHER`: it holds the id for another publication as its own or typed number, or it holds another id for the publication that is looked for,
  or a person said before that this message is not the post of this publication.
- `MAYBE`: a look found it for another publication, and no person has said yet whether it is that one. The reader then compares the text and the
  time, and a post that fits is in doubt.
- `OPEN`: nobody of ours is known to have this id, or a person said only for another post that it is not that one. The reader then compares the text and the time.

Without a state or a publication the answer is `OPEN`.

`chan_whose_is_closed(look)`: the publication was closed by a person or a newer version. `../chan_watch` then raises no alert for it.

`chan_whose_event_start(look)` is the start of the event that the publication is about, or 0 when it is not known.

Test: `chan_whose_test`.
