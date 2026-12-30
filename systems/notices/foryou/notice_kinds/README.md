# systems/notices/foryou/notice_kinds

The table of all 45 notice kinds of the factory. Pure constant data and lookup by number; no state, no clock, no text of a single notice, no sending.

Types come from `lib/ds/noticerule`, `lib/ds/noticeladder`, and `lib/mod/notice/catalog`. Kind numbers only grow and are never used again. Gaps (8, 9, 16, 17, 39) are unused and lookup returns `NULL` for 0, gaps, and numbers above 50.

## Limits and refusals

- `NOTICE_KINDS_COUNT`: 45 rows, highest number `NOTICE_KINDS_HIGHEST`: 50.
- `NOTICE_KINDS_SILENCE_MOST`: 120 bytes for the "if you do nothing" sentence.
- `NOTICE_CHOICES_MOST`: 5 answer words per row (from `lib/mod/notice/catalog`).
- `notice_kinds_by_number(number)` returns `NULL` for any unknown number.
- `notice_kinds_all(&count)` returns the constant table and sets `count` when non-null.
- `notice_kinds_row_ok(row)` returns `false` for `NULL`, number 0, missing or empty `name`, missing or unknown addressee (`first`), missing or unknown action, bad ladder (`noticeladder_row_ok`), first step not matching `ladder.steps[0]`, unknown `may_claim` fact bits, unknown sign-in way, unknown `opens`, `door`, or `section`, wrong `answers.count` or missing/extra answer words, `door == none` with answers, `door == notice` without answers, `may_propose` without `has_end` or `door == notice`, `action == none` with a door or sound, or missing/overlong `silence` sentence.
- **R4:** `_Static_assert` checks each `FIRST_*`, `ACTION_*`, and `silence_*` definition (addressee, action or `none`, and silence sentence of 1 to 120 bytes); runtime tests check the rows in `notice_kinds_rows`.

## Does not do

Does not build the words of a single notice, keep entries, decide answers, schedule escalations, or send messages.

## End, proposal, and the sentence

- **End** "yes": the wait can end by itself, at the time the sender gives. "no": it lasts until the thing is answered or gone. `agent_question` stands for all questions of agents: some end, some wait for ever, and the question says which.
- **Proposal** "yes": the sender may name an answer that silence takes at the end (`noticerule_silence`). Without a proposal the end changes nothing here.
- For the kinds with the door `request`, the area of requests decides what the end means (`lib/ds/askbook`).
- A sentence of a row with an end never says "until" or that it stays or waits here; one without an end names no time; one with a proposal says that the proposal is taken. The test knows these by a list of words, so a new way to say it needs a reader.

## Table

