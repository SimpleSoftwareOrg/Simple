# approval_watch

Pure helper for `editorial.drafting`: finds the approved and planned posts whose approval no longer holds. No state, no clock.

- `approval_watch_has_approved(content, event_id)`: is a post of that event (or any post, with `NULL`) approved or planned?
  `drafting` asks it after a change and then wakes one second later.
- `approval_watch_next(content, &walk, &finding)`: the next post whose approval does not hold, with the cause
  (`posting_approval_why`), the reason for `editorial.stale_wanted`, and the attention reason when the post is live.
  A cause a person can only wait for or that ends by itself (event over, button without an address) is no finding.
- It looks at a post with the kept hash first (`posting_content_glance`) and computes everything fresh only when that finds something. So a
  tick costs little with many approved posts, and a finding never rests on the kept hash.
- A post is skipped when both its written and its present start are before `walk.now_utc`, before anything is computed for it.
- An approval given for an edit of a live post is judged as an edit: a cancelled event is no finding for it.

| Cause | Stale reason | Attention for a live post |
|---|---|---|
| moved | 1 event changed | 1 event changed |
| button's address | 1 event changed | 5 address changed |
| picture, title or end; event hidden | 1 event changed | none here |
| removed / cancelled | 2 / 3 | none here: `drafting` writes 2, 3 or 4 in the step of the event |
| approval in an older form | 4 rule changed | none |
| place, story or feed post, picture base or zone changed | 4 rule changed | none: only posts that are not out yet |
| no route sends this event to the channel any more | 5 channel disabled | none: only posts that are not out yet |
| the event is not among those posting holds | 1 event changed | none |

The caller does the bounded work: `drafting` writes at most `DRAFTING_CHECK_BATCH_MAX` (4) of them in one tick and wakes for the
rest. A post that went stale has no approval any more, so it is written once.
