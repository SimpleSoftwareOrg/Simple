# posting_groups

Stateless helpers for the lines that tell a person what to do, used by `editorial.posting_alerts` and by the `waiting_all`
answer of `editorial.posting_view`. A group is a count, the oldest item, and the argument of its action.

- `POSTING_VIEW_GROUP_*` are the reasons why a post or a publication waits for a person. `posting_groups_waiting` has the line of each
  in `waiting_all`, in the order of the answer.
- `posting_groups_note` adds one item to a group. Equal times: the smaller id is the oldest.
- `posting_groups_put_arg` writes the argument by name: `post_id=`, `pub_id=`, `channel=`, `job_id=` or `site_id= reason=`.
- `posting_groups_put_line` writes `<label> count=N oldest_age_s=S action=<action> <argument>`, or `action=none` for an empty
  group.

It holds no state and reads only what the caller gives it. `posting_groups_test` and the tests of `editorial.posting_view`
cover it.
