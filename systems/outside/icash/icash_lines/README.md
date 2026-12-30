# outside.icash lines

A pure library that reads one iCash `get-operation` answer and gives the receipt's lines: inventory number, quantity,
unit price, line total and line status, plus the receipt's id, till, complete time, status, kind and total (F511,
feature plan R-5). It holds no writable data, does no I/O, allocates nothing and calls no module. It reads the body
with `lib/fmt/jpull` (depth 16, 64-byte token room, longer tokens skipped), so its stack use stays under the gate's
512-byte frame limit.

`icash_parse_receipts` is not changed: it keeps only the tip lines and stays as it is (parity pins and fuzz baseline).
This library is linked by the `icash.parse_lines` module (F513), not by clubd yet.

## API

| Function | Result |
|---|---|
| `icash_lines_parse(body, bytes, receipt)` | `ICASH_LINES_OK` 0 and `*receipt` filled; else `BAD_ANSWER` 1, `REFUSED` 2 or `ARG` 3, and `*receipt` all zero |
| `icash_lines_count(receipt)` | the lines held: `count` capped at 128; 0 for NULL |

`ARG`: `receipt` NULL (nothing written), `body` NULL with `bytes > 0`, or `bytes > 65,536`. `REFUSED`: the answer is
a JSON object whose `status` is `0` or `"0"`, whatever its `data` (the iCash error form, `Wrong value for OperationID`
among them). `BAD_ANSWER`: everything else that is not exactly the form below.

## What is read

The answer is one JSON object with `status` 1 (number or string) and `data` an object; other members (`nonce`,
`error_message`) are skipped, `status` or `data` twice is bad, nothing may follow the object. In `data`:

| Member | Rule | Field |
|---|---|---|
| `OperationID` | required; digits, 1..4,294,967,295, number or string | `operation` |
| `OperationStatus` | required string: `NORMAL` 1, `DELETED` 2, `POS_OPEN` 3, `TEMP` 4, any other text 5 | `status` |
| `OperationType` | required string: `Sell` 1, `ReturnClient` 2, any other text 3 | `kind` |
| `OperationCompleteDate` | optional; `YYYY-MM-DD HH:MM:SS` venue local time (base offset 7,200 s, EU summer time) to UTC; `null` or `0000-00-00 00:00:00` gives 0 | `complete_utc` |
| `OperationCashRegisterID` | optional; digits or `null` (0) | `cash_register` |
| `OperationPrice` | optional; a decimal in cents, at most ±1,000,000,000; `null` leaves `total_known` false | `total_cents`, `total_known` |
| `OperationSaleItems` | optional; `null`, absent or `[]` gives 0 lines; else an array of line objects | `count`, `more`, `lines` |

Each line object must hold each of these once (other members are skipped):

| Member | Rule | Field |
|---|---|---|
| `OperationSaleItemStatus` | string, mapped as `OperationStatus` | `status` |
| `SaleItemInventoryID` | string of 1..19 bytes, no byte below 0x20; kept NUL-padded in 20 bytes | `inventory` |
| `OperationSaleItemPMUQuantity` | decimal, rounded half away from zero to milli, at most ±1,000,000 | `quantity_milli` |
| `OperationSaleItemPrice` | decimal, rounded half away from zero to cents, at most ±100,000,000 | `unit_cents` |

`line_cents` is `quantity × price` of the two decimals as written (not of the rounded values), rounded half away from
zero to cents, at most ±1,000,000,000. The product is exact: the price is split into whole units and millionths so every
step fits in 64 bits (`icash_lines_product_cents`). A decimal is `-?[0-9]{1,12}(\.[0-9]{1,6})?`, as a JSON string or
number: no `+`, no exponent, no comma, no blanks, at most 6 places (iCash writes quantities with 5 and prices with 6).

A value the parser reads (a word, a number, a time, an inventory number) longer than the 64-byte token room is out of form:
a status or type text over 64 bytes is `BAD_ANSWER`, not "other". Members the parser does not read may be of any length.

Every line is checked, also past the 128th. `count` is the number of lines in the answer, `lines` holds the first 128 and
`more` says there were more. A missing, repeated or out-of-form member of the receipt or of any line makes the whole
answer `BAD_ANSWER`.

`line_status` 2 (`DELETED`) lines are kept as lines: the reader decides what a deleted line counts for. The receipt
total (`OperationPrice`) is kept because a receipt-wide discount (`OperationTotalDiscount`) is not spread over the
lines by iCash: line totals then sum to more than the receipt.

## Files

| File | Content |
|---|---|
| `icash_lines.h` | the result types, limits and the two functions |
| `src/icash_lines_part.h` | the reader, the run and the internal functions |
| `src/icash_lines_read.c` | the jpull reader: next, skip, keys, scalar values |
| `src/icash_lines_number.c`, `_time.c` | decimals, rounding, the exact line product, words; the local time |
| `src/icash_lines_parse.c`, `_receipt.c`, `_items.c` | the answer, the receipt members, the lines |
| `tests/icash_lines_doc.c` | the document kit: answers shaped like stored iCash answers, every value invented |
| `tests/icash_lines_answer_test.c`, `_values_test.c` | golden answers; values, rounding and every limit at ±1 |
| `tests/icash_lines_fuzz*.c` | the fuzz target |

## Fuzz

`icash_lines_fuzz` has two modes, picked by bit 0 of the first byte. Raw: the rest is the body; the target checks the
result's shape (a non-OK result leaves all zero; held lines within every limit, unused slots zero, inventory
NUL-padded) and that two parses agree byte for byte. Generated: the rest drives a generator of answers with up to 70
lines whose quantities and prices sit near every limit, with up to 7 places, quoted or bare, and flaws (exponent,
comma, a missing price, a repeated status, an inventory of 0..21 bytes); a slow model (decimal digit arrays, schoolbook
multiplication) gives the expected result and receipt, which must match byte for byte.

Run: `setarch -R <icash_lines_fuzz__bin> -seed=1 -runs=200000 -reload=0 -artifact_prefix=<scratch>/` (passes; a planted
rounding fault in `icash_lines_product_cents`, `>` for `>=`, is found by the same run).
