# `pagewatch`: did anything that a page shows change since mark N?

Club module answering whether a page seen by a person at mark `since` is
`CLUBD_PAGEWATCH_SAME`, `CLUBD_PAGEWATCH_CHANGED`, or `CLUBD_PAGEWATCH_GONE`.
`apps/club/clubd/live` drives it, for `/look` and for the open
line; it lives in the room of the page, so each application of an exchange has its own.
It sees the program only through `root_page_ports` (`events`, `log`, `times`): the
plan and the versions are read, the event log is a file that can only be read.

## Tables derived from declarations

At `clubd_pagewatch_init` (and after a screenbook change, `off_bits` change, log
rollback, follower fault, or running application exchange):

- **Event kind to selectors**: walked from the plan of `ports.log` (`evplan_kind.folds` and
  `evplan_ref.selector`) across every system and scope. Each `(system, selector)`
  gets a flat index `system_first_selector[system] + selector`.
- **Page to selectors**: walked from `plan->pages` (`clubd_plan_document`,
  `clubd_plan_texts`, `screenfile_glance_at`, `face_states_of`, `clubd_page_home`,
  and `evplan_selector_named`). Every page also watches `venue.people`,
  `people.owners`, and `screenbook.book`.
- **Page flags**: `CLUBD_PAGEWATCH_OUTSIDE_SYSTEM` (`face_is_system`),
  `CLUBD_PAGEWATCH_OUTSIDE_KEYS` (`face_is_keys`), and
  `CLUBD_PAGEWATCH_TIME_MINUTE` on every page (see table below).
- **Room**: fixed capacities inside `clubd_pagewatch`, held by `_Static_assert`
  and runtime checks. Any overflow leaves the watcher unsure so queries return
  `CLUBD_PAGEWATCH_CHANGED` (never `CLUBD_PAGEWATCH_SAME` by mistake).

## Incremental log catch-up via `evfollow`

- The caller owns both the `evfollow` handle and its buffer. `clubd_pagewatch_world`
  takes one pointer (`evfollow *follower`) instead of `(ports_kfs_t, name, buffer,
  buffer_bytes)` because the watcher does not open files by itself, holds no file
  port or path, and stays free of `ports_kfs_ops_t` callbacks.
- The follower buffer must be aligned to `CLUBD_PAGEWATCH_FOLLOW_ALIGN` (8 bytes)
  and hold `CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES`
  (`CLUB_GROUP_BYTES + EVFOLLOW_COMMIT_BYTES`, 4,194,344 bytes for club groups;
  at least `EVFOLLOW_MIN_BUFFER_BYTES`).
- On `clubd_pagewatch_init` (when `follower != NULL`) and after a restart or
  follower error, the watcher drains `follower` to the end and records
  `follow_place = evfollow_at(follower)`.
- On `clubd_pagewatch_sync`, when no system's number of events (`ports.events`) grew past
  `seen_seq` (and `follower` is still open at `follow_place`), no file call is
  made at all (0 `read_all`, 0 `read_at`, 0 bytes). Rights stand until something
  is new, and the mark of the system page is worked out again only when the request
  times, the days unread or the minute moved. `page_line_cost_test` holds the idle
  question under 12,000 instructions for a mark and 20,000 for a page (measured
  4,327 and 17,197).
- A beginning opens the follower with `evfollow_args.after` at the end of the log, so
  it reads the header and the last group and nothing else, and has marks of a new
  epoch: every page is looked at again once. Reading a whole log would hold the
  program for as long as the log is; a log of 623 MB took 5,981,679,380 instructions,
  the beginning at its end 4,943 and 464 bytes. The tables cost about 20 million
  instructions, once in a start.
- An exchange of the application (another `.so`, `lib/drv/rootswap`) is a new start: the
  host is opened again, `evhost_starts` goes up by one, and so the epoch in the upper 32
  bits of every mark rises. A mark from before the exchange is therefore never answered
  with `SAME`, however far the new application has counted (`file_line_test`,
  `rootswap_line_test`). After an exchange that goes back before it is settled, the old
  application has a new epoch too, and nobody was given a mark of the other one.
  `evhost_swap` is something else: it changes the application inside one start. Nothing
  calls it yet; the watcher begins again with it all the same.
- When K new events were committed, `clubd_pagewatch_sync` calls `evfollow_read`
  from `follow_place`, reading only the previous group check plus the new groups
  (O(K + last group), independent of log length N).
