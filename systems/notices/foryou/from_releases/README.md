# systems/notices/foryou/from_releases

Pure helper that turns release, landing, machine, plan and explorer facts into the wire bytes of one `notice.raise` or `notice.over` event. It keeps no state, uses no clock, allocates nothing, and never sends anything.

Kinds, choice words, opens and end flags come from `systems/notices/foryou/notice_kinds`. Event layouts and checks come from `lib/mod/notice/catalog`.

## Does not do

Does not stop or start releases, judge machines, schedule escalations, track state across calls, resolve person numbers to names, or store any event.

## Limits and refusals

- Plain text limits from `lib/mod/notice/catalog`: title up to `NOTICE_TITLE_MOST` (96 bytes), words up to `NOTICE_WORDS_MOST` (480 bytes), choices up to `NOTICE_CHOICES_BYTES_MOST` (405 bytes). All texts written by this package are plain (`text_seal = 0`, `words_seal = 0`, `text_person = 0`).
- External text (`core_str_t`) is refused with `FROM_RELEASES_BAD_TEXT` when NULL, empty (where required; only `detail` of `explorer_find` may be empty), malformed or cut UTF-8, ASCII control (`0x00` to `0x1F`, `0x7F`, including `\n`, `\r`, `\t`), or hidden/direction/C1 characters rejected by `json_utf8_hidden`.
- Assembled title above 96 bytes or words above 480 bytes returns `FROM_RELEASES_TEXT_TOO_LONG`.
- Caller output buffer smaller than the encoded event returns `FROM_RELEASES_NO_ROOM`. On `FROM_RELEASES_QUIET` or any error, `out->len` is set to 0 (when `out` is non-NULL).
- `meta.source` must be `1` to `INT64_MAX`, `meta.source_system` must be `1` to `NOTICE_SYSTEM_MOST` (16), else `FROM_RELEASES_BAD_SOURCE`.
- When `meta.holds_up_known` is false, `meta.holds_up` must be 0 and `NOTICE_FACT_HOLDS_UP_NOT_KNOWN` is set. For `nothing_lands`, `holds_up` is always `waiting_count` (known).
- Kinds without an end (`has_end` false) refuse `meta.until_known` or non-zero `meta.until_s`. For `usage_proposal` (`has_end` true), unknown end requires `until_s = 0` and sets `NOTICE_FACT_UNTIL_NOT_KNOWN`; known end requires `until_s != 0`.
- `nothing_lands` counts from the later of `last_landing_s` and `waiting_since_s`, the time when the line stopped being empty: a line that was empty all night gets its full 30 minutes. `last_landing_s = 0` says that no landing is known; then only `waiting_since_s` counts. A sender that watches the line only since a later time hands that time in as `waiting_since_s`. Either time after `now_s`, or `waiting_since_s = 0` while something waits, is refused with `FROM_RELEASES_BAD_TIME`. Lead wait is `FROM_RELEASES_LEAD_WAIT_S` (1800 seconds, 30 minutes); owners wait is `FROM_RELEASES_OWNERS_WAIT_S` (3600 seconds, 60 minutes). An empty line (`waiting_count = 0`) returns `FROM_RELEASES_QUIET` at any elapsed time.
- `went_live` at 10% and at all needs `meta.person`, whom it is for: `notice_kinds` says only "person", so 0 is refused with `FROM_RELEASES_BAD_FACT`. For the other kinds `notice_kinds` says who hears it, and `meta.person` may be 0.
- `went_live` step `one_person` returns `FROM_RELEASES_QUIET` before person and texts are looked at (the person hears it from the request area, never twice). For step `all`, `by_person` is written only as a number (`person <N>`); the drawer fills in the name.
- `piece_over_price` uses the choice words of `notice_kinds` (`stop`; `new price`) and always sets `proposal = 0`.
- `usage_proposal` sets `opens = NOTICE_KINDS_OPEN_NONE` to match `notice_kinds`; callers pass where it is decided via `meta.place`.
- `explorer_find` with `rule_number = 0` is the daily summary (requires `count > 0` and empty `detail`). With `rule_number > 0` it is a separate rule-breaking find (requires `count = 0`; optional `detail` is appended after a space).
- `notice.over` requires `how` in `1` to `3` (`NOTICE_HOW_OVER`, `NOTICE_HOW_ANSWERED`, `NOTICE_HOW_SILENCE`), non-zero key, and zero unused subject parts.

## Differences from the issue text

