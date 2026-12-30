# lib/view/nowtext

"What is going on now", as one text of at most 4,000 bytes: what is in trouble, what waits for a person, who works on what and where,
what has just landed, and what else waits. Pure: it reads no events and no clock; the caller hands in rows from its state.

- `nowtext_write` appends the text to a buffer with room for 4,000 bytes and the NUL. It says how many rows of each section are shown
  and left out. It gives `false` and writes nothing when the time or the number of the last event is 0 (**a text that does not say when
  it was true is no answer**), when the time is behind the year 2199, or when the buffer is too small or has run over before.
- `nowtext_meets` says whether two folders meet: they are the same, or one lies in the other. `lib/a` and `lib/ab` do not meet.

```
True at 2026-12-24 19:14 UTC, after event 4711.
Trouble:
- The disk is full, for 12 min
Waits for a person:
- #21 Approve the price (demo), for you, 40 min
At work:
- #7 Read the notes (demo, writer) in lib/a, lib/b/c and 1 more, 35 min, silent for 12 min
Landed:
- #44 Shorter names (demo), 5 min ago
Waits for something else:
- #30 Build the page (demo), waits for a machine, 3 min
```

| Field of a row | Read in |
|---|---|
| `title`, `project`, `since_ms` | all. Trouble without a project concerns everybody |
| `number` | all but trouble: the item, or the change that landed; 0 is not shown |
| `kind`, `folders`, `sign_ms` | at work: the kind of agent, its folders, the last sign of life |
| `waits_for`, `for_asker` | waiting; `for_asker`: the person it waits for is the one who asks; read only with `NOWTEXT_PERSON` |

- **Only allowed rows.** This package shows every row it gets. Who may see a project is decided by the caller.
- **Filters.** `project` must be the same name. With a `folder` only trouble and the agents at work are shown, because the other rows
  name no folder; an agent stays when one of its folders meets the asked one. Its folders that meet it are named, at most two, and
  `and 3 more` counts all its others. Agents without a folder are not found this way. When nobody is found, the text says
  `Nobody works in this folder.` **With a `project` too, that holds for this project only**: before starting work, ask for the folder alone.
- **A list that is not known** (`unknown`) is shown as `Landed: not known yet.`, so that nobody takes it for "nothing".
- **Room.** Each section keeps so many bytes: trouble 480, waiting for a person 520, at work 1,000, landed 500, other waiting 540. That
  is always enough for one row of the largest size. What a section does not need goes to the others, in the order of the text. The
  newest rows stay, those for the asking person before all others in their section; `- 12 more left out` says the rest.
- **Silent** is an agent whose last sign of life (or start) is more than 10 minutes old. Whether it is gone, this package does not know.
- **Times.** Whole minutes, rounded down. A time after now counts as 0 min, and the last line says how many there were.
- **Texts from outside.** Runs of blanks, tabs and line ends (also `U+0085`, `U+2028` and `U+2029`) become one blank; other control
  signs, and signs that show as nothing or turn the reading direction, are taken out; a bad byte becomes `U+FFFD`. Longer ones end
  in `…`: titles at 80 signs, folders at 48, projects at 24, kinds at 16.
