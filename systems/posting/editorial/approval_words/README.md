# approval_words

Pure helper: what a person reads about an approval. The caller hands in the post's own values (`approval_words_post`), so it
depends on no module. `posting_ask` (approve, schedule) and `posting_view` (show, alerts) use the
same functions, and the facts come from `posting_content_approval_of`, the check the channels use before a call.

| Function | Purpose |
|---|---|
| `approval_words_check` | May this draft be approved with this hash? It must be the one `approval_words_show` writes now: text, pictures, button, and the event's title, start and end, on every channel. The event must hold, a rule must send it here, its brand must have a place, and the post must be whole with its pictures; or it corrects an older revision that is live, on a channel that can edit. A new post is refused once its event has begun. |
| `approval_words_sheet_hash` | The hash that a person sees and gives back. For the live bot it is the hash of the content; for the test bot it is another one, so a sheet read for one bot approves nothing for the other. The stored hash is always that of the content. |
| `approval_words_may_plan` | May this approved post be planned? An edit that is already on its way counts as planned. |
| `approval_words_send_why` | Why this post cannot go out: the cause of the approval, and after it the cause of the pictures. |
| `approval_words_refuse` | Writes lead, cause and what to do. Returns false and writes nothing when the approval holds. |
| `approval_words_put_why` | The cause alone, without the next step. |
| `approval_words_show` | The lines `content_hash:`, `button:`, `place:`, `starts:`, `ends:` and, if there is one, the cause, for `show`. |
| `approval_words_approved_for` | `; it goes to ...`, for the answer of `approve`. It ends in `, with the TEST bot` where that is so. |
| `approval_words_put_nowhere` | The first sentence of the answer of `approve` and `schedule` when the post has no destination yet: what is missing, and the call that sets it. Writes nothing when it has one. |
| `approval_words_put_nowhere_note` | The same in the line of a post in `approve_period`. |
| `approval_words_nowhere_step` | The same as reason and step of a row in `waiting` and `alerts`. |
| `approval_words_nowhere_change` | The same for a correction that failed because the destination was removed: set it again, then `edit` and `approve`. |
| `approval_words_picture_stays` | The line `picture:` of a post whose approval changes a live one: the picture online stays. |
| `approval_words_no_new_picture` | True and a refusal when a person gives pictures for such a post. |
| `approval_words_closed_for_edit` | Why `edit` does not change an approved or live post, and the way to a new text on this channel. |
| `approval_words_picture_too_long` | True when a picture has no address only because of the channel's prefix. |
| `approval_words_picture_form` | Why the channel cannot take a picture of this post as it goes out (`posting_picture_form_check`), 0 when it can. |
| `approval_words_picture_unknown` | A line for `show` when a picture's address has no known ending: nothing is refused, but a person should look. |
| `approval_words_moved_button` | ` button_address=changed from <old> to <new>` for an alert row. |
| `approval_words_start` | The event's present start, for a new revision made by a person. |

A picture the channel does not take (Viber: any ending but `.jpg` and `.jpeg`; the others: a format their adapter does not list, sent
without a picture prefix) is cause 25, `APPROVAL_WORDS_PICTURE_FORM`. It lives here
and not in the facts: `approve`, `approve_period`, `schedule` and `show` say it, and the call itself is still stopped by the codec.
The cause is not asked for a post that is live.

When the number of the post that is online is not known, on a channel that can edit, the cause is 21, `POSTING_APPROVAL_NO_NUMBER`:
`approve` is refused, and `show` and the refusal name `resolve` and the `pub_id`.

A new post whose event has begun is cause 26, `APPROVAL_WORDS_BEGUN`: `approve` is refused, and the refusal and `show` name `withdraw`, because a new post goes out
only before the start (`approval_words_too_late`). A correction of a live post is not refused for that. When a post is online that the
channel can not edit, the refusal of a draft names `reject` instead: `withdraw` would take back that post.

While a post is online and its event is hidden, `show` has the line `hidden:` and the answer of `approve` ends with the same words: the post is
still online, and `withdraw` takes it down (`approval_words_hidden`).

While an older text of the post is online and the channel cannot change it, the cause is 23, `POSTING_APPROVAL_OLD_ONLINE`: `schedule` is refused,
and the answer of `approve` says that the new text is not sent.

When an older message of the post turns out to be online after the text was approved as a new post, and the channel can change it, the cause is 24,
`POSTING_APPROVAL_OLD_CAME`: the approval does not cover a change of that message. A new `approve` of the same text does; `show` says what it then does.

A post without a text is cause 22, `POSTING_APPROVAL_NO_TEXT`: `approve` is refused, and `show` and the refusal name `edit`.

When a person typed the number of the message online (`next.typed`), Simple does not change it: `show` says so before the approval, and
`approval_words_by_hand` adds to the answer of `approve` that Simple has changed nothing, that the number has to be looked at first, and the step.
When Simple's own message is the newest and a typed one is online beside it, `approval_words_beside` names both. When the destination changed (`next.is_moved`), both say that Simple cannot change the old post.

A place is named by brand and language, never by its id. A changed setting (`posting_route_marks`) names every setting that changed;
such a post needs `approve` and `schedule`, no `edit`. For a live post the cause begins with `online:`, and the text says that nothing has
to be done unless the text online is wrong; when the event was moved, it says that a text with the old time is wrong now.

Every cause of `posting_approval_why` has its own sentence; one more says that the server's list of posts is full
and does not hold this one: Simple can neither send nor change nor delete it, and a person does that by hand. While another publication of the post is unclear (its answer was lost), neither a new text nor its approval is
accepted; the sentence names `resolve` and the `pub_id`, and `show` begins with `not settled:`. A moved event names both
times, a changed button both addresses. The longest sentence is under `APPROVAL_WORDS_MAX` (640) bytes. Examples:

- `Not planned: the event was moved from Friday, 15 January 2027 at 12:00 to Friday, 15 January 2027 at 13:00 after this post was
  written. To post it after all, call edit, then approve, then schedule.`
- `Not planned: the event was cancelled. Nothing goes out for it. If a post is still live, call withdraw to take it down.`

`tests/approval_words_fuzz.c` feeds any facts: the text never overflows its buffer.
