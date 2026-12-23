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
4. If going back cannot be avoided, first switch every API channel off (`posting_switch_set` with `"enabled":false`), and
   read the rule's own text: switching off does not make every rule safe.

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

### "The text still fits" about a corrected post (from the change "a person is asked whether a text written by hand still fits")

- **Applies** as soon as one question about a text written by hand was answered with `resolve` and `online` while the
  post was live with a corrected text (revision 2 or higher). If unsure, treat it as applying. To see whether a build
  contains the change: the name `EDITORIAL_FOLLOW_CLOSED_TEXT_FITS` in `systems/posting/editorial/editorial_follow`.
- **What happens:** the older build reads the log, but takes the answer for the end of the message. Its book has the post
  offline although it is online, so a new text for it can go out as a second post.
- **Instead:** repair forward. If the older build runs, do not edit, approve or schedule such a post on it. Correct or
  delete the message by hand on the channel.
- **Check afterwards:** look on the channel for a second post of the same event. Once the newer build is back,
  `posting_show` must say that the post is live.

### A post found by a look is a possible match (from the change "a post found by a look is a possible match, not Simple's own post")

- **Applies** while Google, Facebook or Instagram is on and any look has found a post after a lost answer, also when a
  person has answered the question since. If unsure, treat it as applying. To see whether a build contains the change: the
  name `EDITORIAL_FOLLOW_CLOSED_NOT_THIS` in `systems/posting/editorial/editorial_follow`.
- **What happens:** the older build reads the log, but takes every such message for Simple's own, also one that a person
  has refused with `resolve` and `not_online`. `withdraw`, or a cancelled or removed event (in some builds
  also a hidden one), then deletes that message on Google or Facebook, and an edit overwrites it. It may be somebody
  else's post.
- **Instead:** repair forward. If the older build runs, keep these channels off, and do not call `withdraw` or `edit` for
  a post of theirs. A deletion that the older build has queued goes out as soon as the channel is on again, also on a
  newer build.
- **Check afterwards:** before a channel is switched on again, read `alerts` and `posting_show` of its posts for a
  deletion that waits, and look on the channel whether every other post is still there.

## Safe for the log, but with a trap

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

### The mark of the test bot (from the change that adds the setting `test_account`)

- **Applies** while any channel has `account=TEST` (`posting_setup_show` with `{"section":"all"}`). To see whether a
  build contains the change: the word `editorial_channel_account` in `systems/posting/editorial`.
- **What happens:** the older build does not know the mark and posts with the live bot (`TELEGRAM_BOT_TOKEN`) into the
  chat of that channel. A post approved for the test bot then goes out through the live one.
- **Instead:** before the older build starts, switch every channel with `account=TEST` off (`posting_switch_set` with
  `"enabled":false`) and keep it off while the older build runs.
- **Check afterwards:** read `account=TEST` again on the newer build before such a channel is switched on, and look in
  its chat for messages of the live bot.
