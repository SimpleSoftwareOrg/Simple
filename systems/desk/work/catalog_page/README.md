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
| `work.page_asked` | 88 | 88 | a question to the reader, by its number; `flags` say whether it names a point (`at_x`, `at_y`) and whether it is about the desk's start page |
| `pageread.done` | 89 | see `lib/mod/pageread` | the reader's answer |
| `work.page_stopped` | 90 | 24 | where and why the run stopped |
| `work.site_looking_set` | 91 | 80 | a site is released for looking, or the release is taken back |

At most 64 steps, 16 screens, 64 controls on a screen, asked in parts of 8. A step waits at most 30,000 ms.
States and reasons have room up to 63.

`own_test` in `work.page_plan_loaded` says that every host of the plan and of the site's description is below `.test.example`,
names that belong to nobody. No module can check it, because no name is in the log: only the loader, `apps/desk/pages`, may set it.

`work.site_looking_set` names the site, the hash of the description it was released with, the person, the time and who sent it:
`WORK_SENT_BY_HOST` (1), the command on the host, or `WORK_SENT_BY_CLUB` (2). Nothing sends 2 yet, and a release from 2 opens nothing.
