# posting_sent

Pure helper: which posts and publications need no judgement any more, so that the waiting list leaves them out without asking every rule again. The caller keeps the room (`posting_sent_room`, in the waiting list part of `posting_view_order`) and fills it once per walk.

| Function | Purpose |
|---|---|
| `posting_sent_fill` | One pass over each book. Without one of the books nothing is finished. |
| `posting_sent_note_open_plan` | The caller names each post whose plan was not carried out yet; it is not finished then. The plans belong to a module, so they are not read here. |
| `posting_sent_is_finished` | The post is scheduled, no newer text is wanted, and its text is online by the publications book and by the content book, in the same revision and channel, and planned there too. No active alert and no open plan names the post. |
| `posting_sent_pub_is_finished` | The publication is live, and no action, no mark of `pub_follow` and no active alert names it. |

The event does not matter: a message for a coming event, a weekly message and a text without an event are finished as soon as they are online. What happens to them later comes as an alert, a new text or an action, and each of these ends the short way.

A finished one is in no group of the waiting list. `posting_view_sent_same_test` holds this against the whole judgement in random states. A new reason to wait for a message that is online needs its mark here.

Posts are found over an open map of 4,096 buckets for 2,048 posts, publications over the index of their own book.
