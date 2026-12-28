# money.pos view_products

The view module of Money's six product tools (`plan/wave5/port.md` 4.1, 4.5 and the T644d row of 11.4; `plan/wave5/host.md` 5.2, 11.4;
rulings D29, D35, D43, T1, T3): it turns the one closing record `pos.answered_products` of `pos_ask` (T644c) and `changes` (T644b)
into the bytes a client gets, as one `call.reply` of rows (`lib/view/rows`), with every text of the product tools of the old module
`systems/club/pos/postool` (`list_products`, `add_product`, `update_product`, `remove_product`, `restore_product`,
`get_product_change`). The category tools (`list_categories`, `add_category`, `update_category`, `remove_category`) close on
`pos.answered_categories` and are the view of T644e (`view_categories`).

| Part | Content |
|---|---|
| module name | `pos.view_products`; descriptor `view_products_module` (`src/view_products_glue.c`) |
| handles | `pos.answered_products` (`POS_ANSWERED_PRODUCTS`, with its tail: the argument error text, the internal-failure text, or the search of `list_products`) |
| emits | `call.reply` (`POS_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `pos.menu` (`items_menu`, 117,296 bytes), through the selectors of `items` |
| state, selector | none; the module is pure |
| scratch | `view_products_scratch`, 2,048 bytes: the keys of a product list (512) or the ids of the changes (256) |

The tool is `call.ticket.tool` (`POS_TOOL_*`): 0 `list_products`, 2 `add_product`, 3 `update_product`, 4 `remove_product`,
5 `restore_product`, 6 `get_product_change`.

## What the answer carries

| Field | Meaning for this view |
|---|---|
| `outcome` | `READ` for tools 0 and 6; `CHANGED`, `REFUSED` for tool 2; `CHANGED`, `UNCHANGED`, `REFUSED` for tools 3 and 5; also `DROPPED` for tool 4; `BAD_ARGUMENTS` and `BROKEN` for any product tool |
| tail | `BAD_ARGUMENTS` and `BROKEN`: the text, written as it is. `list_products` with `READ`: the trimmed `search` (the old tool did not print it). Every other answer: no tail |
| `key` | `get_product_change`: the product asked about (0 lists every change); `CHANGED` and `UNCHANGED`: the product whose line follows; `REFUSED` with `NOT_ON_POS`: the product |
| `group` | `list_products`: the category filter (0 none); `REFUSED` with `NO_DEFAULTS` and `CATEGORY_GONE`: the category as asked |
| `other` | `REFUSED` with `DUPLICATE_NAME`: the clashing product |
| `tax_group`, `unit` | `REFUSED` with `UNKNOWN_TAX_GROUP` and `UNKNOWN_UNIT`: the value asked |
| `offset` | the first line of a list or of the change list |
| `include_retired` | `list_products`: not 0 lists retired, deleted and gone products too |
| `reason` | `REFUSED`: the old code of the rejection (`POS_REJECT_*`) |

Everything else is read from `pos.menu` when the answer is handled: names, prices, categories, sale and sync words, the
change waiting, the failed reason, the counts of the waiting and failed changes of products and categories.

## Texts

Every text of `postool` is written as it was, without a closing line feed (the old tool wrote none):

| Answer | Text |
|---|---|
| `list_products` | `<n> product.` or `<n> products.`, ` The POS menu has not been read yet.` when none is listed and no menu was read, then one line per product: `<id> \| <name> \| <price> EUR \| <categories> \| <sale> \| <sync>[ \| name shortened]`; the id is the POS id or `new-<key>`; a cut list ends with `<m> more not shown; offset <k> shows the next ones, or narrow the list with category or search.` |
| `CHANGED` | `Requested; not yet on the POS.` and the product line |
| `UNCHANGED` | `Unchanged; the product already reads so.` and the product line |
| `DROPPED` | `Removed; the POS had refused to add it, so it never reached the POS.` |
| `REFUSED` | `Refused: ` and the text of the reason: the catalog full, the changes full, the name, price, product or category the POS did not take, a tax group or unit nobody uses, no defaults, a duplicate (with the other product's line), a product not on the POS, a category gone; any other reason is `the catalog did not accept the request (reason <n>).` (`is_error`) |
| `get_product_change` with a product | `<id>: no change waiting[; the last change made here is on the POS \| ; the POS changed it itself since].` or `<id>: change waiting.` / `: change waiting: iCash didn't answer; checking whether the item is there before sending it again.` / `: last change failed: <reason>` / `: change waiting until category <c> is on the POS.` / `: change waiting; category <c> was not added to the POS: <reason>`, then `Requested: <what>.` and the product line |
| `get_product_change` without | `<n> change(s): <w> waiting, <f> failed.` or the two `0 changes: ...` lines, `Category changes: <w> waiting, <f> failed; list_categories shows them.` when a category change is waiting or failed, then one line per change: `<id> \| waiting \| <what>` or `<id> \| failed: <reason> \| <what>`; a cut list ends with `<m> more not shown; offset <k> shows the next ones.` |
| `BAD_ARGUMENTS`, `BROKEN` | the tail (`is_error`) |
| anything else | `the catalog is not available` (`is_error`) |

"Anything else" is what the old tool never met and the chain cannot give, but a stored record can (ruling T3: a reply is still given
so the call ends): a text length unlike the tail, a tool that is not a product tool, an outcome the tool cannot give (`READ` with a
write tool, `UNCHANGED` for `add_product`, `DROPPED` for any tool but `remove_product`, an outcome of 0 or past `DROPPED`), a
`BAD_ARGUMENTS` or `BROKEN` with no text, a tail where none belongs, a missing `pos.menu` or scratch, and a `get_product_change`
for a product the menu does not hold (the old tool printed nothing; the reply is the broken text so that it says something).
A `CHANGED` or `UNCHANGED` answer for a product the menu lost prints its head line and a line feed, as the old tool did.

User texts (names, categories, failure reasons, inventory numbers) are written with the masked cell, rule `ROWS_MASK_SPACE`
(D43, tag 8 rule 1): each byte below 0x20 and 0x7F is a space, every other byte as it is, as `postool_put_text` wrote them
(`user_texts_are_written_as_postool_wrote_them`: every byte value 1 to 255 in all five places; byte 0 ends a stored name). The
tail of `BAD_ARGUMENTS` and `BROKEN` is written with `rows_text`: the old tool wrote its messages as they were, and the asks echo
no user bytes (`ARGS_ECHO_NONE`).

The budget is the old one: a list stops after a whole line while its text is at most 24,000 bytes, less 128 while lines follow
(`rows_shown`, `rows_restore`), and the cut line says how many remain and the offset to ask for
(`a_line_ending_exactly_at_the_reserve_is_kept`, `a_last_line_ending_exactly_at_the_budget_is_kept` pin both edges).

## Values from state (T1)

Every number of the answer is only printed or compared (keys, groups and the others are looked up through the selectors of
`items`, which bound them and answer false for an unknown value); offsets are compared as unsigned numbers; a stored item group
count above 4 is read as 4; the arrays of the scratch are filled by `items_list` and `items_changes` up to their capacity.

## Old cases

| Old (`systems/club/pos/postool/tests`) | Here |
|---|---|
| `postool_list_test`, products (10 of 13) | `view_products_list_test` (13: the odd-name case is split in two, and the two-decimal price case is added); the three category cases are T644e's |
| `postool_change_test` (10) | `view_products_change_test` (10) |
| `postool_write_test` (12) | `view_products_write_test` (11): the facts and requests of the other case (`an_add_keeps_a_given_tax_group_and_unit`) are `changes`'s |
| `postool_refusal_test` (11) | `view_products_refusal_test` (12): the cases that injected a rejection are answers with the reason; the full-table cases are the texts of the two limits |
| `postool_budget_test` (4) | `view_products_budget_test` (6) |
| `postool_price_test`, `the_new_price_is_shown_with_two_decimals`, `a_negative_price_on_the_pos_is_shown_with_a_sign` | `view_products_list_test` (the other six cases are `pos_ask`'s) |
| `postool_category_test`, the product cases (5) | `view_products_wait_test` (7) |
| new | `view_products_text_test` (the 256 bytes), `view_products_broken_test` (stored answers no tool gives), `view_products_reply_test` (one reply per answer, the descriptor); text 625 of `arguments.md` (`a_product_the_menu_does_not_hold_cannot_be_changed`) |

The arguments (`postool_args_test`, `postool_price_test`), the table and bind cases (`postool_table_test`) and the requests
(`postool_write_test`, the facts) belong to `pos_ask`, the catalog golden rows and `changes`.

## Files

| File | Content |
|---|---|
| `view_products.h` | shapes (including page data shapes 4 to 6), keys, data and change keys, limits, the scratch type, the descriptor, the three tables, `view_products_asked_words` |
| `src/view_products_on.c` | the handler (`rows_fill_asked`), the plan (which fill, data fill, table, error or not), the arguments that must hold |
| `src/view_products_columns.c`, `src/view_products_data.c`, `src/view_products_data_change.c`, `src/view_products_asked.c` | `view_products_list_table`, `view_products_changes_table`, `view_products_one_table`, the page data fills, and `view_products_asked_words` |
| `src/view_products_line.c` | ids, categories, prices, reasons, the product line |
| `src/view_products_requested.c`, `src/view_products_refuse.c` | the `Requested:` text of a change, the refusal texts |
| `src/view_products_list.c`, `src/view_products_change.c` | the budget loop and the closing line, `list_products`, `get_product_change` |
| `src/view_products_write.c` | the heads of the writing tools, the text and the broken reply |
| `src/view_products_glue.h`, `.c` | the glue of `runtime.md` 5.2 |
| `tests/view_products_bench*.c`, `_seed.c`, `.h` | the bench (`items` and this module in the evtest kit; menus built with the old fixture through `put_*` inputs and stored facts), the direct harness |
| `tests/view_products_*_test.c`, `tests/view_products_data_kit.h` | the tests above, plus `view_products_golden_test.c` (text golden snapshot), `view_products_data_test.c` (`list_products` data mode), `view_products_data_change_test.c` (`get_product_change` data mode), and the shared page-data helper header |
| `tests/view_products_model*.c`, `.h`, `tests/view_products_fuzz.c` | the model and the fuzz target (checks both text and page data mode) |

## Data for a page

`list_products` (`POS_TOOL_LIST_PRODUCTS`, outcome `POS_OUTCOME_READ`) answers in data mode (`conn` with bits 63 and 62 set) using `view_products_data_list` and `view_products_list_table` (shape `VIEW_PRODUCTS_SHAPE_PRODUCT = 4`). `get_product_change` (`POS_TOOL_GET_PRODUCT_CHANGE`, outcome `POS_OUTCOME_READ`) answers in data mode using `view_products_data_changes` and `view_products_changes_table` (shape `VIEW_PRODUCTS_SHAPE_CHANGE = 5`) when `key` is 0, and `view_products_data_one` and `view_products_one_table` (shape `VIEW_PRODUCTS_SHAPE_ONE = 6`) when `key` is non-zero. All write tools have no data fill and answer a page with `"not on a page yet"`. Error answers keep no bytes and `is_error = 1`.

| Column | Kind | Label | Rank | Class | Value | Left out when |
|---|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | `17`, or `new-3` when `pos_id` is 0 (uses key) | never |
| `open` | link | Open | 1 | open | `product:` and `id` | never |
| `name` | words | Name | 1 | open | product name, or `(no name)` when empty | never |
| `price` | money | Price | 1 | open | `price_cents` as cents | never |
| `groups` | words | Category | 2 | open | up to 4 names with `, `; `group 7` when unnamed or missing; `group new-1` when local and unnamed or missing; `no category` when none | never |
| `group_id` | identity | Category number | 3 | open | first category id (`5` or `new-1`) | no category |
| `sale` | state | On sale | 1 | open | `on_sale`, `not_on_sale` (retired), `deleted`, `gone` | never |
| `sale_words` | words | On sale | 1 | open | `On sale`, `Not on sale now`, `Deleted at the till`, `Gone from the till` (`words_of` = `sale`, key 11) | never |
| `sync` | state | Till | 2 | open | `in_the_till`, `not_yet` (waiting), `refused` (failed) | `ITEMS_SYNC_NONE` |
| `sync_words` | words | Till | 2 | open | `In the till`, `Not in the till yet`, `Refused by the till` (`words_of` = `sync`, key 12) | `ITEMS_SYNC_NONE` |
| `why` | words | What the till said | 3 | open | failure reason, or `no reason given` when empty | `sync` is not `refused` |

Left out on purpose (no column): inventory number (`inv`), tax group (`tax_group`), unit (`unit`), change number (`change`), item flags (`flags`, including `name shortened`), and the reason of a waiting (held) change.

Rows are written from `answered->offset` through the count; `lib/view/rows` enforces the 40-row page limit and records the remainder as a rest row. An unread menu yields 0 rows with no error. User texts use masked cells (`ROWS_MASK_SPACE`).

### Changes list (`view_products_changes_table`, shape `VIEW_PRODUCTS_SHAPE_CHANGE = 5`)

| Column | Kind | Label | Rank | Class | Value | Left out when |
|---|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | `17`, or `new-3` when `pos_id` is 0 (uses key) | never |
| `open` | link | Open | 1 | open | `product:` and `id` | never |
| `name` | words | Name | 1 | open | current product name, or the change name when missing or empty, or `(no name)` when both are empty | never |
| `kind` | words | What | 1 | open | `new product` (ADD), `take off sale` or `put back on sale` when mask is exactly `POS_FIELD_SALES`, else `change` | never |
| `asked` | words | Asked for | 1 | open | words of `view_products_asked_words` joined with `, ` (`name`, `category`, `price` without currency, `off sale`/`back on sale`), built in a 257-byte buffer cut on a UTF-8 boundary | empty |
| `sync` | state | Till | 1 | open | `refused`, `waits_for_category`, `category_refused`, `not_yet` | never |
| `sync_words` | words | Till | 1 | open | `Refused by the till`, `Waiting for its category`, `Its category was refused`, `Not in the till yet` (`words_of` = `sync`, key 8) | never |
| `why` | words | What the till said | 2 | open | change or category refusal reason, or `no reason given` when empty | `sync` is `waits_for_category` or `not_yet` (held reasons are never shown) |

### Single product change (`view_products_one_table`, shape `VIEW_PRODUCTS_SHAPE_ONE = 6`)

Uses all eleven columns and keys (1 to 9, 11, 12) of `view_products_list_table`, plus `asked` (key 10, `WORDS`, label `Asked for`, rank 1, class `open`). When `items_change_of` finds a change, `sync`, `sync_words` and `why` follow the change state pairs above and `asked` is written when non-empty. Without a change, `sync`, `sync_words` and `why` match `list_products` and `asked` is left out.

Both `sale` and `sync` pairs come from single tables in `src/view_products_data.c` (`view_products_sale_pairs`, `view_products_sync_pairs`); `view_products_data_change.c` writes `sync` and `sync_words` through `view_products_sync_keys` and `view_products_data_put_sync_pair`.

Left out on purpose for changes and single-product answers: tax group (`tax_group`), unit (`unit`), inventory number (`inv`), change number (`change`), revision (`rev`), and the reason of a waiting (held) change.

`view_products_asked_words` walks forward once over each chunk (`view_products_utf8_fit`) without backtracking; `view_products_data_changes` iterates once from `answered->offset` up to `POS_CHANGES_CAP`.

## Reads for the pages of the club

`view_products_list_collect`, `_one_collect` and `_changes_collect` fill the rows of a page straight from the state; no event is
written. `_before` finds the place after the last row a reader has seen. A list and one product share `view_products_page_table`:
number, link, name, price, `end_words` (class `open`: state notes before the price, joined with ", "; `waits` is left out so the class stays `open`) and two inner lists of notes. The table is not the one of the tools, on purpose:

What waits has a table of its own, `view_products_waiting_table`: number, link, name, `end_words` (class `open`, at most 120 bytes:
state first when not waiting, then wishes without colons joined with ", "; "Not in the till yet" omitted; when an update has a value
in the till, each new price, name or group carries ` (now ...)` with `(no name)` for an empty old name and `no group` for none, and if
`end_words` would exceed 120 bytes with the brackets all brackets are left out there; cut in one forward UTF-8 pass at a blank before
byte 117 with `…`), `asked` (one sentence for each part of the change, a price with its currency, always carrying ` (now ...)` for
an update) and `notes` (where it stands at the till, the reason of a refusal when there is one, and for a refusal one
sentence saying what a person can do: `Ask for it again or drop it` for a new product, `Ask for the change again, or ask for the old value to leave it as it is`
for a change of an existing product, `Ask for the group again or choose another` when its group was refused). In `end_words`
the sentence stands right behind the state and before the reason, with the short form `Ask again or ask for the old value`
for a change of an existing product. The tools keep
`view_products_changes_table`.

| On a page | Why |
|---|---|
| The price is the one the till holds | that is what is charged; while a new price waits, `pos.list_products` shows the asked one |
| A product the till no longer has or has deleted shows no price | nothing is charged for it any more |
| A product in a category whose name starts with `Stock: ` shows no price while the till holds 0 | it is not sold; a free drink still says 0.00 € |
| A product the till does not have shows no price and "Not in the till yet" | the asked price is not charged anywhere |
| A waiting name or category shows with "Change not in the till yet" | it is shown as asked, so the note says so |
| A product that is to leave the sale, or to return to it, says what the till does until then | the list already leaves it out, or has it, as the tools do |
| A waiting price alone gives no note | staff must not see that a price is about to change |
| `owner` adds "New price waiting" in the list `waits` | the reader of a page sets it for owners only |
| `_changes_collect` answers nothing without `owner` | new prices and refusals are for owners |

## Fuzz and mutation check

`view_products_fuzz` builds a menu (the old fixture with changes, a failed one, a local category, a deleted and a gone product, or
400 products with 256 changes), folds up to 12 stored records of the 17 facts with extreme values into it, then makes an answer with
any tool, outcome, reason, key, group, offset, flags and a tail whose length may disagree. Most inputs call the handler directly
(with or without the scratch); one in eight also goes through the kit. Every reply is compared byte for byte with
`tests/view_products_model*.c`, a plain C model written from the old `postool` (it reads the menu through the selectors of `items`
only), and every output is checked with `evcat_layout`.

`view_products_fuzz` (`-seed=1 -runs=200000`) ran clean: 200,000 runs in 404 seconds (the built binary was run locally, not on the farm).

Nine guards were broken once each, built under the sanitizers (`toolchains//:linux_san` tests) and run against the fuzz for 60,000 runs
(`-seed=1`); `git status` is clean for `src/` after each:

| Guard | Mutant | Killed by |
|---|---|---|
| `view_products_list.c` 128 bytes kept for the closing line | the reserve dropped | `a_long_product_list_stops_within_the_budget`; the fuzz |
| `view_products_list.c` a line past the limit is cut | `>` to `>=` | `a_line_ending_exactly_at_the_reserve_is_kept`, `a_last_line_ending_exactly_at_the_budget_is_kept`; not the fuzz (no input lands a line on the exact limit) |
| `view_products_list.c` the offset starts the list | offset ignored | `an_offset_skips_products_of_the_list` and two more; the fuzz |
| `view_products_line.c` user texts are masked | `rows_text` for `rows_text_masked` | `user_texts_are_written_as_postool_wrote_them` and two more; the fuzz |
| `view_products_on.c` a tail only where one belongs | a tail allowed for the writing tools | `a_tail_where_none_belongs_is_broken`; the fuzz |
| `view_products_on.c` a change for a lost product is broken | accepted | `a_product_the_menu_lost_is_told_as_broken`; the fuzz |
| `view_products_change.c` the head names category changes | a failed one not counted | `only_a_failed_category_change_is_told_on_its_own`; not the fuzz (it needs a failed category change and no product change) |
| `view_products_refuse.c` the text of `CHANGES_FULL` | reason never matched | `a_full_change_table_refuses_one_more_change`; the fuzz (after the draw of empty tails was made more likely) |
| `view_products_list.c` the unread menu text | condition inverted | five tests; the fuzz |

