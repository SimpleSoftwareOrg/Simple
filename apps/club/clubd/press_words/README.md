# press_words

The words a person reads about one press: `press_words(family, action, status, told)` gives one fixed sentence.
It is a pure function over `static const` tables. `told` is the tool's refusal as `lib/mod/press` keeps it; it is only
matched and never copied. A row matches by the beginning of the text; the few rows for answers about a time, which begin
with a channel's name or a date, also name a part that the text holds. The result is never empty. A refusal without a
row, an empty or missing text and a text cut before the end of a row's beginning get the action's plain sentence
("Not approved. Look at the post to see why."). The page server does not use it yet.

- Approve and schedule share the rows. A text that begins "Not approved: " or "Not planned: " is matched after that
  beginning; a row gives a sentence per action, or none where the tool of that action does not give the refusal.
- Posting keeps one list of how approve and schedule refuse (`systems/posting/shared/posting_refusals`). It is a helper
  of posting, and border rule BU1a lets no application's running code use it, so there are two: the rows here and the
  list, which `press_words_refusals_test` holds together. A row left here for an entry that was removed is not caught.
  An entry of the list without a mark in that test is red, and so is one that gets only the plain sentence; a mark for
  an entry that is gone does not compile.
- The first row that fits wins; `press_words_row_at` lets a test see that no row hides a later one.
- Good ends: "Marked as read.", "Approved. What happens next stands beside the post.", "Planned. What happens next
  stands beside the post." A title is not part of the sentence; who shows it puts the title beside it, with the person's
  rights of that moment.
- "may already be online" has its own sentence, never a plain "no".
- The tests pin the sentence of every reason, cause, picture form, state, answer about a time and held row. They make
  the texts through `knowhow.ask` and through the functions and tables of posting that write them, so a changed text
  turns a test red, and so does a new cause, answer about a time or held row. A new function that refuses must be added
  to the test.
