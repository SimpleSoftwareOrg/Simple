# desk work catalog page helper

Header-only helper for `systems/desk/work`: the kinds, sizes and layouts of a page run's events (a format 2 plan).
The work catalog package defines the matching entries and lock and re-exports this header.

These events hold numbers and hashes only. No name of a control, no address and no text of a plan, a site's
description or a page is ever in them: a control is its place in the plan, and the app turns the place into a
question for the reader.

| Event | Kind | Bytes | Says |
|---|---|---|---|
| `work.page_plan_loaded` | 85 | 88 + 8 for each step | a plan and the site's description it was checked against, by hash |
| `work.page_run_started` | 86 | 72 | a run began on these two hashes |
| `work.page_moved` | 87 | 8 | the run waits in a state |
| `work.page_asked` | 88 | 88 | a question to the reader, by its number |
| `pageread.done` | 89 | see `lib/mod/pageread` | the reader's answer |
| `work.page_stopped` | 90 | 24 | where and why the run stopped |

At most 64 steps, 16 screens, 64 controls on a screen, asked in parts of 8. A step waits at most 30,000 ms.
States and reasons have room up to 63.
