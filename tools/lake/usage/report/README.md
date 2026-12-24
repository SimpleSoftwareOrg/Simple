# tools/lake/usage/report

`usage-report STATE_DIRECTORY PRICES` adds up `answers.tsv` and writes `tokens.tsv` into the same folder: where tokens go, and
what they would cost at list prices (`tools/lake/usage/price`). It is not what anybody paid. It knows no clock.

## `tokens.tsv`, 12 columns

One line per dimension and key, tabs between the columns, whole numbers.

| Column | What |
|---|---|
| dimension | `day` (UTC), `model`, `account`, `session`, `agent`, `agent_type` |
| key | the day, name or id |
| answers | how many answers |
| fresh, cache_read, write_5m, write_1h, out_text, out_think | tokens; empty when no answer of the line reported this kind |
| list_price | micro-dollars, rounded down; empty when no token of the line has a price |
| unpriced | tokens whose model or price is not known. **They are not in the list price and they are not free** |
| partial | answers in which at least one kind is unknown |

- **Every answer is in every dimension**, so each dimension has the same total. Without a name the key is `(no day)`,
  `(no model)`, `(no account)`, `(no session)`, `(no agent)` or `(no agent type)`. `(no agent)` is the work of a session itself.
- An account in the row of the answer wins over `owners.tsv` (`tools/lake/usage/owner`), which may be missing.
- Prices are added up exactly, in millionths of a micro-dollar, and divided once, when they are written. So the written prices
  of a dimension may add up to less than its total, by under one micro-dollar per line.
- The lines stand in the order of the dimensions above, and inside one in the order in which the keys first came.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done, also without any answer |
| 1 | usage |
| 2 | the prices or `owners.tsv` are not valid; standard error names the lines |
| 3 | `answers.tsv` is damaged or has no line end at its end |
| 5 | a limit is full, or a sum needs more than 64 bits |
| 6 | the state folder cannot be written |

On any code but 0 `tokens.tsv` is as before. It is replaced as a whole.

## Memory, all of it static

| Buffer | Limit | MiB |
|---|---|---:|
| groups of all dimensions together | 65,536 | 10 |
| index of the groups | | 0.5 |
| text: read window, then the new table | 65,536 lines of 286 bytes | 17.9 |
| owners | 4,096 | 0.4 |

## Tests

`usage_report_test` (a table made by hand, equal totals, unknown prices) and `usage_report_edge_test` (sums above 64 bits, a
full table, bad input, a failing folder), both in memory.
