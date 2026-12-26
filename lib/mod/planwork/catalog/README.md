# planwork library catalog

The `planwork` library catalog (`EV_SCOPE_LIBRARY`): the decisions of the planner. What was asked, which limits held, what a job
used, and why the machines were called too small. It defines no kind numbers; an application gives them. Every entry is external
and consumed. These entries are kept for ever: a field never changes, a range only grows, a new entry comes at the end.

**No measured sample is an entry.** Each one is one decision or one end.

| Index | Entry | Bytes | Who sends it | Who reads it | How often at most |
|---|---|---|---|---|---|
| 0 | `planwork.work_asked` | 120 | who needs a machine: builds, runs of agents | the forecast, the use of each item, the plan of the day | once for a request |
| 1 | `planwork.work_answered` | 88 | the forecast | the asker, the plan of the day | **exactly once for a request** |
| 2 | `planwork.work_withdrawn` | 16 | the asker | the forecast | once for a request |
| 3 | `planwork.job_shared` | 32 | the asker | the use of each item | once for a request and an item |
| 4 | `planwork.limits_set` | 48 | a person, or the start of the installation | the placement, the look at the capacity, idle work | when a limit changes |
| 5 | `planwork.capacity_judged` | 24 | the look at the capacity | the notices | when the verdict changes, once an hour for a node and a dimension |
| 6 | `planwork.work_used` | 56 | the use of each item | the pages and tables of cost | once for an ended job and an item |
| 7 | `planwork.work_waits` | 40 | the list of items | the plan of the day | when a waiting item changes |
| 8 | `planwork.day_planned` | 16 + 32 a row, at most 10 | the plan of the day | the notices | once a day |
| 9 | `planwork.piece_opened` | 32 + a name of 1 to 120 | the list of items, or a person | the guard of the pieces | once for a piece |
| 10 | `planwork.piece_used` | 24 | a person | the guard of the pieces | once for a use |
| 11 | `planwork.piece_judged` | 24 | the guard of the pieces | the notices | once for a piece and a verdict |

## Fields

Each field with its place, type and range. A field without a range takes every value. A key is `seq` u64, `cluster` u32 and `epoch`
u32, as `nodework_key`. "Key" alone has no part 0 (`seq` ends at 2^63 - 1); "key or none" may be all zero.

| Entry | Fields |
|---|---|
| `work_asked` | 0 `own` u64, 1 to 2^63 - 1; 8 `after` u64, 0 to 2^63 - 1; 16 `kind` u64; 24 `inputs` u64; 32 `input_bytes` u64; 40 `item`, key or none; 56 `spec_digest` u8[32]; 88 `lines` u32; 92 `wall_limit_ms` u32, 1 to 604,800,000; 96 `place` u32; 100 `marks` u32; 104 `job_class` u32; 108 `asker` u16, 1 to 65,534; 110 `work_class` u8, 1 to 2; 111 `level` u8, 1 to 4; 112 `form` u8, 1 to 2; 113 `reserved` u8[7] |
| `work_answered` | 0 `own` u64, 1 to 2^63 - 1; 8 `asked` u64, 1 to 2^63 - 1; 16 `job` u64, 0 to 2^63 - 1; 24 `last_try`, key or none; 40 `result_digest` u8[32]; 72 `code` i32; 76 `asker` u16, 1 to 65,534; 78 `outcome` u8, 1 to 5; 79 `reason` u8, 0 to 5; 80 `cause` u8, 0 to 7; 81 `stops` u8; 82 `reserved` u8[6] |
| `work_withdrawn` | 0 `own` u64, 1 to 2^63 - 1; 8 `asker` u16, 1 to 65,534; 10 `reserved` u8[6] |
| `job_shared` | 0 `own` u64, 1 to 2^63 - 1; 8 `item`, key; 24 `asker` u16, 1 to 65,534; 26 `reserved` u8[6] |
| `limits_set` | 0 `ceiling_memory_bytes` u64; 8 `reserve_memory_bytes` u64; 16 `reserve_disk_bytes` u64; 24 `reserve_cpu_milli` u32; 28 `idle_cpu_milli` u32; 32 `person` u32; 36 `node` u16; 38 `heavy_writers` u8; 39 `reserved` u8[9] |
| `capacity_judged` | 0 `booked_milli` u32; 4 `mean_wait_ms` u32; 8 `hours_left` u32, all ones: not known, all ones minus one: no end in sight; 12 `waiting_jobs` u32; 16 `node` u16; 18 `dimension` u8, 1 to 5; 19 `verdict` u8, 1 to 3; 20 `reserved` u8[4] |
| `work_used` | 0 `job` u64, 1 to 2^63 - 1; 8 `item`, key or none; 24 `processor_ms` u64; 32 `written_bytes` u64; 40 `memory_mib_s` u64; 48 `parts` u16, not 0; 50 `at_least` u8, 0 to 7; 51 `reserved` u8[5] |
| `work_waits` | 0 `item`, key; 16 `account_free_at_s` i64, from -1; 24 `runs_left` u32; 28 `job_class` u32; 32 `place` u32; 36 `level` u8, 1 to 4; 37 `held_by` u8, 0 to 3; 38 `open` u8, 0 to 1; 39 `reserved` u8[1] |
| `day_planned` | 0 `day` u32; 4 `count` u8, 0 to 10; 5 `reserved` u8[11] |
| a row of it | 0 `item`, key; 16 `start_minute` u32; 20 `end_minute` u32; 24 `runs_left` u32; 28 `held_by` u8, 0 to 4; 29 `reserved` u8[3] |
| `piece_opened` | 0 `item`, key; 16 `lines` u32; 20 `days` u16, 1 to 366; 22 `name_bytes` u16, 1 to 120; 24 `person` u32; 28 `reserved` u8[4] |
| `piece_used` | 0 `item`, key; 16 `job` u64, 0 to 2^63 - 1 |
| `piece_judged` | 0 `item`, key; 16 `verdict` u8, 1 to 3; 17 `reason` u8, 1 to 4; 18 `reserved` u8[6] |

