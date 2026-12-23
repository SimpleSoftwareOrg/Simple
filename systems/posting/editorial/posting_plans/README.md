# posting_plans

The planned time of every post, and whether the plan was lost. `posting_alerts` keeps this book in its state and folds it from
the log; it is a helper: no events of its own, no clock, no writable data.

One row per post, 2,048 rows, as many as `posts` holds, so a post never lacks one (`refused` counts it if that changes).

| Call | When | What changes |
|---|---|---|
| `posting_plans_drafted` | `post_drafted` | the channel and the event's start as the post was written |
| `posting_plans_scheduled` | `post_scheduled` | planned for that time; an earlier loss is over |
| `posting_plans_went_out` | `pub_due` | remembers the publication and what its text was written from, the plan stays |
| `posting_plans_is_live` | `pub_live` | the plan is done, also a lost one whose send was on its way; returns it, else NULL |
| `posting_plans_note_online` | first `pub_attention_needed` of another publication than that one | what the text online was written from: the draft of now, when nothing better is known |
| `posting_plans_note_sent` | the same, when it is known what that text was written from | that, also when a newer draft waits by now |
| `posting_plans_online_from` | reading | whether the text online was written from these facts of the event |
| `posting_plans_gone` | `pub_follow_closed`, deleted by hand | a post that was online becomes a lost plan; returns it, else NULL |
| `posting_plans_let_go` | `pub_follow_closed`, a person said the found message is not this post | forgets the publication, so a later look at that message ends no plan and loses none |
| `posting_plans_ended` | `post_withdrawn`, `post_rejected` | no plan |
| `posting_plans_lose` | `post_stale` | a planned post becomes lost and keeps the start that was approved; else NULL |
| `posting_plans_stop` | `post_stale` 7 | as `posting_plans_lose`, and also a post without a planned time (`due_utc` 0); NULL when it is online |
| `posting_plans_lost` | reading | the lost plan of a post, or NULL |
| `posting_plans_out` | reading | the plan that went out as this publication and is not live, or NULL |
| `posting_plans_of` | reading | the row of a post, or NULL |

A post whose sending was refused is still planned, so losing its approval then still counts.
