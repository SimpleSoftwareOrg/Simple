# lib/ds/landrevert

When a machine may take a change back by itself. A pure function without a state and without a clock. It makes no
commit, finds no guilty change and tells nobody.

`landrevert_may` is asked about one landing. Every bool of `landrevert_facts` is true in the good case.

| Field | True, or its value | Reason when not |
|---|---|---|
| `with_it` | at least 3 reds and no green on the tree with the landing | `NOT_RED_WITH_IT` |
| `without_it` | at least 3 greens and no red on the tree just before the landing | `NOT_GREEN_WITHOUT_IT` |
| `always_steady` | the check was never unsteady before | `UNSTEADY` |
| `fits` | the taking back can be joined without a conflict | `DOES_NOT_FIT` |
| `nothing_built_on_it` | no later landing changes the same folders, or one that uses them, directly or over others | `BUILT_ON` |
| `keeps_layouts` | the change adds, changes and deletes no layout of a permanent record | `CHANGES_LAYOUT` |
| `is_no_taking_back` | the change does not itself take another one back | `TAKES_BACK` |
| `now_s`, `taken_back`, `taken_back_s` | the machine took back fewer than 2: on their way, or landed in the last 24 hours | `TWO_A_DAY` |
| `never_came_back` | this taking back was not offered before and sent back | `CAME_BACK` |
| `leaves_protected_files` | the taking back changes no protected file | `PROTECTED_FILE` |

- **All or a reader.** `LANDREVERT_MACHINE` only when all ten conditions hold. Else `LANDREVERT_READER`, and `reasons`
  is a set of bits with every condition that failed, not only the first one.
- **What the caller does not know is false.** Then a reader decides. A forgotten bool and forgotten counts of runs do
  the same.
- **`taken_back` and `taken_back_s` are the exception.** Zero there means that the machine took nothing back. Forgotten,
  they let a third one through on the same day, so the caller must always fill both. A `taken_back` above 2 asks a
  reader and no time is read: that is the value for "not known".
- **Two a day.** `taken_back_s` holds the last two in any order, in seconds since 1970, and `taken_back` how many of its
  places are filled. One that landed has the time of its landing. One that is still on its way has `now_s`, so it counts;
  without those several could go at once. One that was sent back does not count.
- **A time** still counts 86,399 seconds later and no longer 86,400 seconds later. One that lies after now counts as well.
- **What the caller does with `machine`.** It writes an agreement of the kind `taken back by rule` with the number of the
  landing (#1431). No reader is asked before; one reads it afterwards.
- **Permanent records.** The machine never takes back a change of a layout, a new one included: records that were stored
  since would become unreadable.
- **A protected file** needs a yes that the rule cannot give, so such a taking back would wait for ever.
- **`always_steady`** is about the time before the landing. The runs made to find this fault are not part of it.

`tests/landrevert_test.c` has each reason alone, the borders of the day and all 1,024 combinations of the ten conditions,
`tests/landrevert_fuzz.c` any facts against a plain computation with 64-bit times.
