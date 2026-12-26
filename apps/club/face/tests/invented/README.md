# apps/club/face/tests/invented

The one invented club that the tests of the pages share: types, people, words and one file for each family.
Every value in it is invented.

## Layout

- `invented.h`: the types, the clock and the functions.
- `invented_people.c`: six people and six more askers for the door tests, their rights (areas of the people catalog), and the names of their tokens in
  the key fixture (`tools/e2e/keys`).
  The removed person shows the same name as the bar person, so that a page which tells people apart by name is noticed.
- `invented_words.c`: short, long (Bulgarian), hostile and empty words; days counted from the day that `lib/view/words` shows
  for a moment (it changes at 07:00).
- `invented_hostile.c`: the twenty-one hostile texts, numbered 1 to 21.
- `invented_calendar.h`, `invented_calendar.c`: calendar fixture states (`invented_family_calendar`).
- `invented_calendar_internal.h`, `invented_calendar_content.c`, `invented_calendar_words.c`: content part (texts, DJs, tickets) and shared fold/text helpers in library `invented_calendar_parts` (not in `FAMILY_SOURCES`).
- `invented_shifts.h`, `invented_shifts.c`: people and roster fixture states (`invented_family_shifts`).
- `invented_menu.h`, `invented_menu.c`: POS menu fixture state (`invented_family_menu`).
- `invented_recipes.h`, `invented_recipes.c`: recipes book fixture state (`invented_family_recipes`).
- `invented_knowhow.h`, `invented_knowhow.c`: know-how book, text and receipts fixture states (`invented_family_knowhow`).
- `invented_families.c`: the list of families, closed by NULL.
- `BUCK`, `FAMILY_SOURCES`: the family files.

`INVENTED_NOW_S` is Friday 15 January 2027, 22:30 venue time (base night `2027-01-15`, day `20833`).

## Calendar and shifts functions

- `invented_calendar_fill(words, calendar, content)`: clears and fills calendar and content for `SHORT`, `LONG`, `HOSTILE`, `EMPTY` or `FULL`.
  `venue_calendar_calendar` is filled through the real folds of `venue_calendar_module`; `venue_calendar_content` fields are written directly to stay
  within the 512-byte stack frame without allocation or static buffers, and `invented_day_test` proves byte-for-byte equality with the real folds for
  `SHORT`, `LONG`, `HOSTILE` and `FULL`. In `LONG`, every free text field fills through `core_buf` up to `capacity - 1` (whole UTF-8, leaving at most
  3 bytes unused against the header limit constant). In `HOSTILE`, the 53 free text fields cycle through all 21 hostile texts.
- `invented_calendar_coming(coming, calendar, content)`: fills exactly `coming` unended events (`0` to `64`, capped by `VENUE_CALENDAR_CONTENT_CAP`).
- `invented_calendar_remove(event, calendar, content)`: removes an event from both states through `CALENDAR_EVENT_REMOVED`; returns `false` if absent.
- `invented_event_id(event, identity)`: builds deterministic 16-byte event identity (`e1000000-0000-0000-0000-<event>`).
- `invented_shifts_people(people)`: folds `invented_people[0..5]` as active persons `1` to `6` through `PEOPLE_ADDED`, folds removed
  `invented_people[7]` as person `7` through `PEOPLE_ADDED`, and marks it removed through `PEOPLE_REMOVED` (`n_people = 7`).
- `invented_shifts_fill(words, roster)`: fills positions, shift rows and marked notes through the real folds of `shifts_module`, sharing
  `invented_calendar_fold_into` from `invented_calendar_parts`.

## Nights

| Night | Date | Event | Time (venue) | Details |
|---|---|---|---|---|
| `base - 1` | 2027-01-14 | 1 (`INVENTED_EVENT_LAST`) | 22:00 to 04:00 | Completed, texts, 2 DJs, 3 tickets |
| `base` | 2027-01-15 | 2 (`INVENTED_EVENT_TONIGHT`) | 22:00 to 04:00 | Published, series 1, both languages, dress code, 2 DJs (16 in `FULL`), 3 tickets (16 in `FULL`, one for two) |
| `base + 1` | 2027-01-16 | 3 (`INVENTED_EVENT_NEXT_SOLD_OUT`) | 20:00 to 23:30 | Published, sold out, social, 1 DJ, 1 ticket |
| `base + 1` | 2027-01-16 | 4 (`INVENTED_EVENT_NEXT_PLAIN`) | 23:00 to 05:00 | Published, party, no content entry |
| `base + 2` | 2027-01-17 | none | - | Empty night |
| `base + 5` | 2027-01-20 | 5 (`INVENTED_EVENT_LATER`) | 01:00 to 06:00 (2027-01-21) | Published, starts after midnight so belongs to `base + 5`, texts, no tickets, no shifts |

In `FULL`, events `6` to `46` fill nights `base + 6` to `base + 46` so `45` events have not ended at `INVENTED_NOW_S`.

## Shifts

