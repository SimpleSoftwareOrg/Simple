# Going back to an older build while a channel is on

A newer build reads everything an older one wrote. The other direction is not always safe: an older build can refuse the
event log, forget planned posts, or change and delete messages that it must leave alone. Read this page before you deploy
an older build while any channel is on.

## Before you go back

1. Find the commit of the running build and of the build you would go back to. The deploy line of a release run shows both
   as `commit=...`.
2. For every change below, ask whether the older build contains it: `git merge-base --is-ancestor <change> <older commit>`
   (exit 0: it does). Where no commit is named, look for the value or name in the source of the older commit.
3. If a rule below applies and the older build does not contain the change, do not go back. Repair forward: a new build
   with the fault fixed.
4. If going back cannot be avoided, first read the "Before going back" line of every rule that applies: some need the channel
   on. Then switch every API channel off (`posting_switch_set` with `"enabled":false`), and read the rule's own text: switching
   off does not make every rule safe.

## Never go back below these

### More than 256 route rows (commit `ef4c46275`, limit 512)

- **Applies** from the first build whose routes need more than 256 rows. A route takes one row, a route that brings history
  takes a second, a retired route up to one. If unsure, treat it as applying.
- **What happens:** the older build refuses the event file as corrupt and does not start. The file is not changed.
- **Instead:** keep or deploy a build with the limit of 512.
- **Check afterwards:** the server starts and `posting_status` answers.

### A refused deletion is about one message (commit `1f82607ba`)

- **Applies** while any real channel is on.
- **What happens:** the older build closes a withdrawal after `resolve` with "online" without deleting anything.
- **Instead:** repair forward. If the older build runs, do not rely on `resolve` or `withdraw`: delete by hand.
- **Check afterwards:** for every post that was withdrawn, look on the channel and delete by hand what is still there.

### A message counts as online until it is proven gone (from the change with `POSTING_BOOK_LIVE_LEAVING`)

- **Applies** while any real channel is on and `alerts` names a message that is to be deleted by hand.
- **What happens:** for the older build such a message is gone as soon as the post is withdrawn. It sends an approved new text beside it,
  and a second `withdraw` closes the alert.
- **Instead:** repair forward. Before going back, end every such alert: look on the channel, delete by hand, then `resolve`.
- **Check afterwards:** look on the channel for two posts of the same event, and delete the older one by hand.

### No message row is ever given away (from the change "posting.content keeps 2,048 posts and 4,096 messages")

- **Applies** while any real channel is on and more than 128 posts were published. To see whether a build contains it: the directory
  `systems/posting/editorial/posting_out`.
- **What happens:** the older build keeps 128 posts and 128 messages and forgets the oldest. For a forgotten post it does not know that a
  message is online: its next correction goes out as a second post.
- **Instead:** repair forward. If the older build runs, call neither `edit` nor `approve` for a post that is already online.
- **Check afterwards:** look on the channel for two posts of the same event, and delete the older one by hand.

### An approved text that was given up (from the change "reject gives up a text that is held back")

- **Applies** while any real channel is on and somebody used `reject` on an approved text.
- **What happens:** the older build ignores that `reject`. The text counts as approved again and goes out when its way is free.
- **Instead:** repair forward. Before going back, call `withdraw` for every such post whose old message is gone, or take the channel off.
- **Check afterwards:** compare every post that is online with the text that `show` prints.

## Safe for the log, but with a trap

### One mode for a channel (from the change "a channel worked by hand gets nothing more from Simple")

- **Applies** while any channel is worked by hand or by the desk, or was, and is on a real service. To see whether a build contains the
  change: the directory `systems/posting/shared/posting_channel_mode`.
- **What happens:** the older build lets the last of the two calls count, `posting_channel_set` or `posting_channel_desc_set`. A channel that
  is by hand on one side only can send again there. The older build also ignores the "online" that a person gave with `resolve` for a post
  that failed before any call was made. That post counts as failed there, it can be scheduled again, and then it is online twice.
