# post_moves

Pure helper: which call helps a text that waits for a person. `post_moves_named` reads the facts of `posting_content_approval_of` and the state of
the post, and the first row of one table that fits decides. `../lost_words` puts the step into words for `alerts`, `waiting`, `show` and the
notices, so that no two lists name different calls, and none names a call that would be refused.

A text goes out as a new post, or it corrects the post that is online (the channel can edit it).

| Event | New post | Correction |
|---|---|---|
| public and ahead | draft: `approve`; approved: `schedule`; stale: `edit`, or `approve` when only a setting changed | the same |
| moved | `edit`; approved: withdraw, then edit | the same |
| hidden | publish the event first; a draft beside a post that cannot be changed: `reject` | as for a public event: a wrong text online is worse than a corrected one |
| begun | `withdraw`: a new post goes out only before the start | as for a public event |
| over | `withdraw` | draft: `reject`; else leave it: `show`, nothing goes out and the post that is online stays |
| cancelled or removed | `withdraw` | `withdraw` |

While a post is online that the channel can not edit any more, a new text is not sent beside it. Before the start the step is "replace":
`withdraw` takes the old post down, then edit, approve and schedule. After the start a draft is closed with `reject`, and an approved text is
left (`show`): `withdraw` would take back the post that is online, and that post may be right.

A message that was withdrawn and is still being taken down is no such post: the new text takes the steps of a new post, and
`posting_facts` lets an approved one wait (`show`) until the message is gone, or names `resolve` when the deletion was refused or lost.

A post without an event has no start that ends it: its phase is always "ahead" (`posting_phase_start_of`).

A stale post whose event no rule sends to the channel any more is written with `compose`. An event that posting does not hold for lack of room
changes nothing here: the post waits. A lost answer or an unknown number comes before all of this (`lost_words_settle`).
