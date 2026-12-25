# lib/view/layoutsheet

A layout and the settings of its panels as a few lines of text, a **sheet**, so that one store can keep the screens of all applications.
Pure. The caller owns the `layoutsheet` (3,472 bytes).

```
layout left(280:tabs(items,agents));bottom(-220:tabs(log,log_2));tabs(runs,alarms*)
set cost range week
set log_2 holds 208
```

| Part | Content |
|---|---|
| `layoutsheet_read` | a text becomes `tree`, `settings`, `others` (lines it does not know) and `gone` (panels that were taken out) |
| `layoutsheet_write` | adds the one spelling of a sheet to a buffer, or changes nothing |
| `layoutsheet_change` | reads a sheet, applies one line, and writes the new one to `after`. An empty line only checks the sheet and takes out what is gone |
| `layoutsheet_closed` | the first setting whose panel is not in the layout, or `NULL` |

## The text

- **`layout TEXT`** stands first and once. The text belongs to `lib/view/layout`.
- **`set PANEL NAME VALUE`**: 16 at most, sorted by panel and name, each pair once. PANEL and NAME have the form of a panel name; VALUE has 1 to 48
  signs of `A-Z a-z 0-9 . _ -`.
- **Every other line** stands after them, in any order. It has at least one byte and no control byte.
- Lines are parted by `\n`; there is none at the end. One sheet has one text.

A newer program that needs another form of line takes another first word than `layout` and `set`, and puts it after the settings. Then this one keeps it.

## Rules

- **The application gives the table** `layoutsheet_rules`: its panels, the names of their settings, and for each name the allowed `words` (parted by one
  space) and the most `digits` of a whole number (0: no number).
- **Three limits**, all from the application: the `layout` line, any other line, the sheet. With 647, 96 and 2,199 bytes the longest layout with 16
  full settings fits.
- **A copy** `log_2` to `log_99` exists as long as `log` does, and has the settings of `log`.
- **A panel that is not in the table** is taken out on reading, with its settings, and named once in `gone`. When the rest is no layout, for example
  because the centre is empty, the reason is `LAYOUTSHEET_NOTHING_LEFT`, and `gone` still has the names. A panel of a newer program goes the same way.
- **A setting with a name or a value that is not in the table** is kept and written back, with `known` false: do not use its value. A new `set` line for
  the same name replaces it.
- **A closed panel keeps its settings.** They count among the 16. Nothing leaves by itself.
- **`drop PANEL NAME`** is a line for `layoutsheet_change` only: it takes this setting away, also one that is not in the table. When it is not there,
  the reason is `LAYOUTSHEET_NO_SETTING`; so it is for a panel that was taken out on reading. In a sheet a `drop` line is an unknown line.
- **To make room**, ask `layoutsheet_closed` and drop what it names, one after the other. `log_2` is closed when only `log` is open. The answer
  points into the `layoutsheet`, so write the line before the next call.
- **A layout of 639 or 640 bytes can get too long** when a panel that is gone leaves, because the numbers of the others can get longer. It is
  refused: `LAYOUTSHEET_NOTHING_LEFT` with `LAYOUT_LONG`.
- `layoutsheet_change` adds no panel and no setting that is not in the table. A refused change adds nothing to `after`, and the `layoutsheet` is then empty.

A refusal has a `reason`. `layout` holds the reason of `lib/view/layout` for `LAYOUTSHEET_LAYOUT` and `LAYOUTSHEET_NOTHING_LEFT`; `over` is the number of
bytes too many for the three `LAYOUTSHEET_LONG_...`. `LAYOUTSHEET_NO_ROOM` means that the buffer is too small; it then takes no more text.

`panel`, `name`, `value` and `others` point into the texts that were given, so these must live as long as the `layoutsheet` is used. `after` must not
be the same memory.

## Tests

| Test | Covers |
|---|---|
| `layoutsheet_read_test` | the form, each reason, order, unknown lines and settings, panels that are gone, copies |
| `layoutsheet_change_test` | lines of each kind, what survives them, every refusal, the settings of closed panels |
| `layoutsheet_limits_test` | 647 and 2,199 bytes there and back, one byte less, 97 bytes, the 17th setting and room for it, a layout that gets longer |
| `layoutsheet_random_test` | 128,000 random steps: an accepted text writes back to the same bytes, or without what is gone to a text that does; no change touches an unknown line; a `drop` takes exactly one setting that was there |
| `layoutsheet_fuzz` | the same with any text and any steps |