- **Before going back:** do this before step 4 above.
  1. For every channel that is worked by hand or by the desk, set both sides to the mode that `Mode that counts` names, also when it says so
     already: `posting_channel_set` with `"mode":2` for by hand or `"mode":3` for the desk, and `posting_channel_desc_set` with the same mode and
     `"service":0`, the other values as they are. Afterwards the answer has no line that begins with `Only the`.
  2. A Telegram channel with `account=TEST` (`posting_setup_show` with `{"section":"all"}`) refuses that descriptor. Switch the channel off first
     (`posting_switch_set` with `"enabled":false`) and leave it off. Then call `posting_rule_set` with
     `{"kind":"test_account","channel":<n>,"enabled":false}`. It is refused while posts of the channel wait or are online before their event:
     withdraw the post it names, do what the answer says, and call it again. Then set the descriptor as in step 1.
  3. Write down the `post_id` of every post that a person posted by hand and settled with `resolve` and outcome `online`. No call lists
     these posts: `alerts` and `waiting` drop the row as soon as it is settled. The nearest is `posting_where` with the `event_id` of each event
     that is not over (`find_events` gives the ids). Write down every post with `post_state=live` on a channel of step 1. Posts that Simple
     sent itself are among them, and that does no harm. A post from `compose` belongs to no event of the calendar. No call finds it without
     its `post_id`, so ask the people who posted by hand; `posting_show` with the `post_id` says `state: live`.
- **Instead:** while the older build runs, keep both sides at by hand or desk. Do not call `schedule`, or `resolve` with `send_again`, for a post
  of that list, whatever its row says.
- **Afterwards, for a channel of step 2:** once the newer build is back, call `posting_channel_desc_set` with `"mode":1`, `"service":1` and the
  other values as before. Then call `posting_rule_set` with `test_account` and `"enabled":true`, then `posting_channel_set` with its old
  mode, and switch the channel on last. While `account=TEST` is missing, the channel posts with the live bot. Every approval has to be given again.
- **Check afterwards:** look on each such channel for two posts of the same event, and delete one by hand. Once the newer build is back,
  every "online" that is in the log counts again.

### Named nights of a hand-written post (from the change "a hand-written post names the nights its text is about")

- **Applies** while an approved or planned post names events with `events`. To see whether a build contains the change: the directory
  `systems/posting/shared/post_nights`.
- **What happens:** the older build starts on the file and skips the lists. It follows only the seven days of such a post, so the post goes
  out although a named night was moved, renamed or cancelled while the older build runs. A post that the newer build already holds stays held.
- **Before going back:** do this before step 4 above. No call lists a planned post that waits for nobody, so take the hand-written posts from the
  page of posts or ask who wrote them. Call `posting_show` for each: where the `week:` line says `and also`, call `posting_withdraw`, or note the
  post and its nights.
- **Instead:** while the older build runs, look at the noted nights in the calendar before each of these posts goes out, and withdraw the post
  when one of them changed.
- **Check afterwards:** once the newer build is back, the lists count again, and a post that is not out yet is held when one of its nights
  changed meanwhile. Compare the noted posts that went out with the calendar, and correct them by hand.

### A day that became quiet after a post got its time (from the change "a planned post does not go out on a day made quiet later")

- **Applies** while a post is planned for a day that became quiet later. To see whether a build contains the change: the word
  `schedule_day_turned_quiet` in `systems/posting/editorial/schedule`.
- **What happens:** the older build looks at a quiet day only when a time is chosen. It sends such a post at its time, on the quiet day. A post
  whose time is over and that the newer build still holds goes out at once when the older build starts, if the late limit
  (`missed_limit_s`) has not passed.
- **Before going back:** do this before step 4 above. Call `posting_waiting` and read all pages. For every post that a quiet day holds,
  call `posting_withdraw`, or `posting_schedule` with a time on a day that is not quiet. Switching the channel off is not enough: the post
  goes out when the channel is on again within the limit.
- **Instead:** while the older build runs, call `posting_where` for the events of a day before you make it quiet, and withdraw their planned posts.
- **Check afterwards:** look on every channel for posts of the quiet days, and delete by hand what should not be there.

### Correcting a live post (from the change "a live post is corrected in place until the event is over")

- **Applies** while any post is live. To see whether a build contains it: the directory `systems/posting/editorial/correct_words`.
- **What happens:** the older build reads the log without an extra or a missing send. It refuses `edit` on every live post.
  Its advice (withdraw, edit, approve, schedule) makes a second, new post before the event's start and takes the post down
  for good after it.
- **Before going back:** approve or reject every correction that still waits, and wait until the approved ones are online.
  Only the newer build closes a waiting correction by itself when the event is over.
- **Instead:** do not follow that advice. Correct the text by hand on the channel.
- **Check afterwards:** read every live post of a running or coming event on its channel. Once the newer build is back,
  `posting_show` must give the text that is online; correct a difference there.

### A withdrawal while a correction is on its way (from the change "a withdrawal stays wanted while a correction is on its way")