## Meaning of the fields

- **Not known.** A figure that nobody knows is all ones (-1 in `account_free_at_s`), never 0. A name or number of something that is not there or not
  known is 0: `after`, `kind`, `job_class`, `inputs`, `job`, `person`, a digest, a key. `place` 0 means that no person gave a place.
- **A request is named by its asker**: `asker` is a small number for each asking system, used once and never given again, and `own` is the
  asker's own number for the request. Two askers may use the same `own`. The same pair twice is one request.
- `after` is the `own` of an earlier request of the same asker that was stopped for lack of memory or space.
- **`inputs` names files that stay mostly the same between two runs**, such as the source and the tools of one project. It is
  **not the digest of one version**: that would be new each time, and nothing could be learned from it.
- `kind` names work that is the same each time. `job_class` is the wider group; for a session it stands for its role and model. `lines` is
  the size of the module that a session works on, and all ones for a step. `marks` has the bits that a node says about itself.
- `work_class`: 1 pure, 2 exclusive, as in `nodework`. `level`: 1 now, 2 high, 3 usual, 4 later. `form`: 1 step, 2 session.
- `asked` is the number of the stored `work_asked`; `job` and `last_try` are the last ones. `stops` counts how often the work was stopped for
  memory or space.
- `outcome`: 1 ended, 2 stopped, 3 dropped, 4 refused, 5 withdrawn. An end at the time limit is `ended`; `cause` says so, with the numbers of
  `nodework.ended`, and 0 without a try. `code` counts only with the cause `exit`.
- `reason`: 0 none, 1 never fits, 2 no such mark, 3 too many waiting, 4 stopped for memory, 5 stopped for space.
- `node` is a host number, 0 to 23, or all ones for all nodes. A line for one node stands above a line for all.
- `limits_set` always carries all its limits. A limit of all ones is not set. Processors count in thousandths of a core, so 4,000 in
  `idle_cpu_milli` are four cores for idle work. `person` 0: the start value of the installation.
- `hours_left` all ones: not known, also with fewer than 48 hours of figures. All ones minus one (`PLANWORK_HOURS_NO_END`): no end in
  sight.
- `booked_milli` may be above 1,000. `dimension`: 1 memory, 2 disk space, 3 processor, 4 disk operations,
  5 network. `verdict`: 1 enough, 2 short, 3 full soon.
- `parts` says over how many items the job was split; the figures are the part of this item.
- `at_least` has a bit for each figure of `work_used`: 1 processor, 2 written, 4 memory. When some tries told a figure and others did
  not, the figure is the sum of the known ones and its bit is 1. When no try told it, the figure is all ones and its bit is 0. A reader
  never adds a figure of all ones.
- `held_by`: 0 nothing, 1 account, 2 person, 3 other work, 4 machine. Only the plan of the day knows a machine. `open` 0: the item is closed.
  `account_free_at_s` counts seconds since 1970.
- `day` counts days since 1 January 1970, `start_minute` and `end_minute` the minutes of that day, in the local time of the installation.
  `start_minute` is 0 for a work that began the day before.
- `lines` of a piece is its agreed size, `days` the time until its first use. `job` 0 in `piece_used`: a person wrote the line.
- `verdict` of a piece: 1 soon, 2 stop and ask, 3 may not start. `reason`: 1 no first use, 2 larger than agreed, 3 no agreed size, 4 too many open.

`lib/rt/evcat` checks the ranges. It cannot check one field against another or a hole in a range. So a reader refuses a node from 24 to
65,534, a key with only some parts 0, a minute after 1,440 that is not all ones, and a reason that does not belong to the outcome.

## Size of a day

10,000 jobs give at most 6.6 MB of `planwork` records, with 64 bytes around each: 10,000 requests and answers, 15,000 `work_used`, 5,000 each
of `job_shared` and `work_waits`, 1,000 withdrawals, and `capacity_judged` for all nodes and dimensions in every hour.
`a_day_of_10000_jobs_stays_below_8_megabytes` adds it up. The records of `nodework` for the same jobs come on top and are not in this
figure; most of them are the reports of the nodes.

## Files

`planwork.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/planwork/catalog`. `tests/planwork_lock_test.c` checks it against the
catalog, `tests/planwork_rows_test.c` every row, size and code, `tests/planwork_payload_test.c` each field at its smallest and largest
value and beyond, each spare byte, the rows of a day and the name of a piece.
