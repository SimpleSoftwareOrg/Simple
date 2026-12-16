# supply.ask

The tool module of `trade.supply` (F524). It handles `call.asked` for the first six tools of `supply_table` (rows 6 to 8,
the report tools, are `supply.report`'s since F525), reads `supply.book`, and emits at most one fact and one `call.reply`. A tool
number of no row (a newer version declared it, and this one runs after a rollback) is refused at once; no other module
answers it.
Changes need a signed-in person; a refusal emits only the reply.

| Tool | Arguments | Emits |
|---|---|---|
| `list_suppliers` | none | the reply: EIK, name, article count |
| `set_supplier` | `eik` (9 or 13 digits), `name` (1 to 48 bytes) | `supply.supplier_set`; a fifth supplier is refused |
| `list_articles` | `supplier`, `offset` | the reply: code, name, pack, stock item, latest price; cut near 24,576 bytes with the next offset |
| `set_article` | `supplier`, `code` (1 to 24 bytes), `name`, `unit` (ml or piece), `pack` (above 0, at most 100,000, three decimals), `stock` (a POS id, or an id of its own from 1,000,000,000 for what the POS does not have; optional) | `supply.article_set`; a 513th article is refused |
| `submit_prices` | `supplier`, `effective` (YYYY-MM-DD, 2000 to 2099), `rows` (1 to 64 of `code`, `net_price` EUR with two decimals up to 1,000,000, `vat_percent` 0 to 100 with one decimal) | `supply.prices_set` with the rows whose code is an article; the others are named in the reply; none known is refused |
| `get_prices` | `supplier`, `code` or `offset` | the reply: one article's kept prices, or each priced article's latest |

A row's problem is named by its place (`rows[3].net_price: ...`). Unknown arguments are named, also inside a row.

Scratch: 235,520 bytes (`supply_ask_scratch`): the argument arena, the refusal text and the 64 parsed rows.

Tests: `supply_ask_read_test`, `supply_ask_write_test` (through the bench `tests/supply_ask_bench.c`, which presets
`supply.book` and folds the outputs back), `supply_ask_fuzz` (random calls: one reply each, a refusal alone, every fact valid
for its entry and folded).