- Any `evfollow_read` result other than `EVFOLLOW_NONE` (`EVFOLLOW_TAKEN_BACK`,
  `EVFOLLOW_CORRUPT`, `EVFOLLOW_MISSING`, `EVFOLLOW_PLACE`, `EVFOLLOW_IO`,
  `EVFOLLOW_REFUSED`, or `EVFOLLOW_ARG`/`EVFOLLOW_CLOSED`/`EVFOLLOW_STOPPED`)
  marks the watcher unsure and gapped: `clubd_pagewatch_now` returns 0,
  `clubd_pagewatch_state` returns `CLUBD_PAGEWATCH_CHANGED` (never `SAME`), and
  the next `clubd_pagewatch_sync` rebuilds cleanly and drains the follower again.
  Note that `evfollow_read` with `stop == NULL` does not itself emit
  `EVFOLLOW_PLACE` (only `evfollow_open` with `from` and `evfollow_read` with a
  non-NULL `stop` do); a closed follower left after `EVFOLLOW_PLACE` or
  `EVFOLLOW_REFUSED` is rejected until reopened.

## Time-dependent pages

Every page drawn by `clubd_blocks_page` receives `page->as_of` (`As of HH:MM`,
`clubd_page_plan.c:325-326`, emitted by `blockpage_head.c:69-70` as `as_of` and
`again`), `page->now` (`YYYY-MM-DDTHH:MM`, `pageblocks_plan.c:96`, emitted by
`blockpage_own.c:179`), and `page->today` (07:00 club day, `pageblocks_plan.c:92`).
Because `as_of`, `again`, and `page.now` change every minute on all 17 pages,
and several pages also change content at arbitrary seconds or midnight, every
page carries `CLUBD_PAGEWATCH_TIME_MINUTE`. `clubd_pagewatch_state` asks for the
rights of the person each time, so `may_right.until_s` is checked against `now_s`.

| Page | What depends on the present time (content + header) | Fineness |
| --- | --- | --- |
| `/` (`tonight`) | `face_join_tonight` (`begun`, `wait_hours_count`, `wait_minutes_count`, `wait_days_count` at 00:00, `other_year`), `calendar.night`/`calendar.upcoming` (`start_utc`/`end_utc`/`running`/`from_before`/`near` 07:00 & 18:00/`week` Mon 07:00), `shifts.mine` (`start_utc`/`end_utc`), `posting.waiting_count` (`due_utc`, `start_utc`, `end_utc`, `paused_until_us`, `missed_limit_s`, `told_utc + POSTING_ALERT_NOT_SENT_S`), `as_of`/`page.now` | Second (events/shifts/posts), minute (`wait_*`, `as_of`, `page.now`), 00:00, 07:00, 18:00 |
| `/nights` (`nights`) | `calendar.upcoming` (`end_utc <= now_utc`, `running`, `from_before`, `near` 07:00 & 18:00, `week` Mon 07:00, `other_year` Jan 1 07:00), `calendar.line_up_due` (`start_utc <= now_utc + 7d`, `end_utc <= now_utc`), `month_emit` (`today_day` 07:00), `as_of`/`page.now` | Second (start/end/due), minute (`as_of`, `page.now`), 07:00, 18:00 |
| `/night/{night}` (`night`) | `calendar.night` (`over`: `end_utc <= now_utc`, `next_in_days_count` 07:00), `face_join_night_plan` (`other_year` 07:00), `shifts.mine` (`running`, `near`), `money.night` (`begun`, `over` 07:00, `left_out`), `as_of`/`page.now` | Second (`end_utc`, shifts), minute (`as_of`, `page.now`), 07:00 |
| `/shifts` (`shifts`) | `shifts.mine` (`running`: `start_utc <= now_utc < end_utc`, `near` 07:00 & 18:00, `lost_from` 07:00), `as_of`/`page.now` | Second (shift bounds), minute (`as_of`, `page.now`), 07:00, 18:00 |
| `/bar` (`bar`) | `as_of`/`again`/`page.now`, `page.today` (no content clock read) | Minute (`as_of`, `page.now`), 07:00 (`page.today`) |
| `/bar/group/{till}` (`group`) | `as_of`/`again`/`page.now`, `page.today` (no content clock read) | Minute (`as_of`, `page.now`), 07:00 (`page.today`) |
| `/bar/{till}` (`product`) | `as_of`/`again`/`page.now`, `page.today` (no content clock read) | Minute (`as_of`, `page.now`), 07:00 (`page.today`) |
| `/knowhow` (`knowhow`) | `knowhow_keep_read` (`today_day = eutime_local_day`, used by `knowhow_columns_page_other_year`), `as_of`/`page.now` | 00:00 local (Jan 1 `other_year`), minute (`as_of`, `page.now`) |
| `/knowhow/{line}` (`article`) | `knowhow_keep_read` computes `today_day` (not emitted by `knowhow_columns_put_page`), `as_of`/`page.now` | Minute (`as_of`, `page.now`), 07:00 (`page.today`) |
| `/posts` (`posts`) | `posting_view`/`post_known`/`goes_out`/`posting_sheets`/`posting_missed`/`posting_stops`/`posting_alerts_in_line` (`due_utc`, `event_start_utc`, `event_end_utc`, `paused_until_us`, `missed_limit_s`, `told_utc + POSTING_ALERT_NOT_SENT_S`, `leaves`, `other_year` 07:00), `as_of`/`page.now` | Second, minute (`as_of`, `page.now`), 07:00 |
| `/posts/{form}` (`post`) | Same posting checks plus `week_words` (`end_utc[i] < now_utc`) and `posting_stops_pause_left_s`, `other_year` 07:00, `as_of`/`page.now` | Second, minute (`as_of`, `page.now`), 07:00 |
| `/menu` (`menu`) | `as_of`/`again`/`page.now`, `page.today` (no content clock read) | Minute (`as_of`, `page.now`), 07:00 (`page.today`) |
| `/money` (`money`) | Default month + `face_collect_money` (`tonight = words_shown_day` for `costs_month_reckon` and `face_goods_month`), `as_of`/`page.now` | 07:00, minute (`as_of`, `page.now`) |
| `/money/{month}` (`money_month`) | `face_collect_money` (`tonight = words_shown_day` for `costs_month_reckon` and `face_goods_month`), `as_of`/`page.now` | 07:00, minute (`as_of`, `page.now`) |
| `/night/{night}/money` (`money_night`) | `view_money_sheet` (`begun`, `over` at 07:00 local), `plan_title` (`other_year` 07:00), `as_of`/`page.now` | 07:00, minute (`as_of`, `page.now`) |
| `/night/{night}/sold` (`sold_night`) | `plan_title` (`other_year` 07:00), `as_of`/`page.now` | 07:00, minute (`as_of`, `page.now`) |
| `/system` (`system`) | `clubd_figures` (UTC day `now_utc / 86400`, UTC hour `now_utc / 3600`), `clubd_figures_outside` (`silent_s` shown in minutes, `late_after_s` 1800/2700/5400/10800 s), `as_of`/`page.now` | Second (`late_after_s`), minute (`silent_s`, `as_of`, `page.now`), UTC hour, UTC day |

