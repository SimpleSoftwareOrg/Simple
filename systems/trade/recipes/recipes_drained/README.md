# recipes.drained

The module of Trade's `recipes` subsystem that tells the `supply` subsystem what each night drained (feature plan R-7 and
R-8, F525). For every night of `recipes.sold` it emits `recipes.night_drained`, an external kind: the stock each stock item
lost by the recipes, the night's gross sales and its entries (R-6's visitors). `supply.nights` keeps the latest of each
night, and the report tools read only that.

It folds `mix.night_sold` through a bound slot (slot 0, `RECIPES_DRAINED_BIND_NIGHT_SOLD`, bound by `trade_system` to
`MIX_NIGHT_SOLD`, as `recipes.sold` does), the recipes' own changes (`recipes.recipe_set`, `recipes.recipe_dropped`,
`recipes.size_set`), `supply.article_set` through slot 1 (`RECIPES_DRAINED_BIND_ARTICLE`) and its own `recipes.night_drained`. It reads `recipes.drained`, `recipes.book` and `recipes.sold`.

## `recipes.drained`

| Part | Size | Content |
|---|---|---|
| `nights` | 400 × 24 B | one slot a night, as `recipes.sold`'s ring: `night`, `pending` (sales came in, not sent yet), `sent`, `sent_gen` (the change count when it was last sent), `gross_cents` (the sum of the night's cents, saturating) |
| `changes` | 64 × 12 B | a ring of the last 64 recipe and size changes: the product or stock key, its change count and what changed |
| `changed_s`, `gen`, `settled_gen` | 16 B | the time of the last change, the change count, and the count every affected night was sent at |
| `wake_s`, `sent`, `resent`, `refused` | 16 B | the clock wake, nights sent once, nights sent again, broken events |

10,400 bytes.

## When a night is sent

A `mix.night_sold` marks its night pending; the next clock tick sends it. A change to a recipe or a size marks every night
whose products use the changed product or stock, among the 400 nights `recipes.sold` shows, to be sent again once the
recipes have been quiet for 60 s. When more than 64 changes came since a night was last sent, the ring cannot tell which
products changed, and the night is sent again whatever it sold. A tick sends at most 4 nights, pending ones first, and
wakes the clock again for the rest; when the last affected night is sent, `settled_gen` moves to `gen`, so older changes
are not looked at again. A step that is refused retries after 60 s.

An article linked by `recipes.keep` (F526) counts as a change of the product it names and of every recipe that uses it, so the
nights that sold them are sent again with
the product draining itself (`recipes.keep`). An article moved away from a product sends nothing: the nights keep the
product's line until they are sent again, and the reports show it as not costed, because they price by the articles of today.

A night older than `recipes.sold`'s window is not sent again: it keeps the recipes it was sent with.

## `recipes.night_drained`

A 32-byte head (`night`, `count`, `flags`, `gen`, `settled_gen`, `gross_cents`, `entries_milli`) and `count` lines of
16 bytes (`stock`, `unit`, `amount_milli`), at most 256. `entries_milli` is the quantity sold of the products in the menu
category named exactly "Вход". When the drain cannot be computed (more than 256 stock items, or an amount past its
bounds) the night is sent with `count` 0 and `flags` 1 (`RECIPES_DRAINED_PARTIAL`), and the report says its stock lines
are incomplete. A night with 256 products, the most `mix.night_sold` carries, is sent with its lines and the same flag, because the
products past the 256th, if any, are missing; exactly 256 products look the same.

The probe that the tests ask for the next wake stands in `src/recipes_drained_probe.c`, apart from the module, because it has a room of its
own (`static`). A program that does not ask it does not link that file, so the module has no writable data beside its states.

| File | Pins |
|---|---|
| `tests/recipes_drained_test.c` | the module by value; a sold night sent with its stock, gross and entries, and not again unchanged; new sales sent again; a recipe edit and a size edit send again the nights they affect after the quiet time; at most 4 a wake and settling on the last; a night past the window stays as sent; more than 64 changes send every night; older and malformed events not taken; a product its own article restocks sent in pieces, a recipe winning over it, a new article sending its nights again |
| `tests/recipes_drained_fuzz.c` | any sequence of sales, changes, ticks and time keeps every night in its own slot, `settled_gen` at most `gen`, at most 4 nights a tick, each sending well formed, each wake within 1..3,600 s, and the book settles within 128 ticks 61 s apart |