Positions: `1` = `Bar` (`7000`), `2` = `Door` (`6000`), `3` = `Manager` (`8500`).

| Event | Position | Slot | Person | Time | Marks |
|---|---|---|---|---|---|
| `LAST` (1) | Bar | 1 | 2 | 21:00 to 05:00 | - |
| `LAST` (1) | Door | 1 | 4 | 22:00 to 04:00 | - |
| `LAST` (1) | Bar | 2 | 7 (removed) | 21:00 to 05:00 | - |
| `TONIGHT` (2) | Bar | 1 | 3 | 21:00 to 05:00 | - |
| `TONIGHT` (2) | Bar | 2 | 2 | 21:00 to 05:00 | pay `43210`, note `MARKED_NOTE_TONIGHT_BAR` |
| `TONIGHT` (2) | Bar | 3 | 0 (open) | 21:00 to 05:00 | - |
| `TONIGHT` (2) | Door | 1 | 4 | 22:00 to 04:00 | note `MARKED_NOTE_TONIGHT_DOOR` |
| `TONIGHT` (2) | Manager | 1 | 5 | 21:30 to 05:30 | - |
| `NEXT_SOLD_OUT` (3) | Bar | 1 | 2 | 19:00 to 23:59 | pay `54321`, note `MARKED_NOTE_NEXT_BAR` |
| `NEXT_PLAIN` (4) | Bar | 2 | 2 | 22:30 to 05:00 | overlaps event 3 |
| `NEXT_PLAIN` (4) | Door | 1 | 4 | 23:00 to 05:00 | - |

In `EMPTY`, positions stay and no shifts are added. In `FULL`, person `2` also works Bar slot `1` on events `5` to `46` (all `45` coming events).

## Menu (`invented_menu.h`, `invented_menu.c`)

`invented_menu_fill(words, menu)` folds through `items_module` and returns `false` for `NULL`, unknown `words`, or any fold that increments `n_unapplied` or fails its post-check.

Categories (`SHORT`, `LONG`, `HOSTILE`): `10` = `Long drinks`, `20` = `Beer`, `30` = `Soft drinks`, `40` = `Snacks` (no products), `new-1` = `Mocktails` (`not_yet`), `new-2` = `Ciders` (`refused`: `Category refused by till`). Category `50` (`Seasonal`) is created for product `111` and removed through `POS_CATEGORY_DROPPED`.

| Key | `pos_id` | Price (cents) | Categories | Special |
|---|---|---|---|---|
| 1 | 101 (`INVENTED_PROD_GIN_TONIC`) | 650 | 10 | `on_sale`, `in_the_till` |
| 2 | 102 (`INVENTED_PROD_RUM_COLA`) | 700 | 10 | `on_sale`, `in_the_till` |
| 3 | 103 (`INVENTED_PROD_MOJITO`) | 750 | 10 | `on_sale`, `in_the_till` |
| 4 | 104 (`INVENTED_PROD_PILSNER`) | 450 | 20 | `on_sale`, `in_the_till` |
| 5 | 105 (`INVENTED_PROD_WHEAT`) | 500 | 20 | `on_sale`, `in_the_till` |
| 6 | 106 (`INVENTED_PROD_STOUT`) | 550 | 20 | `not_on_sale` (`forbid = 1`) |
| 7 | 107 (`INVENTED_PROD_LEMONADE`) | 350 | 30 | change `1` `refused` (`Price blocked by till`) |
| 8 | 108 (`INVENTED_PROD_WATER`) | 0 | 30 | price 0 |
| 9 | 109 (`INVENTED_PROD_CYRILLIC`) | 420 | 30 | 56-byte Cyrillic name |
| 10 | 110 (`INVENTED_PROD_TWO_CATS`) | 600 | 10, 20 | two categories |
| 11 | 111 (`INVENTED_PROD_OLD_CAT`) | 480 | 50 (dropped) | shows `group 50` |
| 12 (`INVENTED_PROD_NEW_KEY`) | 0 (`new-12`) | 380 | 30 | local add, `not_yet` |
| 13 | 113 (`INVENTED_PROD_DELETED`) | 520 | 20 | `deleted`, no `sync` |
| 14 | 114 (`INVENTED_PROD_GONE`) | 490 | 20 | `gone`, no `sync` |
| 15 (`INVENTED_PROD_WAIT_CAT_KEY`) | 0 (`new-15`) | 400 | `new-1` | local add, `waits_for_category` |
| 16 (`INVENTED_PROD_REFUSED_CAT_KEY`) | 0 (`new-16`) | 450 | `new-2` | local add, `category_refused` |

In `HOSTILE`, `items_text_ok` rejects hostile text 15 (invalid UTF-8 and trailing bytes after NUL), so 20 unique hostile texts go in. In `FULL`, 41 products (`1001` to `1041`) stand in category `10` with distinct 56-byte pure Cyrillic names (`40` shown, `1` left).

## Recipes (`invented_recipes.h`, `invented_recipes.c`)

