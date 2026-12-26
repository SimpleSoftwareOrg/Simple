# `lib/view/mockup`

A mockup of a screen that can be tapped through and can do nothing else. Pure: the caller gives the files and the memory (`mockup_room` has
1.2 MB, one is enough for a viewer; never on the stack).

| Function | What it does |
|---|---|
| `mockup_read` | reads `about.json` and all pages `VARIANT/PAGE.jsonl`, checks everything, and names file, part and reason of the first fault |
| `mockup_draw` | adds one screen of one variant to a surface. The caller hangs `m1Page` (`m2Page`, `m3Page`) into its own Column |
| `mockup_split` | `m2_pay` is part `pay` of variant 2. The line on top belongs to no part |
| `mockup_tap` | the next screen, or `MOCKUP_STAYS`: "this does nothing yet" |
| `mockup_parents` | a part and up to seven parts around it, for a remark. The texts stay until the room is used again |

After `mockup_read` said yes, `mockup_draw` fails only when the surface is too small. The bytes of the files must stay as long as the set.

## `about.json`

```json
{"title": "Pay at the bar", "why": {"1": "One button", "2": "Two buttons"}, "start": "cart",
 "taps": [{"page": "cart", "part": "pay", "next": "done"}]}
```

`start` and `taps` can be left out: then the first screen in the order of the bytes of the names comes first (`Zoo` before
`apple`). Other names are skipped.

## Rules

- **R1: no action but `mock.tap` leaves.** Every action becomes `mock.tap` with the screen and the part; its name, its values and its function are
  dropped. Where an action can stand comes from the table of places. What the table does not know is refused and never copied,
  also a name such as `tabs[].title` that is written like a place of the table.
- **R2: "Mockup, invented data" stays while the page scrolls.** The line stands above `m1_root`, and `m1_root` has the weight 1 and scrolls by
  itself. A Dialog of the mockup covers the whole window, also the line, until it is closed. Both follow from the documents of JUI; the look was
  not seen.
- Ids get `m1_`, paths `/m1`, also inside of `formatString`. A path without `/` stays only inside a list from a template, where it means the row.
  A text that reads like an id or a path is never touched.
- `NavHost` and `HistoryButton` are refused: they act on the whole page, not only on the mockup. The `route` of a `NavItem` is always sent empty:
  JUI refuses a page without it, and a press on an empty one goes nowhere.
- A picture, video or sound must be `pattern:NAME`. A field for a secret is refused.
- At most 3 variants, 8 screens, 40 taps, 300 parts, 64 names in the data and 49,152 bytes a page. Drawn, the parts have at most 57,344 bytes:
  all parts of a surface go into one line of 65,536 bytes. Each name in the data has at most 57,344 bytes when serialized: each goes out on one
  `updateDataModel` line of 65,536 bytes. `parts` and `bytes` of a set say how large each page is.

Another screen has other parts, so it is sent as a whole.

## The table of places

`mockup_places.h` and `src/mockup_places_table.c` say where a page holds names of parts, actions, bound values and plain ones, for A2UI's basic
catalog and all catalogs of JUI. The table is written by `tools/mockupplaces`. Never change it by hand: a test there compares it byte for byte. Its
README says what each kind means and how to make the table again.

## Tests

`mockup_rules_test` holds the two rules with the refusals of actions, addresses and templates. `mockup_limits_test` holds 40 taps, 64 names, 25
files and the bytes of the parts, `mockup_read_test` 300 parts, 8 screens, the bytes of a page and of a name in the data; both hold the other
refusals. One is not tested, "is too deep": no file reaches it, because a line of more than 32 levels is refused before. `mockup_walk_test` is a
walk over three screens byte for byte.
`mockup_fuzz` makes valid pages from its input and looks for an id, a path or an action that was not changed; the raw input is read as a page too.