- **Applies** while any real channel is on. To see whether a build contains the change: the word `pub_follow_lost_is_moot` in
  `systems/posting/editorial/pub_follow`.
- **What happens:** when the build changes in either direction while the answer to a deletion is outstanding, after a
  correction and a new text for the same post, a later `withdraw` can close the alert without deleting anything and without saying so.
  The message stays online. The older build also asks again about a lost correction whose message is already gone.
- **Before going back:** do this before step 4 above, while the channel is still on, because a channel that is off deletes nothing.
  1. Stop approving, editing and withdrawing.
  2. Call `posting_show` for every post that was withdrawn. `posting_alerts` and `posting_waiting` do
     not list a deletion that is just on its way, and a build without the directory `systems/posting/editorial/change_held` does not list
     one that waits because the channel is off, stopped or wants a pause.
  3. Wait until no line under `publications:` says `follow=delete_pending`, `follow=delete_in_flight` or `follow=edit_in_flight`,
     and settle every alert about a withdrawn post.
  4. Switch the channel off. `posting_status` must show no `held=` for it.
- **Check afterwards:** for every post that was withdrawn, look on the channel and delete by hand what is still there.

### Approvals of posts without an event on a channel with a button address (from the change "an approved post without a destination is named")

- **Applies in both directions, also when you go forward to this change,** while a channel has an id of kind 8 (the button's address) and
  a post that names no event is approved for it. To see whether a build contains the change: the file
  `systems/posting/shared/posting_content/src/posting_content_nowhere.c`. A channel with only a chat id is not affected.
- **What happens:** the approval no longer counts and the post is not sent. For a planned post nothing says so until it is due: it is in neither
  `posting_alerts` nor `posting_waiting`, `posting_approve` answers `this post is approved already`, and only `posting_show` has a line
  `not sent:`.
- **Before the change of build, to list them:**
  1. Have the channel's ids written down, all of them. Simple never shows an id: `posting_setup_show` says only `ids=1`. Without them do
     not take step 2. Take it only when `posting_waiting` has no row that asks whether a message is online: answer those rows first. Then
     switch the channel off.
  2. Call `posting_route_ids_set` with `route_id` 0, the channel and `"destinations":[]`. This is the one exception to the rule in
     operate.md (step 4 of the setup): the channel is off, and the same ids come back before any other call.
  3. After a minute `posting_alerts` has a row `approval_lost` for every planned post, and `posting_waiting` has a row for every
     approved one. Read all pages and write the `post_id`s down.
- **After it:** set exactly the same ids again, before any other call: messages that are online belong to them. Then
  approve these posts again: for each one call `posting_edit` with the text of `posting_show`, `posting_approve` and `posting_schedule`
  with its time. Switch the channel on last.
- **When nobody made the list:** for a post you know of, call `posting_withdraw`, `posting_edit`, `posting_approve` and `posting_schedule`.

### The list before a channel is switched on (from the change "switching a channel on shows what then goes out")

- **Applies** while posts, corrections or deletions wait on a channel. To see whether a build contains the change: the directory
  `systems/posting/editorial/switch_look`.
- **What happens:** the older build switches a channel on with one call and without a list, and everything that waits goes out at once. It
  also leaves the switch on when a channel is disabled, so enabling the channel sends at once.
- **Instead:** while the older build runs, read `posting_waiting` on every page before `posting_switch_set` or `posting_channel_set` with
  `"enabled":true`, and withdraw what should not go out.
- **Check afterwards:** nothing is needed; the newer build asks with the list again.

### The mark of the test bot (from the change that adds the setting `test_account`)

- **Applies** while any channel has `account=TEST` (`posting_setup_show` with `{"section":"all"}`). To see whether a
  build contains the change: the word `editorial_channel_account` in `systems/posting/editorial`.
- **What happens:** the older build does not know the mark and posts with the live bot (`TELEGRAM_BOT_TOKEN`) into the
  chat of that channel. A post approved for the test bot then goes out through the live one.
- **Instead:** before the older build starts, switch every channel with `account=TEST` off (`posting_switch_set` with
  `"enabled":false`), wait until `posting_show` says `in_flight` for none of its posts, withdraw what still waits, and keep it
  off while the older build runs. A withdrawn post that never went out then says `never sent, the post was withdrawn or
  changed`; `held=` in `posting_status` still counts it until the channel is on again.
- **Check afterwards:** read `account=TEST` again on the newer build before such a channel is switched on, and look in
  its chat for messages of the live bot.