| Number | Name | First | Ladder | Action | Sound | Sign-in | At once | Opens | Door | Answers | End | Proposal | Section | If you do nothing |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | `live_only_for_you` | person | person | open | - | own | yes | application | request | to more people; send back; ask | no | no | live | Nobody else gets it. It stays here until you answer. |
| 2 | `ready_for_review` | person | person | open | - | own | yes | question | request | approve; send back; ask | no | no | ready | It stays here until you answer. |
| 3 | `examples_to_confirm` | person | person | open | - | own | yes | question | request | confirm; send back; ask | yes | no | needs_you | After one day the work goes on and the examples stay marked "not confirmed". |
| 4 | `mockups_to_look_at` | person | person | open | - | own | yes | question | request | look | yes | no | needs_you | After one day the first proposal is built and marked "nobody has looked"; the report has it under "decided without you". |
| 5 | `priority_set` | person | person | none | - | own | no | item | none | - | no | no | plan | The priority stays as the agent set it unless you change it. |
| 6 | `agent_question` | person | person | open | - | own | no | question | request | - | yes | no | needs_you | The question itself says what happens without an answer, and when. |
| 7 | `irreversible_waits` | person | person (30), owners | answer | no_undo | touch | no | act | notice | yes; no | no | no | needs_you | Nothing happens. It stays here until a person decides with a touch. |
| 10 | `limit_used_too_fast` | person | person | answer | - | own | no | account | notice | slow down; let it run | yes | yes | figures | At the end of the wait the account is slowed down, as proposed. |
| 11 | `limit_used_too_slowly` | person | person | answer | - | own | no | account | notice | give work; leave it | yes | yes | figures | At the end of the wait the proposed answer is taken. Without one the unused share stays free. |
| 12 | `limit_used_up` | person | person | none | - | own | yes | account | none | - | yes | no | figures | Work waits or moves elsewhere. It goes on when the account answers again. |
| 13 | `limit_empty_early` | lead | lead (30), person | answer | - | own | no | account | notice | less work; wait | yes | yes | figures | At the end of the wait the proposed answer is taken. Without one the work waits for the reset. |
| 14 | `reset_unused` | lead | lead (30), person | answer | - | own | no | account | notice | use it; let it end | yes | no | figures | The granted reset ends unused. |
| 15 | `money_limit_reached` | lead | lead (30), person | answer | - | own | no | account | notice | new limit; stop | no | no | figures | Spending stays stopped. Silence never raises a money limit. |
| 18 | `release_stopped` | owners | owners | answer | users_hurt | own | no | item | notice | look; again; give up | no | no | failed | The release stays stopped until an owner answers. |
| 19 | `rollback_failed` | owners | owners | answer | users_hurt, standstill | own | no | item | notice | look; repair | no | no | failed | The failed change stays in place until an owner acts. |
| 20 | `machine_lost` | lead | lead (30), owners | look | - | own | no | machine | none | - | no | no | figures | Work runs on other machines while this one stays absent. |
| 21 | `single_copy_left` | lead | lead (30), owners | look | - | own | no | machine | none | - | no | no | figures | Only one copy stays available until another copy is back. |
| 22 | `disk_fills` | lead | lead (30), owners | answer | - | own | no | machine | notice | make room; leave it | yes | no | figures | The disk keeps filling and jobs there may fail. |
| 23 | `machine_heat` | lead | lead (30), owners | answer | - | own | no | machine | notice | cool; leave it | yes | no | figures | The machine keeps running hot and may slow down or stop. |
| 24 | `disk_wears_out` | lead | lead (30), owners | answer | - | own | no | machine | notice | replace; leave it | yes | no | figures | The worn disk stays in use and may fail without warning. |
| 25 | `build_slower` | lead | lead (30), owners | look | - | own | no | machine | none | - | no | no | figures | Builds keep taking longer until someone looks into it. |
| 26 | `machine_doubted` | lead | lead (30), owners | look | - | own | no | machine | none | - | no | no | figures | Results from this machine stay doubted until it is checked. |
| 27 | `capacity_short` | lead | lead (30), owners | look | - | own | no | none | none | - | no | no | plan | Planned work may wait once machines fill up. |
| 28 | `piece_over_price` | lead | lead (30), owners | answer | - | own | no | item | notice | stop; new price | no | no | plan | It waits here. Silence never approves a new price. |
| 29 | `usage_proposal` | lead | lead (30), owners | answer | - | own | no | none | notice | yes; no | yes | no | plan | The proposal is not applied. Silence never says yes to it. |
| 30 | `act_unknown_end` | lead | lead (30), owners | answer | - | own | no | run | notice | it happened; do it again; leave it | no | no | needs_you | Nothing is retried by itself. It stays here until answered. |
| 31 | `nothing_lands` | lead | lead (30), owners | look | standstill | own | no | none | none | - | no | no | failed | Waiting work stays queued until landings resume. |
| 32 | `event_set_aside` | lead | lead (30), owners | answer | - | own | no | run | notice | it happened; do it again; leave it | no | no | failed | The event stays set aside and is not run again by itself. |
| 33 | `key_misused` | owners | owners | look | users_hurt | own | no | act | none | - | no | no | failed | The alert stays open until an owner checks the key. |
| 34 | `key_to_replace` | lead | lead (30), owners | answer | - | own | no | act | notice | replace; later | yes | no | figures | The old key stays in use. Silence never replaces it. |
| 35 | `server_silent` | owners | owners | look | users_hurt, standstill | own | no | none | none | - | no | no | failed | The server remains unreachable until an owner restores it. |
| 36 | `copy_too_old` | lead | lead (30), owners | look | - | own | no | machine | none | - | no | no | figures | The copy falls further behind until syncing resumes. |
| 37 | `command_stuck` | agent | agent (10), lead (30), owners | answer | - | own | no | run | notice | stop it; let it run | yes | yes | failed | At the end of the wait the proposed answer is taken. Without one the command keeps running. |
| 38 | `asks_same_again` | agent | agent (10), lead (30), owners | answer | - | own | no | run | notice | stop it; let it run | yes | yes | failed | At the end of the wait the proposed answer is taken. Without one the run keeps asking the same. |
| 40 | `done` | person | person | none | - | own | no | item | none | - | no | no | ready | Nothing is needed. The finished work stays in the list. |
| 41 | `went_live` | person | person | none | - | own | no | item | none | - | no | no | live | Nothing is needed. The change is live for everyone. |
| 42 | `failed_handled` | owners | owners | none | - | own | no | item | none | - | no | no | failed | Nothing is needed. The planned fix continues on its own. |
| 43 | `explorer_find` | owners | owners | none | - | own | no | none | none | - | no | no | finds | Nothing is needed. The find stays in the report. |
| 44 | `oddity_investigated` | owners | owners | none | - | own | no | none | none | - | no | no | finds | Nothing is needed. The check continues on its own. |
| 45 | `watcher_silent` | lead | lead (30), owners | look | - | own | no | none | none | - | no | no | failed | Checks from that watcher stay unknown until it reports. |
| 46 | `list_full` | lead | lead (30), owners | look | - | own | no | none | none | - | no | no | failed | New notices may be refused until space is freed. |
| 47 | `kind_often_wrong` | lead | lead (30), owners | answer | - | own | no | none | notice | repair the rule; leave held | no | no | figures | The kind stays held at the lead until it is repaired. |
| 48 | `too_many_sounds` | lead | lead (30), owners | answer | - | own | no | none | notice | repair the rule; leave it | no | no | figures | Extra sounds keep joining messages until the rule is fixed. |
| 49 | `no_phone_way` | lead | lead (30), owners | look | - | own | no | none | none | - | no | no | figures | That person gets no phone messages until one is set up. |
| 50 | `too_much_time` | lead | lead (30), owners | answer | - | own | no | none | notice | make rules; fewer goals | no | no | figures | The time spent stays above target until the load drops. |

## Tests

| Rule | Carried by |
| --- | --- |
| R4, row completeness | `notice_kinds_test`: `every_kind_has_an_addressee_an_action_and_a_sentence_for_silence`, `invalid_rows_are_refused`; `_Static_assert` in `src/notice_kinds_table.c` |
| R3, loud kinds pinned | `notice_kinds_test`: `only_these_kinds_may_sound` |
| Live only for you | `notice_kinds_test`: `live_only_for_you_goes_out_by_day_and_never_ends` |
| Permanent numbers and names | `notice_kinds_test`: `numbers_never_change`, `lookup_refuses_unknown_numbers` |
| The sentence fits End and Proposal | `notice_kinds_test`: `the_sentence_for_silence_fits_the_end_of_the_wait`, `a_kind_with_a_proposal_says_that_silence_takes_it` |
| Kinds of requests end as `lib/ds/askbook` says | `notice_kinds_test`: `kinds_of_requests_end_as_the_request_does` |
| README matches table | `notice_kinds_readme_test`: `readme_table_matches_all_rows`, `readme_has_no_extra_or_missing_rows` |
| Arbitrary lookup inputs | `notice_kinds_fuzz` |
