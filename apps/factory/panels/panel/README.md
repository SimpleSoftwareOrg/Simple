# `apps/factory/panels/panel`

What passes between whoever fills a panel of the factory and whoever draws it. Pure; it reads no state and draws nothing.

- `panel.h`: the table of the names, the head of all facts, the sentences and the short texts.
- `panel_facts.h`: one struct `NAME_facts` for each name. No struct holds a pointer; the sum of all is 31,024 bytes.
- `tests/panel_kit.h` (target `panel_kit`): the judge that the test of every panel asks.

## The table

Ten names, each at most 9 letters: `foryou`, `news`, `agents`, `decision`, `code`, `log`, `release`, `report`, `work`, `request`. A row has the
title, the sentence for *nothing there*, the sentence for *not known*, the words for one and for many (`#` is the number), and the size of the
struct. `release`, `report`, `work` and `request` hold only the head today; the piece that draws one completes its struct.

A panel is a folder of its own, `apps/factory/panels/NAME`. It gives one function `NAME_draw(panels_pen *pen, const void *facts)` and names its
presses `NAME.WORD` with at most 4 values. Whoever puts the page together lists these functions; this table does not, so two panels never
change the same file.

## The head

Every struct begins with `panel_head` (checked when it is compiled). All times are seconds of the same clock.

| Field | Meaning |
|---|---|
| `now_s` | the time of the drawing |
| `heard_s` | when the source was last read; 0: never |
| `good_for_s` | for how long such figures are good |
| `since_s` | since when the shown thing stands as it stands; 0: not known |
| `scope`, `project` | `PANEL_SCOPE_ONE` with number and name of the project, or `PANEL_SCOPE_EVERY` with an empty project. Then every row names its own |
| `total` | how many there are, also those that do not fit into the struct |

`panel_sound` refuses a head without a project, without a clock or without `good_for_s`. A struct of zeros is not sound, and all its sentences
say "not known".

| `panel_news_of` | When | Sentence |
|---|---|---|
| `PANEL_NOT_KNOWN` | never read, or read further ahead of `now_s` than `good_for_s` | `unknown` |
| `PANEL_OLD` | older than `good_for_s` | the count, but `unknown` for a count of 0; the second line says "old" |
| `PANEL_EMPTY` | `total` is 0 | `empty` |
| `PANEL_THERE` | otherwise | the count |

`panel_put_where` writes the project and the age: "Quince, figures from 3 min ago". `panel_put_second` begins the second line of a row:
"Quince, run 41".

## The fields

- `panel_words` is a text of at most 120 bytes. `panel_words_set` cuts between two signs and ends with `…`; a sign that cannot be read or
  that hides or turns text becomes `?`, a line break a blank. A name of a project has at most 48 bytes.
- `panel_text_set` does the same for a long text and keeps line breaks and tabs; it ends without `…`. Whoever fills `text` of `code_facts` or
  `log_facts` takes it: a byte that cannot be read would empty the whole page.
- `total` of the head is the number the sentence counts: entries, news, agents; for `decision` the decisions that wait (this one is 1), for
  `code` the parts of the patch, for `log` all lines of the log, shown or not. 0 means that there is none of them.
- `panel_entry` (For you, News): `key` names the entry for good, `times` counts the facts of one cause, `waits` the work that waits for it.
- `panel_agent`: `title` is the work, `doing` what it does now, `step` of `steps` (0: not known), `still_since_s` since when nothing moves
  (0: it moves). `agents_facts.still` counts all that stand still, also those not shown.
- `panel_change`: the patch by its digest, files, lines added and removed, `marks` lines that look like a key or a path, `opened` of `parts`.
- `decision_facts`: `kind` is a `PANEL_ENTRY_...`, today only `READY` or `FAILED`. `run` is the number of the run, `tries` how many runs this
  work had with this one, `ending` how it ended in one sentence, `issue` and `pull` the numbers at the code host (0: none).
  `can` says what may be pressed. `asks` is the question that stands over the page and `asked` counts how often one was opened. `refused` is why
  the last press was not taken. A figure whose bit in `has` is missing is not known and never 0:

  | Bit | Fields |
  |---|---|
  | `PANEL_HAS_POINTS` | `met`, `not_met`, `not_checked`: the points of the task |
  | `PANEL_HAS_CHECKS` | `passed`, `failed`, `pending`: the checks of the code host |
  | `PANEL_HAS_CHANGE` | `change` without `marks` |
  | `PANEL_HAS_MARKS` | `change.marks` |
  | `PANEL_HAS_GUARDED` | `guarded_total`, and `guarded`, the first of these protected files |
  | `PANEL_HAS_PULL` | `pull` |
- `code_facts` holds one part of the patch with at most 8,000 bytes: `part` counts from 1 to `change.parts`, 0 when there is none. `has` knows
  `PANEL_HAS_CHANGE` and `PANEL_HAS_MARKS`.
- `log_facts` holds the last `lines` lines with at most 8,192 bytes; `older` counts the lines before them, so `total` is their sum. `state` is the
  state of the run.
- `count` rows of a list are filled, at most 12. A filter is applied by the source, before it picks the rows.

A new field comes at the end of its struct and never changes its meaning.

## The judge

`panel_kit_judge` draws a panel with the real `lib/view/panels` and answers with the first fault: the project is not named, the age is
missing, "not known" and "nothing there" are one sentence, a press changes when 61 seconds pass (also in the data that it points
to), filled facts are said to be nothing, or unsound facts are drawn. An age in hours inside a press is not found by 61 seconds. It
does not look at the rows; that is for the test of the panel. `parts_contract_test` in `../parts` asks it for every row of the table, and once for
each fault.
