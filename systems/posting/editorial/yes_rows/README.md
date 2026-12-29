# editorial.yes_rows

One row of the post page says whether the person's approval still counts, who gave it and when, and if it ended, why it ended in a short clause.

`yes_rows_decide` is a pure decision over plain facts: zero person means `none`; a stale, rejected or withdrawn post is `ended` with its clause; an approved or scheduled post is `counts` unless the approval says it needs a new yes, then it is `ended` with the clause of the approval reason; a live post with exactly the approved text remains `counts`, also after the event is over. Any other state with a person is `none`. A `none` has a clause only while a message of an earlier text may be online: that one was approved, this text was not.

`yes_rows_put` finds the post by its number with `posts_find`, reads approval facts with `posting_content_approval_of` and `approval_words_why`, and writes the row only when the book holds the post. It writes nothing when the book or its entry is missing, or when an approved post has no approval facts: the page then says that it is not known.

Bounds: the post lookup scans at most `POSTS_CAP` entries once; the approval lookup is bounded by `POSTING_CONTENT_POSTS_CAP`; reason clauses are direct table indexes with a fallback, never a text search. The page writer calls it once per shown post. With `hides_person` the row holds no person: a login that only looks reads when a post was approved, not by whom.

Tests: `yes_rows_test` checks every state, every stale reason and every approval reason, the fixed rejected and withdrawn clauses, the fallback clause, and that a row without an approval has a clause only while an earlier text may be online. `posting_sheets_yes_test` checks the row stands once in every post state, its cells, and that no row is written without an entry.
