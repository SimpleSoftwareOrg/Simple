# short_title

A heading for one row of a list: at most 60 signs and 90 bytes, cut after a whole word (when at least 30 bytes stay, else after a whole sign), then an ellipsis.
A heading that fits comes back as it is, and so does one with bytes that are no UTF-8. Pure functions, no state; `posting_sheets` uses it.

The loop over the signs ends after 60; the two looks back go over the bytes before the cut once.
