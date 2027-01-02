# money.money catalog

The subsystem catalog of the `money` subsystem of the `money` system (scope 1, kinds from 4096). Contract: `plan/wave5/port.md` section 4.1
(the catalog part), 4.5, D8, D9, D10, D12, D13, D22, D33, D34, D35, D50, ruling 4.10 (no "when" fields), T1 and AT1, and the T640a row of
section 11.4. It declares the entries of the old `sales`, `forecast` and `ledger` event modules and the tool rows of the old `money` and `cash`
toolsets. The shared modules `money_sales_shared` and `money_ledger_shared` (T642a), `forecast` (T643b) and the asks of the subsystem are built on it.

The subsystem has three old event modules, so each family is the first word of the entry (D34): `sales.night_figures` is
`money.sales_night_figures`, `ledger.entry_added` is `money.ledger_entry_added`. Entries 0 to 22 are own; 23 to 26 are the library entries of
`clock`, `call` (`call.asked`, `call.reply`) and `declare` (`declare.row`), listed once, in that library order.

| Index | Kind | Entry | Fixed part | Tail (most) | Border |
|---|---|---|---|---|---|
| 0 | `MONEY_SALES_PUT_RECEIPT` 4096 | `money.sales_put_receipt` | 40 (`money_sales_receipt`) | none | external (mirror input, D22) |
| 1 | `MONEY_SALES_PUT_TAKEN_UP_TO` | `money.sales_put_taken_up_to` | 8 (`money_sales_mark`) | none | external (mirror input) |
| 2 | `MONEY_SALES_RECEIPT_SET` | `money.sales_receipt_set` | 40 (`money_sales_receipt`) | none | external |
| 3 | `MONEY_SALES_NIGHT_TOTALS_SET` | `money.sales_night_totals_set` | 24 (`money_sales_night_totals`) | none | external |
| 4 | `MONEY_SALES_NIGHT_TOTALS_DROPPED` | `money.sales_night_totals_dropped` | 24 (same) | none | external |
| 5 | `MONEY_SALES_TAKEN_UP_TO` | `money.sales_taken_up_to` | 8 (`money_sales_mark`) | none | external |
| 6 | `MONEY_SALES_REJECTED` | `money.sales_rejected` | 16 (`money_sales_rejected`) | none | external |
| 7 | `MONEY_SALES_NIGHT_FIGURES` | `money.sales_night_figures` | 8 (`money_sales_night_figures`) | 48 hour records of 8 | external |
| 8 | `MONEY_FORECAST_PUT` 4104 | `money.forecast_put` | 80 (`money_forecast_put`, call prefix) | none | internal |
| 9 | `MONEY_FORECAST_SET` | `money.forecast_set` | 48 (`money_forecast_set`) | none | internal |
| 10 | `MONEY_FORECAST_CLEARED` | `money.forecast_cleared` | 8 | none | internal |
| 11 | `MONEY_FORECAST_REJECTED` | `money.forecast_rejected` | 8 | none | internal |
| 12 | `MONEY_LEDGER_ADD` 4108 | `money.ledger_add` | 56 (`money_ledger_add`, call prefix) | counterparty 32 then note 768 | internal |
| 13 | `MONEY_LEDGER_VOID` | `money.ledger_void` | 40 (call prefix) | reason, 52 | internal |
| 14 | `MONEY_LEDGER_COUNT` | `money.ledger_count` | 72 (call prefix) | note, 768 | internal |
| 15 | `MONEY_LEDGER_ENTRY_ADDED` | `money.ledger_entry_added` | 40 | counterparty 32 then note 768 | external |
| 16 | `MONEY_LEDGER_ENTRY_VOIDED` | `money.ledger_entry_voided` | 16 | reason, 52 | external |
| 17 | `MONEY_LEDGER_COUNT_RECORDED` | `money.ledger_count_recorded` | 64 | note, 768 | external |
| 18 | `MONEY_LEDGER_REJECTED` | `money.ledger_rejected` | 16 | none | external |
| 19 | `MONEY_ANSWERED_MONEY` 4115 | `money.answered_money` | 72 (call prefix) | answer text, 4,096 | internal |
| 20 | `MONEY_ANSWERED_CASH_BOOKS` | `money.answered_cash_books` | 56 (call prefix) | answer text, 4,096 | internal |
| 21 | `MONEY_ANSWERED_CASH_WRITE` | `money.answered_cash_write` | 56 (call prefix) | answer text, 4,096 | internal |
| 22 | `MONEY_IMPORTED_CALL` | `money.imported_call` | 8 | none | internal, recorded only |
| 23 to 26 | 4119 to 4122 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | library | external |
| 27 | `MONEY_CLOCK_WAKE` 4123 | `clock.wake` | library | none | external |
| 28 | `MONEY_SALES_PUT_NIGHT_INCOME` 4124 | `money.sales_put_night_income` | 56 (`money_sales_night_income`, call prefix) | none | internal |
| 29 | `MONEY_SALES_NIGHT_VISITORS_SET` 4125 | `money.sales_night_visitors_set` | 8 (`money_sales_night_visitors`) | none | external |
| 30 | `MONEY_ANSWERED_INCOME` 4126 | `money.answered_income` | 64 (`money_answered_income`, call prefix) | none | internal |
| 31 | `MONEY_OWNERS_SET` 4127 | `money.owners_set` | 8 (`money_owners_set`) | up to 4 addresses, 256 | external (program start) |
| 32 | `MONEY_COSTS_LINE_ADDED` 4128 | `money.costs_line_added` | 16 (`money_costs_line_added`) | name, 48 | external |
| 33 | `MONEY_COSTS_LINE_RENAMED` 4129 | `money.costs_line_renamed` | 16 (`money_costs_line_renamed`) | name, 48 | external |
| 34 | `MONEY_COSTS_POSITION_SET` 4130 | `money.costs_position_set` | 20 (`money_costs_position_set`) | none | external |
| 35 | `MONEY_COSTS_RATE_SET` 4131 | `money.costs_rate_set` | 104 (`money_costs_rate_set`) | reason, 200 | external |
| 36 | `MONEY_COSTS_USUAL_SET` 4132 | `money.costs_usual_set` | 48 (`money_costs_usual_set`) | none | external |
| 37 | `MONEY_COSTS_INCOME_VAT_SET` 4133 | `money.costs_income_vat_set` | 24 (`money_costs_income_vat_set`) | none | external |
| 38 | `MONEY_COSTS_PERSON_SET` 4134 | `money.costs_person_set` | 28 (`money_costs_person_set`) | none | external |
| 39 | `MONEY_COSTS_ENTRY_SET` 4135 | `money.costs_entry_set` | 56 (`money_costs_entry_set`) | reason, 200 | external |
| 40 | `MONEY_COSTS_DAY_SET` 4136 | `money.costs_day_set` | 16 (`money_costs_day_set`) | none | external |

