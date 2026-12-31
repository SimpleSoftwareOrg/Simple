# trade.mix catalog

The catalog of the `mix` subsystem of `trade` (system 5, slot 1; feature plan R-5, F512). Scope 1, kinds from 4,096.

| Index | Entry | Border | Use |
|---|---|---|---|
| 0 | `mix.put_receipt_lines` | external | the lines of one iCash receipt, emitted by Outside's `icash.parse_lines` (F513) from a stored `get-operation` answer read with `icash_lines` |
| 1 to 5 | `clock.tick`, `call.asked`, `call.reply`, `declare.row`, `clock.wake` | external | the libraries' entries |
| 6 | `mix.night_sold` | external | one night's sales per product, emitted by `mix.sold` (F513); `recipes` folds it (F522) |
| 7 | `mix.backfill_wanted` | external | a request to read past nights' receipt lines again, emitted by `mix.backfill` (F515) and routed to Outside, where `icash.sync` folds it |
| 8 | `mix.entries_set` | internal | the explicit list of entry products, emitted and folded by `mix.attend` (F516) |
| 9 | `mix.scheme_set` | internal | the visitors per entry ticket of one series or one night, emitted and folded by `mix.scheme` (F522) |
| 10 | `mix.free_set` | internal | free entrances entered by hand for one night, emitted by `mix.attend` and folded by `mix.free` |

## `mix.put_receipt_lines`

Fixed part, 32 bytes (`mix_put_receipt_lines`):

| Field | Type | Range |
|---|---|---|
| `receipt` | u32 | 1..4,294,967,295, the iCash operation id |
| `night` | i32 | 10,957..47,481 (Money's night range: 2000-01-01..2099-12-31) |
| `complete_utc` | i64 | any (0 when the answer had none) |
| `total_cents` | i32 | ±1,000,000,000, the receipt total after receipt-wide discounts (`OperationPrice`) |
| `cash_register` | u8 | 1 door, 2 bar, 3 other (Money's register classes) |
| `status` | u8 | 1 normal, 2 deleted, 3 open, 4 temp, 5 other |
| `kind` | u8 | 1 sale, 2 refund, 3 other |
| `flags` | u8 | bit 0 the total is known, bit 1 the answer had more lines than its parts carry |
| `part`, `parts` | u8 | 0..15 and 1..16 |
| `line_count` | u8 | 0..64, the tail count |
| `reserved` | u8[5] | zero |

Tail: `line_count` records of 36 bytes (`mix_receipt_line`): `inventory` char[20] (NUL-padded), `quantity_milli` i32
±1,000,000, `unit_cents` i32 ±100,000,000, `line_cents` i32 ±1,000,000,000, `line_status` u8 1..5, `line_flags` u8 0..1 (bit 0: a tip line, by the venue's tip inventory numbers), `reserved` u8[2].
The bounds are `icash_lines`'s.

## `mix.night_sold`

Fixed part, 8 bytes (`mix_night_sold`): `night` i32 10,957..47,481, `count` u16 0..256 (the tail count), `final` u8 0..1,
`reserved` u8. Tail: `count` records of 16 bytes (`mix_sold_product`): `pos_id` u32 1..4,294,967,295, `quantity_milli` i32,
`cents` i64. The plan's order of the fixed fields (`final` before `count`) is changed so that `count` is aligned.

## `mix.backfill_wanted`

Fixed, 8 bytes (`mix_backfill_wanted`): `from_night` and `to_night`, i32 10,957..47,481 each (Money's nights). The sender
keeps `to_night - from_night` below `MIX_BACKFILL_NIGHTS_MAX` (92); Outside refuses a wider or reversed window.

## `mix.entries_set`

Fixed, 36 bytes (`mix_entries_set`): `pos_ids` u32[8] (point-of-sale product numbers, the first `count` used), `count` u8
0..8 (`MIX_ENTRIES_MAX`), `reserved` u8[3]. The list adds to the products of the category `Вход`; a `count` of 0 leaves the category alone. The catalog bounds only `count`;
`mix.attend` leaves out a list with a zero or repeated number in its first `count` places.

## `mix.scheme_set`

Fixed part, 32 bytes (`mix_scheme_set`): `series` u8[16] (a calendar series id; all zero for a night), `night` i32 0..47,481
(0 for a series), `from_night` i32 0..47,481 (the first night a series scheme holds; 0 from the start), `count` u8 0..8 (the
tail count), `reserved` u8[7]. Tail: `count` records of 44 bytes (`mix_scheme_row`): `who` char[32] (NUL-padded), `pos_id` u32
(0 for any product), `price_cents` i32 -1..100,000 (-1 for any price), `visitors` u8 1..10, `reserved` u8[3]. It replaces the
scheme with the same series, night and first night; a `count` of 0 ends it.

## `mix.free_set`

Fixed part, 8 bytes (`mix_free_set`): `night` i32 10,957..47,481 (Money's night range), `people` u16 0..2,000
(`MIX_FREE_PEOPLE_MAX`; 0 takes the entry back), `reason_bytes` u8 0..200 (`MIX_FREE_REASON_MAX`, `EV_TAIL_PART`),
`reserved` u8 zero. Tail (`EV_TAIL_TEXT`): `reason_bytes` bytes of optional printable UTF-8 note.

## Rulings (lead, 2026-12-14)

Departures from the feature plan, accepted by the lead:
- `mix.put_receipt_lines` is an entry of `trade.mix`, not of a `trade.foreign` catalog. A catalog with no entry is refused by
  `evcat`, and the receiving system owns its inputs, as with `money.sales_put_receipt`. Outside's foreign catalog lists it in F513.
- A line record is 36 bytes (the fields the plan lists), not 40.
- The register field is `cash_register` (`register` is a C keyword).
- The head carries `total_cents` and the flag "total known": a receipt-wide discount makes the sum of the lines differ from the total.
- Line totals are bounded at ±1,000,000,000 cents, as in `icash_lines`, so that no bound overflows `int32_t`.

The lock is produced by `python3 -I -B tools/evlock.py write systems/trade/mix/catalog`.

## Tools (`mix_table`)

| Tool | Answered by |
|---|---|
| 0 `get_sales_status` | `mix.status` |
| 1 `list_sales_receipts`, 2 `list_sales_products`, 3 `list_sales_categories`, 4 `list_sales_hours` | `mix.views` (F514) |
| 5 `backfill_sales_lines` | `mix.backfill` (F515) |
| 6 `list_sales_attendance`, 7 `list_sales_nights`, 8 `set_sales_entries` | `mix.attend` (F516) |
| 9 `set_sales_scheme`, 10 `list_sales_schemes` | `mix.scheme` (F522) |
| 11 `set_free_entrances` | `mix.attend` |

Front's `sales` family runs each with one action (`status`, `receipts`, `products`, `categories`, `hours`,
`backfill`, `attendance`, `nights`, `set_entries`, `set_scheme`, `schemes`, `set_free`).

## Files

| File | Content |
|---|---|
| `mix_catalog.h`, `mix_catalog.c` | the payloads, kinds, limits and the catalog |
| `mix.lock` | the lock |
| `tests/mix_lock_test.c` | the layout and the lock through `lib/rt/evcat` |
| `tests/mix_entries_test.c` | name, scope, kind, sizes, 0 and 64 lines and one too many, every bound at its limit and one past |
