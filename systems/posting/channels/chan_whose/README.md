# Whose post an id is (`systems/posting/channels/chan_whose`)

A far side's list holds posts of ours and posts of others. This pure helper says to which publication the id of a listed post
belongs. It reads `posting.content` and keeps no state.

`chan_whose_of(look, remote_id)`:

- `OWN`: `posting.content` holds this id for the publication that is looked for.
- `OTHER`: it holds the id for another publication, or it holds another id for the publication that is looked for.
- `OPEN`: nobody of ours is known to have this id. The reader then compares the text and the time.

Without a state or a publication the answer is `OPEN`.

`chan_whose_event_start(look)` is the start of the event that the publication is about, or 0 when it is not known.

Test: `chan_whose_test`.