Entries 32 to 40 are the facts of the costs (`money_costs.h`), folded by `money.costs`.
`how` 2 is decided for each event, every other `how` for each night (5: for each month); `event` is set only for `how` 2.
An entry is what an owner says a line cost. Its `fact` is counted among the entries only, not with the other facts; `replaces`
names a living entry, one place (line, night or event, part) has at most one, and `number` is in quarters for every `how`.

Layouts are the old payloads of the `sales`, `forecast` and `ledger` modules in the order of their fields. Ruling 4.10 removed the "when"
fields that the head time now gives: the forecast's `made_utc`, the ledger's `recorded_utc`, `voided_utc` and `counted_utc`. The old
NUL-padded counterparty, note and reason are text tails whose lengths are `part` fields (D10, one request per write: D9). A fact whose text
the conversion had to cut carries `text_missing` 1 and a note length of 0 (D12).

## Choices

- Requests. The three write tools of `cash` send `money.ledger_add`, `money.ledger_void` and `money.ledger_count`; `set_night_forecast`
  sends `money.forecast_put`; each carries the call prefix with `call.ticket.tool` the index of the tool in `money_table`. A request has no id,
  person or time of its own: the handler takes them from the prefix and the head. `book_till_cash` sends `money.ledger_add` (till both and the note
  the old tool composed); its pre-checks are ask outcomes (`MONEY_WRITE_NOT_BOOKED` with a `MONEY_TILL_*` reason).
  The read tools send no typed request: the asks emit their `answered` straight (D8), one kind per view (D35).
- The import-only commands of the old modules (`sales.put_night_totals`, `forecast.drop`, `ledger.put_imported_entry`,
  `ledger.put_imported_count`) have no request entry: their only sender was `clubd import`, which the port drops. The facts they stored keep
  their entries (night totals, forecast cleared, entries and counts with an `import_key`), so the conversion can write them, and the
  `rejected` facts keep the old command numbers (sales 1..3, forecast 1..2, ledger 1..6).
- `money.sales_night_figures` is new (port.md 2.2 row 1): one record per night, published in the step that changes the night, holding what
  Venue reads: `final`, the `source` of the figures (none, receipts, totals) and 48 hour records, the 24 door hours then the 24 bar hours,
  each the old `sales_hour_t` (`receipts`, `cents`). The fixed part is capped at 256 bytes, so the hours are a records tail whose count
  field `hours` is always 48 (`night_figures_layout`).
- Forecast facts are internal (only the subsystem reads them); sales and ledger facts are external (the shared modules fold them and the
  copies of Venue receive them).
- `money.answered_cash_write` has one tail (the answer text), so the "difference before" of a changed count is not a field: the view
  derives it from the state after and the amount and position of the correction entry.

## The income of a night by hand

