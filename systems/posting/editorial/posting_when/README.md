# posting_when

Reads the time a person writes for a post and says in words what happens to the post. Pure code without state, clock or
events; `posting_ask` chooses the time (`posting_ask/README.md`, "When a post goes out") and hands over plain dates.

- `posting_when_read`: `YYYY-MM-DD HH:MM` into its numbers. It checks the form and the clock, not the calendar.
- `posting_when_say`: one text for each `POSTING_WHEN_*` outcome. An accepted time gives the channel, week day, date, venue
  time and UTC second, and how to change or stop it. A refusal names the cause and the nearest time that works, or that
  there is none.
- `posting_when_say_state`, `posting_when_say_closed`: why a post that is not approved or was already sent cannot be planned,
  and what to do.
- `posting_when_too_late`: whether a `due_utc` passed longer ago than the missed limit, and the refusal in words. `posting_when_say_late`: the
  same for a time that is already read; `resolve` uses it.
- `posting_when_put_time`, `posting_when_put_channel`: the same wording for other sentences.

A moment whose local time is not known is printed as `due_utc <seconds>`.

`tests/posting_when_test.c` and `tests/posting_when_fuzz.c` cover reading; every sentence is pinned in
`schedule/tests/schedule_choice_words_test.c`.
