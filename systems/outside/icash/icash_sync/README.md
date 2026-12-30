# outside.icash sync

The sync module of the `icash` subsystem of Outside (T672a; `plan/wave5/port.md` 4.1 shape F, 4.7 and the T672a row;
rulings T1, T3, T4, D14, D39, D40, BG). It is the old `icashsync` (pick, react, ended, group hub) as one pure module: it
chooses the next call on each `clock.tick`, emits `icash.started` with its `outcall.want`, ends the call on its
`outcall.done` with `icash.ended` (and the result of a write as `pos.change_done`, `pos.change_refused`,
`pos.category_done` or `pos.category_refused`), turns an `icash.listed` page into `icash.queued`, answers a routed
refusal of its own write result with `icash.unsure`, and voids an open receipt that is gone from iCash (below). Everything else happens in the folds of its own records. Since
F515 it also runs Trade's backfill of past nights (`mix.backfill_wanted`, see "The backfill").

| Part | Content |
|---|---|
| module | `icash.sync`; descriptor `icash_sync_module`; C prefix `icash_sync` |
| selector | `icash.sync` (`icash_sync_sync`, 21,416 bytes: 4,536 of the live sync, the absent receipts at 4,536 and the backfill's 16,432 at 4,928, the unanswered adds' 48 at 21,360, the count of late reads at 21,408), the one member of `icash_sync_state`; scratch 21,480 (a copy of the selector and the head, P748) |
| handlers | `clock.tick` → `icash.started` + `outcall.want`, or `icash.ended` (give-up); `outcall.done` → result (at most one) or `money.sales_put_receipt` (a receipt gone from iCash) + `icash.ended`; `icash.listed` → `icash.queued` (nothing for the backfill listing); `rt.step_refused` → `icash.unsure`; each of these and `rt.started`, `icash.pull_again`, the slot `sync.run_wanted` and seven foreign facts (with `mix.backfill_wanted`) → at most one `clock.wake` (P748) |
| folds | `icash.started`, `icash.ended`, `icash.queued`, `icash.listed`, `icash.unsure`, `icash.refusal_text`, `icash.pull_again`, `clock.tick`, `clock.wake`, `rt.started`, the slot `sync.run_wanted`, and `pos.change_done`, `pos.change_refused`, `pos.category_done`, `pos.category_refused` (the book, D40), and `mix.backfill_wanted` for the backfill (16 rows; `icash.listed` also feeds the backfill) |
| reads | `icash.sync`, `outside.money`, `outside.venue` |
| slot | `sync.run_wanted` (fold only; the binding is T676b's) |

## A call's life (shape F)

A tick of known time (`time_us` at least one second) with no open call, no retry or config count left, picks one call
and emits `icash.started` and `outcall.want` (service 1, one attempt; a read 5 s, every third try after two late ones 15 s for a listing and 10 s for a single receipt, see `shared/outside_patience`; a write 10 s). The fold of
`icash.started` opens the call and sets the give-up count to 60; a started for an open call, for the last call's number
or of an unknown operation changes nothing. The call number goes up by one and wraps to 1.

`outcall.done` answers the open call only when its service, call and operation match; any other done changes nothing
(T4). Its outcome above `LOST` (10) is handled as `UNKNOWN` (T3: `an_outcome_this_module_does_not_know_is_handled_as_unknown`).
The result of a write is emitted before `icash.ended`; the fold of `icash.ended` closes the call and does the rest.
`rt.started` keeps the open call, the book and the absent table and clears the rest (D14); the call then ends either by its done
(`UNKNOWN` from the host for a call in flight at a restart, or `LOST`) or by the give-up of 60 s, which a tick emits as
`icash.ended` with note `GIVEN_UP` and outcome `TIMEOUT`.

| Outcome (4.7) | Reads (`ITEMS`, `COMPLETED`, `DELETED`, `OPEN`, `GROUPS`) | `RECEIPT` | `ADD` | `UPDATE`, `GROUP_UPDATE` | `GROUP_ADD` |
|---|---|---|---|---|---|
| `OK` | advance the listing | detail kept | `pos.change_done` | `pos.change_done` / `pos.category_done` | `pos.category_done` |
| `REFUSED` with a refusal answer | retry | head attempt | `pos.change_refused` with the reason of `icash.refusal_text` | `..._refused` | `pos.category_refused` |
| `TIMEOUT`, `UNREACHABLE`, `BAD_ANSWER`, `TOO_LARGE`, `UNKNOWN`, `LOST`, give-up | retry, doubling 60 to 900 | retry; unreadable answers count a head attempt (3) | retry and `pull_before_push`: list items before any push; the add itself waits (below) | retry | retry and `groups_before_push`; the add itself waits (below) |
| `LIMITED` | retry 10 doubling to 900, or `Retry-After` up to 3,600 | detail pause (`Retry-After`, else the window or 600) | same as reads | same | same |
| `NOT_CONFIGURED`, a build refusal | config count 900 | same | same (a stale push is noted `STALE`) | same | same |

`icash.pull_again` (the parse module's "again") asks the listing once more: `ITEMS` and `GROUPS` the pull, `COMPLETED`
the pass, `DELETED` and `OPEN` their side passes, and `RECEIPT` puts the receipt back in the queue.

## A receipts pass of many pages

A completed listing is asked oldest first. A full page is followed by a page that starts one second before its last
receipt (`pass_from_utc`, `ICASH_ARG_GO_ON`), so rows with the same time are listed again and dropped by their receipt
number. Rows are counted (`pass_offset`) only while that would not move forward: a page within one second, or a page
that went back in time (`ICASH_DONE_UNSORTED`), after which the rest of the pass is counted.

- A pass ends after 20 pages (`ICASH_LIST_PASS_PAGES`). Its mark then goes only up to where the next page would start, so
  the next pass goes on from there; after an end it goes to the listing time less `ICASH_COMPLETE_LAG_S`, as before.
- The mark does not move when the queue had no room for every receipt of the pass (`pass_overflow`) or when rows went
  back in time after the pass had gone on. The next pass then starts at the old mark.
- iCash filters by its local time. When the clocks go back, 03:00 to 04:00 comes twice, and a start in the first one
  would leave out receipts of the second, so a pass (and the deleted list) starts an hour earlier there. Pages
  inside a pass keep their start, or the pass would not move forward.
- Money is told the mark only with the queue empty, so a crash at any point lists the receipts not yet stored again.
- More than 2,000 receipts within one second cannot be passed; `sync.status` keeps saying the list is incomplete.

## An add without an answer

`ADD` and `GROUP_ADD` are not deduplicated by iCash, and a listing may show an added item late. So an add whose outcome is
unknown (the row above, or `icash.unsure` after a crash) is sent again only after two complete listings without it, the
second ending at least 300 seconds after the first (`ICASH_SYNC_ADD_APART_S`). `icash_sync_doubts.c` folds this into one
`icash_sync_doubt` for items and one for categories; they follow the fields that `rt.started` clears, so a restart keeps
the wait.

- A listing counts only when it is whole (`icash_list_whole`): iCash gave a total, every row was read, in id order when it
  has more than one page, and they add up to the total. One cut at its limit (8 pages of items, 2 of categories) never is. Three of them in a row end the wait without a second send.
- `sync.run_wanted` may start a listing, but the 300 seconds are measured between listings, so it cannot shorten the wait.
- An add that a listing shows is bound by Money as before, and the wait ends with the change.
- A second unanswered send waits the same way. After two more listings without the item nothing is sent a third time.
- While one add waits, updates go on; other new adds of the same kind wait behind it. A new revision of the waiting change
  waits on. After the stop, a new revision starts again with a first send.

The tick tells Money and the owner, one event a tick, before it picks a call: `pos.change_held` or `pos.category_held`
once for each revision ("iCash didn't answer"), and at the end `pos.change_refused` or `pos.category_refused` with the
reason together with one `notify.raise` (`NOTIFY_KIND_POS_UNCONFIRMED`), which says to look
in iCash and, if it is missing, ask for it again. The change has then failed, so only a person can send it again, and the
adds that waited behind it go on. `tests/icash_sync_doubt_test.c` has a test for
each rule; `tools/e2e/app/tests/new_icash_wait_test.c` and `new_icash_crash_test.c` run them in the whole app.

## Receipts gone from iCash

The open listing queues the receipts that `outside.money` holds as open and that are no longer in iCash's open list
(`icash.queued` with listing `OPEN`). iCash answers "no such operation" for some of them: the parse module ends the
`RECEIPT` call `OK` with `done.status` 0, `done.skipped` 1 and `done.flags` `ICASH_SYNC_NO_SUCH_RECEIPT` (the value of
`ICASH_DONE_NO_SUCH`, 8, a bit of its own that no other answer sets). Only such an answer is an absent answer: a receipt the parser
read but could not keep (bad data, a bad row, another id, an unknown status) also ends with status 0 and skipped 1, but
with `flags` 0, and counts nothing. Records written before the mark existed have `flags` 0 too, so a replay of an older
log counts no row. A receipt is settled as void only after three absent answers whose first and last are at least two
hours apart (`ICASH_ABSENT_ANSWERS`, `ICASH_ABSENT_SPAN_S`; the table and its rows are the helper `icash_absent`).

| Record | Effect on the absent table (`icash_absent`: 16 rows of receipt, count, first and last time; `next`) |
|---|---|
| `icash.queued` of `OPEN` | a row for each id that is now in the queue; a known id keeps its row; a full table takes a free row, then a row with count 0, then the next counted row round robin (so a new uncounted row is the first to go again) |
| `icash.ended` `RECEIPT`, an absent answer | the row of `arg.item_id` counts one more and its last time is the head time; the first time is set by the first answer and again by an answer whose time is before the last time |
| `icash.ended` `RECEIPT`, done status `VOID` with skipped above 0 | the row is dropped and the receipt is marked `VOID` in the fetched ring (a confirmed void, below) |
| `icash.ended` `RECEIPT`, any other success | the row is dropped (the receipt was read, or the parser could not keep it) |
| `icash.ended` `RECEIPT`, done status `OPEN` with the no-such mark | the row is given up (below) and the receipt is kept as `VOID` in the fetched ring |
| `icash.ended` `RECEIPT`, any failure | the row's count and times are cleared, its puts kept |
| `icash.listed` (any listing, the backfill's included) | the rows of the listed ids are dropped (the receipt is back) |
| `rt.started` | nothing: the table survives a restart |

The clock is the head time. A clock that goes back (an answer before the row's last time) is not due at that answer and
restarts the two hours from it, so a backward step never shortens the span; the count is kept. A clock that jumps
forward cannot be told from time that passed: the three answers still have to come from separate fetches.

The handler of `outcall.done` decides, for an absent answer to the open `RECEIPT` call whose row then has three answers
over two hours (and whose time is not before the row's last time), by the receipt `outside.money` holds:

| Money holds it | Handler |
|---|---|
| open | emits `money.sales_put_receipt` with status `VOID` (the fields of the deleted pass: receipt, night, register and kind of the receipt Money holds, no amounts) and ends the call unchanged, so the row keeps counting |
| open, and the row has had `ICASH_ABSENT_PUTS` (5) due answers already | puts nothing and ends the call with `done.status` `OPEN`: the void is given up |
| `VOID`, and the row had three answers before (a void was put) | ends the call with `done.status` `VOID` instead of 0: the void is confirmed |
| anything else, or nothing | ends the call unchanged |

Money's answer to the put comes back only as its receipt: `money.sales_rejected` is not routed to Outside. If Money
accepted the void, it holds the receipt as `VOID`; each sorted open listing then also queues the receipts of rows with
three answers that Money holds as `VOID`, and the next absent answer for one of them confirms the void. The fold of that
`icash.ended` drops the row and marks the receipt `VOID` in the fetched ring, so a later completed listing fetches it
again; `outside.status` counts only these confirmed ends. If Money refused the void, it still holds the receipt open,
the row still counts, and each later open pass fetches it again and puts the void again (`icash_sync_needs_fetch` for an
open receipt with a counted row), five puts in all. The next absent answer gives the receipt up: it is not fetched again
by the open passes, and `outside.status` counts it once as "void refused". The row holds over a restart until iCash lists
the receipt again, which drops it, so the rules start anew. A receipt read, confirmed void or skipped after three failed fetches is not fetched
again, as before. After a void, the receipt comes back through the normal passes: the open listing puts it open again,
the completed listing queues it.

## The book (D40)

The fold of the module's own `pos.change_done`, `pos.change_refused`, `pos.category_done` or `pos.category_refused`
records its head seq, change and operation in a ring of 8 (`the_book_remembers_the_seq_of_its_own_pos_change_done`). A
routed `rt.step_refused` from this system whose `origin_seq` is an open book entry of a write makes the module emit
`icash.unsure`; its fold closes the entry and fails the operation as `UNKNOWN`: an `ADD` sets `pull_before_push`, an
`UPDATE` retries (`a_refusal_routed_back_is_answered`, both cases).

## Times in the state (4.7, D39)

Every old `*_utc` field is a count of seconds or a data time. Counts are `left_s[9]`: a fold sets one and marks it
fresh, the next tick does not lower a fresh count, and each later tick lowers it by `1 + missed`. So a deadline is at
most one second late and never early, and a period set outside a tick starts at the next tick (the scenes' gaps are the
old ones plus one second).

| Count | Old field | Set by | Value |
|---|---|---|---|
| `CALL` | `started_utc` + `ICASH_GIVE_UP_S` | `icash.started` | 60 (the give-up) |
| `RETRY` | `retry_at_utc` | `icash.ended` failure | 60 doubling to 900; limited 10 doubling to 900 or `Retry-After` ≤ 3,600 |
| `CONFIG` | `config_retry_utc` | `NOT_CONFIGURED` or a build refusal | 900 |
| `PAUSE` | detail pause | limited `RECEIPT` | `Retry-After`, else the detail window left or 600 |
| `PULL` | `pull_started_utc`, `ICASH_CATALOG_S` | end of a pull | 600 |
| `PASS_RUNNING` | `pass_started_utc`, `ICASH_RECEIPTS_RUNNING_S` | end of a pass | 120 |
| `PASS_IDLE` | `pass_started_utc`, `ICASH_RECEIPTS_IDLE_S` | end of a pass | 900 |
| `DELETED` | `deleted_started_utc`, `ICASH_SIDE_PASS_S` | end of the deleted pass | 600 |
| `OPEN` | `open_started_utc`, `ICASH_SIDE_PASS_S` | end of the open pass | 600 |

| Data time | Meaning |
|---|---|
| `pass_from_utc`, `mark_utc`, `newest_utc` | the receipts window, with `ICASH_OVERLAP_S`, `ICASH_COMPLETE_LAG_S`, `ICASH_ACTIVE_S` |
| `deleted_from_utc` | the deleted window, `ICASH_DELETED_WINDOW_S` |
| `detail_window_utc` | the detail window, `ICASH_DETAIL_WINDOW_S` |
| `pass_listed_utc` | the reference time of the pass, from the tick step that chose it |
| `last_ok_utc`, `last_failure_utc` | head times of the last `icash.ended` of each kind; not stamped when the time is unknown |
| `icash_arg.now_utc` | the pull's reference time, data sent (with the event lead and tail of the venue calendar) |

Calls start only in ticks of known time, a tick starts at most one call, and no started time is held, so the old clock-back
guard of the call (`ICASH_CLOCK_BACK_S`) is gone.

## Choices

- `icash.listed` carries flags and `prev_id`; a malformed listing is dropped with no output.
- `icash.counts` and `sync_requested` are replaced by the slot `sync.run_wanted`: it asks every listing again and
  clears the config count and, unless limited, the retry count and streak.
- The reason of a refusal is `icash.refusal_text` of the open call (ruling BG); without one the reason is empty.
- `pulled` replaces `pull_done_utc`; `retry_set` and `config_set` say whether those counts are running.
- A `RECEIPT` that comes back with "again" is queued again.
- `LOGGED_IN` and `SESSION_LOST` count as relogins (more than 3 fail as `UNAUTHORIZED`), but not a `SESSION_LOST` with the
  done flag `LOGIN_ASKED`: that is the request module asking for a login it has not made yet, and a failed login never
  counted in the old module (F1 of T677a). A relogin loop counts once per lost session here, twice in the old module.

## The backfill (F515)

Trade's `sales.backfill` emits `mix.backfill_wanted` (`from_night`, `to_night`), routed to Outside. Its fold sets the
window in `backfill`: `from_utc` the start of `from_night` and `until_utc` the start of the night after `to_night`
(`eutime_night_start_utc`, offset 7,200 with the EU summer rule); a reversed request, nights outside Mix's range or more
than 92 nights (`ICASH_BACKFILL_NIGHTS_MAX`) change nothing. A new request replaces the old one: offset, queue and
the counters `listed`, `fetched`, `dropped` and `asked` start again and the listing runs (`listing` 1).

- Live calls always win (the lead's F515 ruling). The pick takes backfill work only when nothing live runs or is due
  (`pick_running` and `pick_due` choose nothing), no live listing or detail is open (`icash_sync_live_open`: no pull,
  receipts pass, deleted or open listing active and the live detail queue empty, even while its budget or pause holds
  it), the usual gates are open (no call open, no retry count left, so no live `Retry-After` or back-off, and no config
  count), the detail pause (`left_s[PAUSE]`) is over, no event runs (`icash_sync_running`) and the backfill's own pace
  (`pace_s`) is over. At most one backfill call per 6 s (600 an hour, against iCash's budget of about 900 detail calls
  an hour for the live sync); a live call that falls due during the pace starts at once. It then asks `LINES` (12) for the
  head of the backfill queue, else, while the listing runs and the queue has room for a page of 100, the next page of
  `BACKFILL` (11): `from_utc`, `mark_utc` = `until_utc` - 1 (the request's upper bound is inclusive), `offset`. The call
  takes the next call number like every other.
- `icash.started` of 11 or 12 counts `asked` and sets the pace to 6 s (`ICASH_BACKFILL_PACE_S`), fresh: like the
  counts, the next tick does not lower it, later ticks lower it by their step.
- `icash.listed` with listing 3 (`BACKFILL`), while that very page is open, pushes its ids onto the backfill queue of
  4,096 (`queue`, `queue_head`, `queue_len`), each once; ids that find it full count in `dropped`. It emits no
  `icash.queued`, and the live queue and Money's sales are never touched.
- `icash.ended` of 11 or 12 closes the call but touches only `backfill`, never the live retry count, streaks,
  `last_ok_utc`, `last_failure_utc`, relogins or the config count. `OK` of the open page moves the offset by its rows,
  or ends the listing on the last page; `OK` of the head's lines pops it and counts `fetched`. `LIMITED` waits its
  `Retry-After` (at most 3,600) or 600; `NOT_CONFIGURED` waits 900; any other failure raises the backfill's own streak
  and waits 60 doubling to 900; an unreadable answer (refused, bad, too large) of the open page or head counts an
  attempt, and the third ends the listing or drops the head (`dropped`). `SESSION_LOST` or `LOGGED_IN` never moves the
  offset or the queue: with `LOGIN_ASKED` it changes nothing (the call is asked again after the pace), without it the
  backfill's streak and back-off grow but no attempt is counted (the live relogin count is not touched).
- The tick lowers the pace like a count; `rt.started` keeps `backfill` whole, so a restart resumes where it stopped (the
  open call ends by its done or give-up as any other).
- Need: with backfill work and nothing live open, the larger of the pace, the detail pause and, while an event runs, 300 s
  (`ICASH_BACKFILL_EVENT_S`); 1 while the pace is fresh. `mix.backfill_wanted` has a handler whose only emit is a
  wake of 1.

Departures from the plan, each on purpose:

- A new request keeps `pace_s`, `pace_fresh` and `streak`, so a request cannot skip a `Retry-After` or a back-off.
- Three unreadable answers of a listing page end the listing pass (the plan only named the lines head): skipping a page
  could lose receipts quietly, ending shows in the counters, and a new request starts over.
- The detail pause also holds the backfill: when iCash has limited `get-operation`, the backfill's `LINES` wait too.
- Only the open call's page or head is acted on (the window, `mark_utc` and offset, or the head id, must match), so a
  replaced request's late answer changes nothing but the pace and streak.
- `outside_status` still counts operations 1 to 10 only: the backfill's calls are not live sync and stay out of its
  status counts; Trade shows the backfill's progress.

## Unknown operations (F514a)

The known operations are 1 (`ITEMS`) to 12 (`LINES`). A newer build may add one, and after a rollback this build meets
its records in the log. Replay checks a record's layout, not its ranges, so an `icash.*` record with an operation above
12 reaches the folds (a build before F515 ignored 11 and 12 the same way, which F514a proved).
`tests/icash_sync_unknown_op_test.c` pins that this module ignores it: a replayed `icash.started`, `icash.ended`,
`icash.unsure` or `icash.pull_again` with operation 13, 14, 255 or 65,535 leaves `icash.sync` byte for byte as it
was, idle or with a call open, and an `outcall.done` of such an operation
emits nothing. One rule binds the newer build: `icash.ended` is matched by call number alone, so a call of a new
operation must never take the number of a call that is open.

## Old cases with no counterpart

| Old case | Why |
|---|---|
| `counts_are_copied`, `counts_are_sent_only_when_they_change`, `the_counts_include_category_changes` | the status module reads `outside.money` |
| `rejections_are_counted_and_saturate` | a malformed record is not folded (the kit refuses it) |
| `a_listing_of_another_version_is_ignored` | records have no version |
| `an_expired_session_logs_in_again_and_repeats_the_call` | login is the request module's |
| `an_add_that_timed_out_but_landed_is_bound_by_the_pull_first` | binding is the parse module's and Money's; `pull_before_push` is tested here |
| `a_replay_of_the_log_rebuilds...` | `refold_gives_the_same_state` |
| `the_types_are...`, `the_reactor...`, `a_tick_fans_out...`, `the_adapter_names...` | hub layout; `selector_sizes_and_offsets_are_pinned` and the declaration tests |
| `three_hundred_receipts_are_read_once_each_under_every_limit` | parse and listing modules |
| `a_cold_start_still_fills_products...`, `a_second_pull_changes_nothing...` | group hub; parse module |

## The wake (P748, `perf-ticks.md` K)

`icash_sync_need(sync, money, venue, time)` is the need of the tick's choice (`icash_sync_pick`): none without
`icash.sync`; 1 while a count is fresh; while a call is open the give-up count (`left_s[CALL]`, at least 1); 60 seconds
for an unknown time; else, when there is work, the larger of the gate (`left_s[RETRY]`, and `left_s[CONFIG]` while not
configured) and the work, at least 1; none without work. The backfill's work (see "The backfill") joins the least.
The work is 0 while a listing is open or a write waits in
`outside.money` (a category or a push the pick would take), else the least of the detail queue (`left_s[PAUSE]`, and
the end of the detail window, a data time, once the budget of 900 is spent), the pull, the receipts pass and the
deleted and open passes (each 0 when wanted, else its count). The pass waits `left_s[PASS_RUNNING]` while the venue
runs, else the lesser of `left_s[PASS_IDLE]` and the larger of `left_s[PASS_RUNNING]` and the time until the next
published event of the next hour comes within `ICASH_RUNNING_LEAD_S` (a data time). The calendar rules are the helper
`icash_running` and the wait arithmetic (and the back-off doubling) the helper `icash_wait`. The probe is
`icash_sync_clock_probe` on `icash.sync`, `wake_s`.

- A tick posts the need of the state after its own fold, its `icash.started` or its give-up `icash.ended`.
- `outcall.done`, `icash.listed`, the refusal, `rt.started` and `icash.pull_again` post the need of the state after
  their records, only below the pending wake (M9).
- The slot `sync.run_wanted` (BK4) and the facts that can make work due sooner (ruling BM1: `pos.group_set`,
  `pos.change_set`, `pos.category_set`, `pos.category_change_set`, `pos.category_applied`, `calendar.event_set`) have
  a handler whose only emit is a wake of 1. The facts that only take work away (applied, failed, named, gone and
  dropped changes and groups, items, sales, `calendar.event_removed`) are not handled: a pending wake can then be
  early, never late.

## Files

| File | Content |
|---|---|
| `icash_sync.h` | the module and the selectors (the state and its constants are in the helper `../icash_sync_next`) |
| `src/icash_sync_glue.c`, `.h` | declarations, thunks, emits |
| `src/icash_sync_tick.c` | the tick handler (the choice of the next call is in `../icash_sync_next`) |
| `src/icash_sync_done.c`, `_listed.c`, `_refused.c` | the other handlers |
| `src/icash_sync_fold_call.c`, `_fold_marks.c` | the folds |
| `src/icash_sync_succeed.c`, `_fail.c` | the ended fold by outcome |
| `src/icash_sync_part.h` | what the files of the module share |
| `src/icash_sync_absent.c` | which records move the absent table (`icash_absent`) and when a receipt is gone from iCash (the void itself is in `_done.c`) |
| `src/icash_sync_wake.c`, `_lift.c` | the wakes after each step, the wake-only handlers (the need is in `../icash_sync_next`) |
| `src/icash_sync_backfill.c`, `_backfill_end.c` | the backfill's request and current call; its `icash.ended` (the state and the pure rules are the helper `../icash_backfill`, which keeps this package under the 2,000-line limit) |
| `tests/icash_sync_bench*.c`, `.h` | the kit bench, records, Money and venue fixtures, the scene host |
| `tests/icash_sync_*_test.c` | 24 test files, 283 tests (`icash_sync_gone_test.c`: the receipts gone from iCash; `icash_sync_lift_test.c`: every linked input, stepped as a stored record, asks a wake in a second; `_backfill_test.c` the backfill folds, `_backfill_pick_test.c` its pick and need) |
| `tests/icash_sync_fuzz*.c`, `.h` | `icash_sync_fuzz`: a raw state, up to 12 stored records with extreme fields (some tied to the state's call, operation, book or change) through every fold row, then one tick, done, listing or routed refusal to its handler, each fold and the outputs checked against independent models (`_fuzz_backfill.c` models the backfill rows and its pick, `_fuzz_doubt.c` the unanswered adds and what the tick says of them); `tests/seeds/` holds one input for each case of an unanswered add |

The fuzz calls the handlers through a small host of its own (the view's three reads over an empty or a seeded world, an
`ev_out` that holds the handler to its emit table and checks each output's layout and values), because a kit step sums
the 770 KB of `outside.money` and `outside.venue` twice and would take the run past ten minutes; the kit path is the
directed tests'.
