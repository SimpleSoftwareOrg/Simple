# systems/posting/editorial/posting_waits

Says for each post and each publication in which group of "Waiting" it stands, or in none. Pure: it reads the facts of a look
(`posting_facts`) and writes `post_waits`, `pub_waits`, `post_told` and `post_refused` of `facts->order`.

`posting_view_note_waiting(facts)` looks once at every publication and then once at every post (4,096 and 2,048 places). The
publications come first, because a post without a group of its own asks whether its own publication has one.

`posting_view` orders the rows by these groups and shows one row for a post. Its tests hold the groups:
`posting_view_list_step_test`, `posting_view_not_sent_test`, and the stories of `posting_claims_test`.
