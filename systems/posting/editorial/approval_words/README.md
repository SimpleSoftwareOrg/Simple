# approval_words

Pure helper: what a person reads about an approval. The caller hands in the post's own values (`approval_words_post`), so it
depends on no module. `posting_ask` (approve, schedule) and `posting_view` (show, alerts) use the
same functions, and the facts come from `posting_content_approval_of`, the check the channels use before a call.

| Function | Purpose |
|---|---|
| `approval_words_may_approve` | Do the words allow an approval? The event must hold, a rule must send it here, its brand must have a place, and the post must be whole with its pictures; or it corrects an older revision that is live, on a channel that can edit. A new post is refused once its event has begun. The other gates are in `../posting_ask`. |
| `approval_words_sheet_hash` | The hash that a person sees and gives back. The only definition of it. The first half covers the revision of a post that was edited, so that a yes for an older text does not count again after an edit away and back, and what is read: the stored hash (text, pictures, language, button, start), title and end of the event, the name of the channel, the time zone, the picture addresses as they go out, what still holds the post up (`cannot go out`, `hidden`, `not settled`), for a lost approval the settings that changed, and `approval_words_will`: what approving does, why, everything it waits for, and for a withdrawn post what became of the deletion of the old message. Bytes 0 to 11 are the sum of that, 12 to 15 the rules a person set (`rules_setup_sum`), 16 to 27 the sum of the destination (service, bot, chat or page or account, feed or story, brand), and 28 to 31 the local day the post leaves on. So a refusal can say which of them changed. Only facts are hashed, no printed words. For a hand-written post it holds `week_sum` as well, what the `week:` line says, only while there is one. The stored hash is always that of the content alone. |
| `approval_words_sheet_why` | What does not hold any more, the first of: `PLACE_CHANGED` for the destination, also when the words changed with it and the old place is known; `DAY_CHANGED` when nothing but the day changed; `RULE_CHANGED` when a rule changed; else `STALE_HASH`. |
| `approval_words_sheet_day` | The local day a given hash was shown for, 0 when it named none. |
| `approval_words_other_day` | The refusal for `DAY_CHANGED`, with the new time and the old day. |
| `approval_words_put_after` | The line `after approve:` for an `approval_words_will`. The value is made in one place, `posting_ask_after_approve`; `show` prints it, `approve` acts on it and the hash holds it. Without a line: a post that is not asked, and a reason that another line of the sheet names. |
| `approval_words_after_the_yes` | The row `online:` of a post that has a message on the channel: what happens to that message after this yes. It reads the same `approval_words_will` as `after approve:`, so the two rows cannot say the opposite: `CHANGES` names the new text and `reject`, `DOES_NOTHING` says that the message stays also after the approval and who changes it. A reason that changed since then follows. |
| `approval_words_put_waits_for` | The same `WAITS` and `put_waits` phrasing for a planned post, ending in `it goes out by itself on <moment>` or, when `moment` is `NULL`, `it goes out by itself at that time.` |
| `approval_words_by_person` | The shared sentence for a channel not posted through its API. |
| `approval_words_sheet_moved` | For a refusal with `PLACE_CHANGED`: the place now, and the place the sheet was shown for if the given hash proves it. It also says whether the words changed too. Tried are the ids now and those before the last change, each with both bots. |
| `approval_words_is_being_sent` | Is the channel still to answer a send of this post? Then nobody approves or plans a text for it, whatever ended the approval. While the call waits for a pause of its bot, and after a 429, a refused key or a lost answer, it is false, and the rows of that case say what to do. A post at a desk worker is not covered yet. |
| `approval_words_may_plan` | May this approved post be planned? An edit that is already on its way counts as planned. |
| `approval_words_send_why` | Why this post cannot go out: the cause of the approval, and after it the cause of the pictures. |
| `approval_words_refuse` | Writes lead, cause and what to do. Returns false and writes nothing when the approval holds. |
| `approval_words_refuse_sending` | The same for a post on its way out: an approved or scheduled one is judged as for its sending. |
| `approval_words_put_why` | The cause alone, without the next step. |
| `approval_words_show_top`, `approval_words_show_rest` | The lines `content_hash:`, `unseen:` (only when the text of a draft, of an approved or scheduled post, or of a stale one that can be approved again holds signs nobody can see, `text_signs`), `button:`, `place:`, `starts:`, `ends:` and, if there is one, the cause, for `show`. `approval_words_show_top` writes the first two and says whether the post still waits to go out; `approval_words_show_rest` writes the others. `approval_look` puts its lines between them. |
| `approval_words_approved_for` | `; it goes to ...`, for the answer of `approve`. It ends in `, with the TEST bot` where that is so and Simple sends the post itself. |
| `approval_words_put_nowhere` | The first sentence of the answer of `approve` and `schedule` when the post has no destination yet: what is missing, and the call that sets it. Writes nothing when it has one. |
| `approval_words_put_nowhere_note` | The same in the line of a post in `approve_period`. |
| `approval_words_nowhere_step` | The same as reason and step of a row in `waiting` and `alerts`. |
| `approval_words_nowhere_again` | The same for a post whose approval ended because the destination went away: set it, then `show`, `approve` and `schedule`. |
| `approval_words_nowhere_change` | The same for a correction that failed because the destination was removed: set it again, then `edit` and `approve`. |
| `approval_words_picture_stays` | The line `picture:` of a post whose approval changes a live one: the picture online stays. |
| `approval_words_no_new_picture` | True and a refusal when a person gives pictures for such a post. |
| `approval_words_closed_for_edit` | Why `edit` does not change an approved or live post, and the way to a new text on this channel. |
| `approval_words_picture_too_long` | True when a picture has no address only because of the channel's prefix. |
| `approval_words_picture_form` | Why the channel cannot take a picture of this post as it goes out (`posting_picture_form_check`), 0 when it can. |
| `approval_words_picture_unknown` | A line for `show` when a picture's address has no known ending: nothing is refused, but a person should look. |
| `approval_words_moved_button` | ` button_address=changed from <old> to <new>` for an alert row. |
| `approval_words_start` | The event's present start, for a new revision made by a person. |

**What may read differently under the same hash.** This list is complete; `../../system/tests/posting_sheet_kinds_system_test.c` compares two
sheets line by line and drops only these:

- the hour in `proposed:` and `after approve:`, as long as the day stays; in `approve_period` also a later day;
- whether a new post waits for the week's batch or leaves alone, and with it the latest time;
- the rows `pub`, `publications:` and `more_publications=`, which only report earlier publications;
- the date in `online: this post was withdrawn and is wanted again since`;
- the value of a number typed by hand;
- while a live post's event is hidden: whether `withdraw` alone takes the post down or a person deletes it there first, when the delete right of the
  channel changes. Approving does the same in both cases.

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

A place is named by brand and language, and by the last four characters of each number (`posting_lines_put_place`), never by a whole one. A changed setting (`posting_route_marks`) names every setting that changed;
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
