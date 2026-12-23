# kept_words

What `show` says above the system's own text when a person edited a post and its event changed afterwards. Pure: values in, words
out; `posting_view` reads the state and calls `kept_words_put`.

In this order: that the text of the person was kept, what changed in the event since that text (the start with its old and new time),
the choices, and, when the text names the old start in numbers, that same text with the new time and date (`../text_time`).

`room` holds the text with the new time. `keep_free` is what the answer still needs behind it: a text that does not fit is named as
too long, never cut. Without a time zone no new time is offered.