- `piece_over_price` choice 2 is `new price` from `notice_kinds`, not `go on with a new price`.
- `usage_proposal` has `opens = none` in `notice_kinds`; `meta.place` carries the place where it is decided.

## Table

| Fact | Kind | Cause (subject) | Title | Words | Choices | Ends with |
| --- | --- | --- | --- | --- | --- | --- |
| `release_stopped` | 18 `release_stopped` | item, cluster, epoch | `<application>` | `Release stopped at <step> (version <version>). Rule: <rule>. Users hurt: <yes/no/not known>.` | `look`; `again`; `give up` | `notice.over` |
| `rollback_failed` | 19 `rollback_failed` | item, cluster, epoch | `<application>` | `Way back failed (version <version>). Still running: <still_running>. Users hurt: <yes/no/not known>.` | `look`; `repair` | `notice.over` |
| `went_live` (one person) | 41 `went_live` | none (quiet) | - | - | - | - |
| `went_live` (10%) | 41 `went_live` | item, cluster, epoch | `<application>` | `Went live for 10% (version <version>). Open to stop at any time.` | - | `notice.over` |
| `went_live` (all, by itself) | 41 `went_live` | item, cluster, epoch | `<application>` | `Went live for all (version <version>), by itself, after a day at 10% in which no figure got worse. Open to stop at any time.` | - | `notice.over` |
| `went_live` (all, by person) | 41 `went_live` | item, cluster, epoch | `<application>` | `Went live for all (version <version>), approved by person <by_person>. Open to stop at any time.` | - | `notice.over` |
| `nothing_lands` (lead) | 31 `nothing_lands` | line | `Landing line <line>` | `No landing for at least 30 minutes while <waiting> wait.` | - | `notice.over` on landing |
| `nothing_lands` (owners) | 31 `nothing_lands` | line | `Landing line <line>` | `Everything stands still: no landing for at least 60 minutes while <waiting> wait.` | - | `notice.over` on landing |
| `machine_doubted` | 26 `machine_doubted` | machine | `Machine <machine>` | `Main failed on this machine too. Checks: <checks>.` | - | `notice.over` |
| `piece_over_price` | 28 `piece_over_price` | item, cluster, epoch | `<title>` | `Outgrew its <price/size/days>: <reason>.` | `stop`; `new price` | `notice.over` |
| `usage_proposal` | 29 `usage_proposal` | proposal | `<title>` | `Proposal from use figures: <figures>.` | `yes`; `no` | `notice.over` |
| `explorer_find` (day) | 43 `explorer_find` | application, day, 0 | `<application>` | `Explorer finds: <count>.` | - | `notice.over` |
| `explorer_find` (rule) | 43 `explorer_find` | application, day, rule | `<application>` | `Explorer find broke rule <rule>.` | - | `notice.over` |

When `standstill` is true on `rollback_failed`, ` Everything stands still.` is appended and `NOTICE_FACT_STANDS_STILL` is set. When `detail` is non-empty on a rule-breaking `explorer_find`, ` <detail>` is appended.

## Tests

| Rule | Carried by |
| --- | --- |
| Empty landing line is quiet | `from_releases_test`: `an_empty_line_is_no_standstill` |
| 30 and 60 minute standstill boundaries | `from_releases_test`: `thirty_minutes_exactly` |
| The wait counts from the joining when that is later, or when no landing is known | `from_releases_test`: `a_line_empty_all_night_counts_from_the_joining`, `without_a_known_landing_the_joining_counts` |
| Went live is for a named person | `from_releases_test`: `went_live_names_whom_it_is_for` |
| Went live steps and by itself vs by person | `from_releases_test`: `went_to_everybody_by_itself_is_said` |
| Stopped release without hurt users makes no sound | `from_releases_test`: `a_stop_without_hurt_users_makes_no_sound` |
| Explorer daily summary groups 20 finds; rule break is separate | `from_releases_test`: `twenty_finds_of_a_night_are_one_line` |
| Way back failed, machine doubted, over price, proposal, over | `from_releases_test` |
| Text edges (max length, over limit, line ends, controls, cut UTF-8), room and meta limits | `from_releases_text_test` |
| Each text field of each fact refuses a line end, a control, a cut sign and, where required, nothing | `from_releases_text_test`: `every_text_field_of_every_fact_is_checked` |
| README table matches code | `from_releases_readme_test`: `readme_table_matches_all_rows`, `readme_has_no_extra_or_missing_rows` |
| Arbitrary inputs | `from_releases_fuzz` |
