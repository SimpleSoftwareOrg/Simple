# mix.sales

The fold module of Trade's `mix` subsystem (feature plan R-5, F513). It keeps the receipts with their lines, the menu that names
them and a sum per night, in one selector, `mix.book`. It has no handlers and emits nothing.

## Inputs

| Kind | From | Fold |
|---|---|---|
| `mix.put_receipt_lines` | Outside's `icash.parse_lines` | takes the receipt's row (or the oldest one of the ring), takes back its earlier lines, writes the head and the lines |
| `money.sales_receipt_set` | Money | the payment split, tip and Money's status on the same row; night, time, register and kind only while the row has no lines. The newest origin time wins and a tie goes to the later delivery, because the route carries the `backfill` flag: payments from before it was listed arrive once, after newer ones |
| `pos.put_item` | Outside's iCash pulls | inventory number to item slot, `pos_id`, price, first four groups |
| `pos.put_item_name` | the same | the item's name, by `pos_id` |
| `pos.put_category_name` | the same | the category's name, by group |

## `mix.book`

| Part | Size | Content |
|---|---|---|
| `items` | 512 × 100 B | inventory number, name, `pos_id`, price, its first four groups (a line counts under the first); a line with an unknown inventory number adds an item without `pos_id` |
| `categories` | 64 × 60 B | group and name; every name and inventory number is cut on a whole letter (`trade_text_keep`) |
| `rows` | ring of 65,536 × 56 B | one receipt: night, time, local hour, when Money said its payment, register, status, kind, total, cash, card, other, tip, Money's status, its line range |
| `index` | 131,072 × 4 B | receipt number to row, open addressing; an evicted row leaves with backward-shift deletion |
| `lines` | ring of 131,072 × 20 B | item slot, quantity, unit price, line total, hour, tip flag, category slot at fold time |
| `nights` | ring of 1,024 × 1,064 B | receipts, unknown lines, door comps, tips, and quantity and cents per category plus the uncategorised |

The whole state is 7,960,360 bytes. A duplicate receipt replaces the earlier one: its lines and its count leave the night first,
unless those lines have already left the ring (`unsubtracted` counts that). A receipt evicted from `rows` keeps its night sums
(`evicted` counts it). A receipt may come in parts of
64 lines: part 0 replaces what was kept, a later part adds its lines when it follows directly on the kept ones, up to 255 lines. A
part out of place is dropped and marks its receipt (`MIX_ROW_MORE`, lines are missing). Dropped parts, a short tail and receipt 0
count in `parts_dropped`. Whether the lines of a refund are turned round is decided on part 0 (`MIX_ROW_TURNED`). The hour is local
(`eutime_offset_s` with base 7200).

A line the point of sale deleted is kept, marked (`MIX_KEPT_VOID`), and counts nowhere (`mix_sales_line_counts`).
`mix_sales_amounts_of` gives a receipt's amounts: its lines, the tips among them, its total (the lines when the total is not
known), and the gap between lines and total as a whole-receipt discount or, the other way, an amount above the lines. A refund always
takes away, however the till wrote it: at the fold, in this order, a line with a unit
price below 0 and a quantity above 0 turns price and quantity; then the lines are turned round (quantity and amount) when the
amounts counted add to more than 0, or to 0 with quantities above 0 (free entries given back); a total above 0 turns by itself, and
after that a line of 0 cents whose quantity is still above 0 turns by itself, so a refund takes back its discount. It gives nothing when a line has left the ring.

Deviations from the plan, for the lead to rule on: one selector instead of `mix.menu`, `mix.receipts`, `mix.lines` and `mix.nights`,
because a fold sees only its own selector and lines need the menu's slot and the row's night; rows are 56 B and lines 20 B (the
register, the category slot and Money's half needed room). `mix.night_sold` and its debounce come in the next step of F513.

| File | Pins |
|---|---|
| `tests/mix_sales_fold_test.c` | one receipt end to end, a duplicate counted once, tips and door comps, Money before and after the lines, the menu and categories, dropped parts |
| `tests/mix_sales_amounts_test.c` | equal, lower and higher totals, a refund with a discount, a deleted line, no total, lines out of the ring |
| `tests/mix_sales_ring_test.c` | 70,536 receipts through the 65,536 rows with the index whole, the line ring and the take-back it can no longer do, a night 1,024 later, 512 items and 64 categories, the limits and state size by value |
