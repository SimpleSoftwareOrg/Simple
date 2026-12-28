# post_stand

A helper: reads the facts of `../post_step` for one post from a list of publications, the book of `../pub_follow_book` and `posting.content`.
No state, no events, no module.

`post_stand_of` gives the message that is meant, the record that is open or was the last, and the facts.

- **The message** is the live publication of this post on its channel that has to go, else the newest one. One that was closed by a mark does not
  count.
- **The record** is a call that is still open, whichever text it carried, else the publication of the current text.
- **Out** means that a call has left and has no answer (`posting_book_is_being_sent`, also for a withdrawn post), or that Simple is still
  looking. `state=due` alone does not say that nothing went out. A call that the bot has only queued **waits**.
- A change whose text has become stale does not wait any more: it is **closed**, also in the moment before Simple writes that down.
- **Refused** is a change the channel answered with a status. A change that Simple held back is **closed**, also when it had a call number.
- **Wanted**: a message that came online late, after its text had been replaced, is wanted again when the new approval can change it: the right to
  change is there and the destination is the same. A message that a person posted by hand is never changed or deleted by Simple. Else it has to go, and the text that was approved is **stale**, not a draft.
- **Over** holds for an event whose end has passed. One that is only marked as **completed** has a value of its own: a post online can still be
  changed.

What needs the alerts comes from the caller (`post_stand_source`): whether the channel is held, the phase, whether the event has news, whether a
look did not find the message, whether a part is missing. A missing part counts only while no message is there, so a caller that asks about a
message leaves it out (`posting_facts_stand_of_a_message`); the question for the part asks for the old message first, and would come back here.

`../../system/walks/tests/posting_stand_system_test.c` plays stories through the whole system and names the row each one must meet.

Its loops over the publication list compare the first eight bytes of the wanted id before the rest and are bounded by the list's count
(at most `PUBLICATIONS_CAP`, 4,096).
