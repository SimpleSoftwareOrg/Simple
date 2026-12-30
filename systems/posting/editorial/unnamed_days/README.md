# editorial.unnamed_days

Says that the text of a hand-written post speaks of a day whose event nobody follows. It asks only and refuses nothing.

A day of the text (`text_dates`) is followed, and so not said, when it is over, when it lies in the seven days of the post
(the window of `week_watch`), or when a named night begins, runs or ends on it. A named night that the week book does not
hold covers every day: its date is not known, so nothing is asked. At most 3 days are written out, then "and of more days".
When `text_dates` left out days (`is_cut`), a sentence says that the text has more dates than are checked, also when all checked days are followed.

Bounds: at most 8 days, each against at most 8 named nights, each of these one walk over the 128 events of the week book.
Tests: `unnamed_days_test`.
