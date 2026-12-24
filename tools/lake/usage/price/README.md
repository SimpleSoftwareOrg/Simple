# tools/lake/usage/price

What one answer would cost at public list prices. Pure: no files, no clock, no floating point. It is not what anybody
paid: plans, discounts, batch prices, regional prices and tool fees are not in it.

## The table

One line per price, each with a line end, tabs between the columns, at most 256 lines:

| Column | What |
|---|---|
| model | the name in the answer, 1 to 64 bytes |
| from | first day of the price, UTC, `2026-01-02` |
| above_prompt | the price is for prompts above this many tokens; `0` is every prompt |
| fresh, cache_read, write_5m, write_1h, out | whole micro-dollars per million tokens, `-` is unknown |
| source | where the price stands and the day it was read, 1 to 128 bytes |

A line that is not valid, or the same model, day and size twice, refuses the whole table; `line` holds its number.

`prices.tsv` holds list prices of the Claude API. The day of a row is the launch of the model or the change of its price
in the release notes (`https://platform.claude.com/docs/en/release-notes/overview`). The release notes do not name every
price on the launch day; where they name no later change, today's price page is taken for the whole time. Prices for
fast mode are left out on purpose: such an answer has another model name (`model+fast`) and shows as unpriced.

## The price of an answer

- Of the rows of exactly this model whose day is not after the day of the answer (UTC) and whose size is below its
  prompt, the newest wins, then the one with the largest size.
- The prompt is fresh input, cache read and both cache writes together. Text and thinking share the output price.
- `millionths` is exact: tokens times price, in millionths of a micro-dollar. 1,000,000,000,000 is one dollar.
- **No row or an unknown price never means free.** Those tokens are counted in `unpriced_tokens`.
- A kind that is unknown in the answer adds nothing and sets `partial`. The prompt may then be too small for its row.
- A sum above 64 bits is an error: `false`, and the cost is empty.

## Tests

`usage_prices_read_test`, `usage_price_of_test`, `prices_file_test` (the committed table) and `usage_price_fuzz`: a table
is taken whole or not at all, unpriced tokens never exceed the known ones, and an error leaves an empty cost.