`set_night_income` came after the port, so its three entries stand after `clock.wake` and move nothing. The request carries bar, door and
visitors (0: not given). Bar and door are stored as `money.sales_night_totals_set`, the fact that stands for the totals of a night without
receipts and that every reader knows; its command number in `money.sales_rejected` is again 2. The reserved word of that fact keeps its
meaning (always 0): the visitors are a fact of their own. `money.answered_income` carries the figures the call replaced, for which
`money.answered_money` has no room; the arguments that `ask_money` refuses are answered with `money.answered_money` as for its other tools.

## Ranges (D33)

- A mirror input (entries 0, 1) and a request (8, 12, 13, 14, 28) bound only the call prefix and the text lengths. Every other value is what the
  old handler accepted or answered with a `rejected` of reason `BAD_FIELD` (calendar precedent): a range would turn the rejection into a
  refused step of the sender.
- A fact is what the reactor had accepted: nights 10,957..47,481 (2000-01-01 to 2099-12-31), receipt amounts 0..10,000,000 cents, night
  totals and forecast amounts 0..100,000,000, ledger amounts 0..2,000,000, counts 0..10,000,000, pieces 0..9,999, entry ids 1..6,144,
  count ids 1..512, void numbers 1..512, the enumerations and flags of the old header, `taken_up_to` 1..4,102,480,799 (the second before
  the night after the last one starts), `text_missing` 0..1, visitors 1..100,000. Ids, persons, import keys and times have no range. A fold or handler still
  checks every value in code (T1): a stored record is checked for layout only.
- An `answered` bounds the call prefix as every other one (`call.ticket.tool` 0..159, `caller` 1..3, `address.system` 1..16, `address.slot`
  1..5, `args_bytes` 0..65,472), the text 0..4,096 and the fields its own ask writes: `answered_money` the nights 0..47,481, the list `offset`
  0..62, `outcome` 1..6, `replaced` 0..1; `answered_cash_books` the nights 0..47,481, `offset` 0..6,656, `outcome` 1..3, `kind` 0..6, `category`
  0..10, `direction` 0..2, `night_given` 0..1; `answered_cash_write` only `outcome` 1..5; `answered_income` `outcome` 2..4
  and `before_source` 0..2. Echoed request values (a night as given, a reason, an
  entry id) have no range.

## Tool rows

`money_table` (`declare_table`, tool rows only) holds the three tools of the old `money` toolset, then the eight of `cash`, in toolset order,
byte for byte (`MONEY_TOOLS_OF_MONEY` 3, `MONEY_CASH_TOOLS_END` 11), then `set_night_income` (11), which has no golden row
(`MONEY_TOOLS` 12). They are the `initial` content of the subsystem's `declare.rows`.
`tool_rows_equal_golden` compares them with `tools/e2e/golden/rows/money.txt` and `cash.txt`.

## `clock.wake`

`clock.wake` (`MONEY_CLOCK_WAKE` 4123, index 27) was appended after what was the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `money.lock` changed and the lock was
produced again with `tools/evlock.sh write`. `tests/money_wake_test.c` checks both against
`tests/money_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `money_income.h` | the payload structs of the income by hand with their size and offset assertions, included by `money_catalog.h` |
| `money_catalog.h` | kinds, constants, the payload structs with their size and offset assertions, the declarations |
| `money_sales_entries.c` | rows and entries 0 to 7 |
| `money_forecast_entries.c` | rows and entries 8 to 11 |
| `money_income_entries.c` | rows and entries 28 to 30 |
| `money_ledger_requests.c` | rows and entries 12 to 14 and 22 |
| `money_ledger_facts.c` | rows and entries 15 to 18 |
| `money_answered_entries.c` | rows and entries 19 to 21 |
| `money_catalog.c` | the entry list, the three listed libraries and the catalog |
| `money_table.c` | the twelve tool rows (`money_rows`, exported, count `MONEY_TOOLS`, ruling AT1) and `money_table` |
| `money.lock` | produced by `bash tools/evlock.sh write systems/money/money/catalog` |
| `tests/money_lock_test.c` | the lock matches, the layout check |
| `tests/money_catalog_test.c` | name, scope, kinds, libraries, borders, the lock's lines, ranges and head |
| `tests/money_sales_test.c`, `money_figures_test.c` | the sales entries; `night_figures_layout` |
| `tests/money_forecast_test.c` | the forecast entries |
| `tests/money_ledger_test.c`, `money_ledger_facts_test.c` | the ledger requests and facts |
| `tests/money_answered_test.c` | the four `answered` entries and their call prefix |
| `tests/money_table_test.c` | `tool_rows_equal_golden`, `declare_table_check` |
| `tests/money_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 26 own entries against a model in standard C |

A VAT in a cost fact is in hundredths of a percent on the sum without VAT: 2000 is 20 %, and the sum without VAT is the sum
x 10,000 / (10,000 + vat). A VAT that is not known is asked for and never written as 0.
