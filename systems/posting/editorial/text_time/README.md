# text_time

Pure helper: puts the new start of an event into a text that a person wrote. No state, no events, no clock.

`text_time_apply(text, move, out)` copies the text and replaces the old local start wherever it is written as

| written | example |
|---|---|
| time | `23:00`, `9:30`; `23.00` only when `h` or the Bulgarian letter for hour follows, because it could be a price |
| date | `8.11`, `08.11`, `8.11.2026` |

The width is kept: `09:00` stays two digits. A number inside a longer one (`123:00`, `23:00:15`, `8.11.2025`) is not the
start and stays. Words such as weekdays and months are never changed: the caller tells the person when the day changed.

`out->clocks` and `out->dates` count the places. The answer is `false` when nothing was replaced or the result does not
fit into `out->cap`; then `out->text` is not to be used.

`posting_view` shows the result beside the text of a person whose event was moved. Nobody sends it without a person.
