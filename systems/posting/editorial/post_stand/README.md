# post_stand

Reads the facts of `../post_step` for one post from the books: publications, `pub_follow` and `posting.content`. No state, no events.

`post_stand_of` gives the message that is meant, the record that is open or was the last, and the facts.

- **The message** is the live publication of this post on its channel that has to go, else the newest one. One that was closed by a mark does not
  count.
- **The record** is a call that is still open, whichever text it carried, else the publication of the current text.
- **Out** means that a call was started and has no answer (`sent.is_under_way`), or that Simple is still looking. `state=due` alone does not
  say that nothing went out.
- **Refused** is a change the channel answered with a status. A change that Simple held back is **closed**, also when it had a call number.
- **Wanted**: a message that came online late, after its text had been replaced, is wanted again when the new approval can change it.
- **Over** holds for an event whose end has passed and for one marked as completed.

What needs the alerts comes from the caller (`post_stand_source`): whether the channel is held, the phase, whether the event has news, whether a
look did not find the message, whether a part is missing.

`../../system/tests/posting_stand_system_test.c` plays stories through the whole system and names the row each one must meet.