Note on rights and legacy home:
- `may_right_counts` (`lib/view/may/src/may_holds.c:10-11`) checks `now_s < right->until_s`
  at 1-second resolution whenever `need.kind == SCREENBLOCK_AREA`. Today no club page
  uses `SCREENBLOCK_AREA` and `clubd_page_rights` populates only `MAY_IS_ACTIVE` and
  `MAY_IS_OWNER` (no `rights[]`).
- Legacy `apps/club/clubd/clubd_page.c` (fallback `/` for unknown/viewer) reads
  `clubd_page_evening_over` (event `end_utc <= now_utc`), `words_shown_day` (07:00),
  `words_clock_text` (minute), and `may_asking.now_s` (`until_s`).

## Updates and queries

- `clubd_pagewatch_note(watch, system, kind, seq)`: O(selectors folded by kind)
  for each newly stored event. Updates `selector_touched[s]` and `page_touched[p]`
  using a monotonic 64-bit mark `(start_epoch << 32) | local_version`.
- `clubd_pagewatch_sync(watch, world)`: catches up incrementally via `evfollow`,
  makes zero file port calls when nothing new was committed, turns every follower
  fault into `CHANGED` with clean rebuild on the next sync, detects restarts, gaps,
  rollbacks, and `evhost_swap`, and refreshes `clubd_page_system_mark`,
  `clubd_page_store_mark`, `off_bits`/`press_bits`, and `now_utc`.
- `clubd_pagewatch_state(watch, ask)`: `const` O(1) idle check with no scan or
  allocation. Ignores layout query parameters, returns `CHANGED` for `?try=`,
  `GONE` for unknown/closed/invalid-date pages or revoked rights, and `CHANGED`
  whenever any check cannot be sure. When `ask->by_minute` is `false`, passing
  minutes do not trigger `CHANGED` even when `clubd_pagewatch_now` has moved
  forward; events, configuration, rights, the system and key-store marks, and
  the 07:00 club day still do. When `ask->by_minute` is `true`, minute
  boundaries also trigger `CHANGED` on pages carrying
  `CLUBD_PAGEWATCH_TIME_MINUTE`.
- `/system` shows figures that every request of anybody moves. The system mark is
  therefore read once in a minute, and with `by_minute` false the events of a page
  with a system block wait for that same moment: such a page is `CHANGED` at most
  once a minute. Configuration, rights and a new start are not held back, and an
  ordinary look always reads the newest figures. `clubd_pagewatch_tells_late` is
  that same rule for the head of a page: `"late":true`, whatever its address is.

## Known limits

- `TIME_MINUTE` catches changes on minute boundaries; exact sub-minute transitions
  (`start_utc`, `end_utc`, `due_utc`, `paused_until_us`, `late_after_s`,
  `may_right.until_s`) inside the same clock minute are seen at the next minute tick.
