# mix.scheme

The module of `trade.mix` that keeps how many visitors an entry ticket stands for (F522). `mix.attend` counts visitors with it.
It keeps one selector, `mix.schemes` (172,048 bytes): the calendar's events (id, series, night, name, status) folded from
Venue's facts, and the schemes folded from `mix.scheme_set`, which it emits itself.

| Tool | Arguments | Answer |
|---|---|---|
| `set_sales_scheme` | `series_id` (a calendar series id) or `date` (one night); `from_date` (only with `series_id`; the old `series`, `from` are still read); `rows` (required, 0..8) of `who`, `product`, `price`, `visitors` | emits `mix.scheme_set` and shows the scheme; an empty list removes it; only a person may |
| `list_sales_schemes` | none | every scheme, then the series with an event in the last 30 or the next 60 days that have none |

## Rules

- A night's scheme wins over the scheme of its event's series. A series may have several, each from a first night: the newest
  one on or before the night holds.
- A row names a product (a point-of-sale product number), a price or both. Rows with a product that fit win over rows with a
  price alone. Rows of the same rank that fit the same ticket give a range.
- A ticket at 0 fits only rows that name its product.
- Two events on one night whose series have different schemes give none, and say so, until the night has its own.
- A cancelled or removed event gives no scheme.
- A series is named by its latest event's name: the calendar's series names are not routed to Trade, because a known kind newly
  routed into a known system cannot be rolled back (`docs/architecture.md`, section 6.4).
- The calendar routes carry the `backfill` flag, so older facts arrive after newer ones. Each kind of fact is kept by its own
  newest origin time; a tie goes to the later delivery. An imported fact has no time (`INT64_MIN`) and is the oldest.
- 1,024 events and 128 schemes are kept. A new scheme past that is refused; a fact past it is counted in `dropped`.

## Files

| File | Content |
|---|---|
| `mix_scheme.h` | the book, its layout pins, the lookup (`mix_scheme_on`, `mix_scheme_count`) and the module |
| `src/mix_scheme_book.c` | the folds |
| `src/mix_scheme_match.c` | the scheme of a night and the visitors of a ticket |
| `src/mix_scheme_args.c` | the arguments of the two tools |
| `src/mix_scheme_on.c`, `src/mix_scheme_text.c` | the checks, the dispatch, the replies |
| `src/mix_scheme_glue.c` | the tables, the reads and the emit helpers |
| `tests/mix_scheme_book_test.c` | newest fact per kind, first nights, cancelled and removed events, product over price, a full table |
| `tests/mix_scheme_ask_test.c` | a scheme set, shown and removed, a night and a later series scheme, every refusal, callers |
