# press_words

The words a person reads about one press: `press_words(family, action, status, told)` gives one fixed sentence.
It is a pure function over a `static const` table. `told` is the tool's refusal as `lib/mod/press` keeps it; it is only
matched by its beginning and never copied. A refusal that is not in the table gets the action's plain sentence
("Not approved. The post itself says why."). The page server does not use it yet.

- Good ends: "Marked as read." and "Approved. When it goes out stands beside the post." A title is not part of the
  sentence; who shows it puts the title beside it, with the person's rights of that moment.
- "Not approved: this post may already be online. Settle that first." is its own entry, never a plain "not approved".
- The tests make every refusal of "I have read this" by running `knowhow.ask`, and those of approve through the functions
  and tables of posting that write them, so a changed text turns a test red. A new cause in `posting_words`,
  `approval_words` or the picture forms is walked by itself; a new function that refuses an approval must be added to the
  test.