`invented_recipes_fill(words, book)` folds through `recipes_keep_module` and returns `false` on `NULL`, unknown `words`, or any refused/full counter increase.

Stock categories: `60` = `Stock: Spirits`, `61` = `Stock: Mixers`. Stock items on menu: `501` (`INVENTED_STOCK_GIN`, 700 ml), `502` (`INVENTED_STOCK_TONIC`, 1000 ml), `503` (`INVENTED_STOCK_SYRUP`, 750 ml), `504` (`INVENTED_STOCK_KEG`, 30000 ml), `505` (`INVENTED_STOCK_GARNISH`, no size). Missing stock IDs with sizes: `506` (`INVENTED_STOCK_REMOVED`), `507` (`INVENTED_STOCK_EXTRA_ONE`), `508` (`INVENTED_STOCK_EXTRA_TWO`). `recipes_keep` has no item-removal fold and no `forbid` field on `recipes_item`, so `506` is absent from `items` and product `106` uses `POS_STATUS_DELETED` (hidden from `recipes.list`, shown by `recipes.get`).

| Product | Parts | Notes |
|---|---|---|
| 101 | 2 (`501`, `502`) | Gin tonic (`recipe`) |
| 102 | 2 (`501`, `503`) | Rum cola (`recipe`) |
| 103 | 8 (`501`–`508`) | maximum parts (`RECIPES_PARTS_MAX`), includes `506` (`(no name)`) |
| 104 | 1 (`504`) | Pilsner (`recipe`) |
| 105 | 1 (`504`) | Wheat beer (`recipe`) |
| 106 | 1 (`504`) | not on sale (`POS_STATUS_DELETED`) |
| 107 | 2 (`503`, `505`) | uses no-size stock `505` |
| 110 | 0 | `uses_no_stock` |

Menu products `108`, `109`, `111` have no recipe (`no_recipe_yet`). In `HOSTILE`, all 21 slots fill (2 stock categories keep the `Stock: ` prefix; hostile 15 is cut at NUL by `trade_text_keep`), giving 18 exact matches. In `FULL`, 41 products (`1001`–`1041`) with 41 recipes stand in category `10` (with size `501` only, no stock item row), giving `40` shown and `1` left.

## Know-how (`invented_knowhow.h`, `invented_knowhow.c`)

`invented_knowhow_fill(words, stores)` folds through all three selectors of `knowhow_keep_module` (`knowhow.book`, `knowhow.text`, `knowhow.receipts`), staging payloads inside the unused tail of `stores->text->pool` (starting at `INVENTED_KNOWHOW_STAGE_AT`, refusing before overflow or overlap with `used + KNOWHOW_TEXT_MAX + KNOWHOW_KEEP_GAPS`) and clearing the staging slice afterwards even if packing fails. `invented_knowhow_put_plain(stores, article, title, body)` appends one staff article through the same staging path. Both return `false` for `NULL`, any `NULL` store pointer, unknown `words`, overlap, or any `unapplied`/`dropped` increase.

| Article | Access | Version | Required | Checked | Notes |
|---|---|---|---|---|---|
| 101 (`INVENTED_ART_CLOSING`) | `staff` | 2 | everyone | `today - 10` (`checked`) | 6 steps; person 4 read v1 before person 2 read v2 |
| 102 (`INVENTED_ART_BARREL`) | `staff` | 1 | bar | `today - 200` (`not_checked`) | links to `101`, `103` and `104` |
| 103 (`INVENTED_ART_OWNERS`) | `owners_only` | 1 | none | never | every text holds `MARKED_OWNERS` |
| 104 (`INVENTED_ART_ARCHIVED`) | `staff` | 1 | none | never | `archived` (also reached as a link from `102`) |
| 105 (`INVENTED_ART_LONG`) | `staff` | 1 | none | never | ~9,000-byte English and Cyrillic guide with headings, bullets, numbered list |

Author is person `1`. `MARKED_READER` stands nowhere in the stores. `knowhow_receipts` stores only one version per article, so folding person `4` on v1 before person `2` on v2 keeps only v2 / person `2` (`read` for person `2`, `must_read` for person `4`). In `HOSTILE`, `knowhow_columns_text_holds` rejects hostile texts 6 and 15, so 19 unique hostile texts fill the 24 slots across 5 articles (with `101` v2 replacing v1). In `FULL`, 41 staff articles (`101`–`141`) give `40` shown and `1` left.

## A new family

1. Write `invented_<name>.c` with one `const invented_family invented_family_<name>`. The names are `calendar`, `shifts`,
   `menu`, `recipes`, `knowhow`, `supply`, `money`, `office`, `guests`, `cases`, `posting`.
2. Add `"invented_<name>.c"` to `FAMILY_SOURCES` in `BUCK`.
3. Add the family to `invented_families[]` in `invented_families.c`.

`invented_names_test` reads `FAMILY_SOURCES` from the build file. It is red for a name that is not allowed, and when the
list does not agree with `invented_families[]`. A file that no list names is not built, and the test cannot see it.
