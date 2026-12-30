# systems/notices/foryou/from_machines

Pure, stateless helper that turns facts about machines, disks, copies, capacity, unknown ends of acts and events set aside into the bytes of one `notice.raise` or `notice.over` record, using `lib/mod/notice/catalog` and `systems/notices/foryou/notice_kinds`. It keeps no state, allocates no memory, defines no event module, and invents no notice kind.

## What it does

- Turns each supported fact into `FROM_MACHINES_RAISE` (80-byte `notice_raise` plus plain UTF-8 tail: title, words, choices), `FROM_MACHINES_OVER` (32-byte `notice_over`), or `FROM_MACHINES_NONE` (0 bytes).
- Computes `subject` (16 bytes) so that repeat facts for the same cause keep the same key. For `resilience.act_unknown` and `resilience.event_aside`, and in the subject helpers for `resilience.warned`/`over` and `resilience.empty_machine`, it computes the first 16 bytes of SHA-256 exactly as documented in `lib/mod/resilience/catalog/README.md`.
- Copies choice texts directly from `notice_kinds_by_number` (each ending with `\n`) and sets `proposal = 0` and `can_undo = 0` on every emitted raise.
- Treats every unknown enum or state value as a raise whose words say `not known`, never as `notice.over` and never as good.
- Groups `proc.unknown` events of an away machine under one subject made of the machine and `begin_us`; the entry names the machine and the count. The package keeps no state, so the caller brings three things: `begin_us`, the begin of the 2 minutes (for example the time of the first unknown end), the same for all runs of the group; `at_us`, the time of this end; `count`, the runs so far. The window is not fixed to the clock: it runs from `begin_us` to 1 us before `begin_us + FROM_MACHINES_GROUP_US`. An end outside of it is refused; the caller then begins a new group.
- Names a request in the title only when it is known. `proc.unknown` of a lost child comes with `request_seq = 0`: the title is then the run alone, and the subject holds 0.
- Says what the entry opens: disk, node and group the machine, a single run the run, all others nothing.
- Cleans external disk paths: each ASCII control character (`< 0x20` and `0x7F`) becomes a space; each byte that is not valid UTF-8 (`json_utf8_seq_len`) and each character that shows as nothing or turns the reading direction (`json_utf8_hidden`: U+0080 to U+009F, U+2028, U+202E and others, also U+200D and U+FE0F inside an emoji) becomes one `?`. A path is never cut.
- Formats `resilience.event_aside` with saturated `deaths == 65535` (`UINT16_MAX`) as `65535 or more crashes.`, matching `lib/mod/resilience/catalog/README.md`.
- Validates every `FROM_MACHINES_RAISE` output with `notice_raise_holds` and `notice_texts_read` before returning it.

## Limits and refusals

- `FROM_MACHINES_RAISE_MAX`: 1184 bytes (`sizeof(notice_raise) + NOTICE_TAIL_MOST`).
- `FROM_MACHINES_OVER_BYTES`: 32 bytes (`sizeof(notice_over)`).
- `FROM_MACHINES_PATH_MOST`: 64 bytes for a disk path (paths longer than 64 bytes are refused).
- `FROM_MACHINES_DISK_ROOT_MOST`: 7 (root numbers 0 to 7).
- `FROM_MACHINES_GROUP_US`: 120000000 microseconds (2 minutes from `begin_us`).
- `FROM_MACHINES_REFUSED_ARG`: `NULL` pointer, `out->bytes == NULL` with `out->capacity > 0`, or `path == NULL` with `path_len > 0`.
- `FROM_MACHINES_REFUSED_SOURCE`: `source == 0`, `source > INT64_MAX`, `source_system == 0`, or `source_system > NOTICE_SYSTEM_MOST` (16).
- `FROM_MACHINES_REFUSED_FIELD`: `holds_up != 0` with `holds_up_known == false`, `in_days != 0` with `days_known == false`, `since_us < 0`, `at_us < 0` (single or grouped `proc.unknown`), `root > 7`, `node > NODEWORK_NODE_LAST` (23) in `nodework.node_changed`, `list == 0` in `copies`, non-grouped `proc.unknown` with `run_id == 0`, grouped `proc.unknown` with `machine == 0`, `count == 0`, `begin_us <= 0`, `at_us < begin_us` or `at_us - begin_us >= FROM_MACHINES_GROUP_US`, invalid `resilience_event_aside` (fails `resilience_event_aside_sound`, or `seq == 0`, `seq > INT64_MAX`, `machines > UINT32_MAX - 1`, `list == 0`, `system == 0`, `deaths == 0`), or invalid `resilience_act_unknown` (`seq == 0`, `seq > INT64_MAX`, `asked > INT64_MAX`, `sent_us < 0`, `list == 0`, `system == 0`, `kind == 0`, `machine > RESILIENCE_MACHINE_MOST`).
- `FROM_MACHINES_REFUSED_LIMIT`: `path_len > FROM_MACHINES_PATH_MOST`.
- `FROM_MACHINES_REFUSED_ROOM`: output buffer is smaller than the record bytes needed.

## What differs from the issue and what it does NOT do

- Does not detect lost machines, move work, track counts over time, or store any notice book.
- `run.disk.free` lives in `systems/factory_work/run/catalog_records`, which border rules (`tools/evscopes.toml`) forbid `systems/notices` from depending on. So `from_machines_disk_fact` is not that record, and the caller brings:
  - `verdict` and `full_s`: the answer of `fillrule_look` to the reading (free space, size and floor go in there, not here). When the disk could not be read, `FILLRULE_UNKNOWN`.
  - `machine`: the record does not hold it. `root` and the path (`path_bytes` of text) are those of the record; without a path the words say `disk` and the root.
  - `gone`: true for a record with state `RUN_DISK_STATE_GONE`. The disk is no longer watched, so its entry ends (`disk_gone`), whatever `verdict` says. Its `level` is not needed.
- `fillrule_answer.full_s` is a UTC timestamp; `lib/mod/notice/catalog/README.md` forbids timestamps in words. So `disk_fills` says whether a forecast is known without putting `full_s` into words or squeezing it into `until_s`.
- A machine that is taken out on purpose (`resilience.empty_machine`) is news in the issue. `notice_kinds` has no kind for it with action `none`; as `machine_lost` (kind 20) it would go to the lead and then to the owners. So this fact is left out until `notice_kinds` has such a kind: no `raise`, no `over`, only the subject helper (`from_machines_subject_empty_machine`).
- `notice.raise` has no `since_us` field, and timestamps never go into words. `meta.since_us` is validated (`>= 0`, `0` means not known) and left out of `notice.raise`.
- For `event_set_aside` (kind 32), `systems/notices/foryou/notice_kinds` defines 3 choices (`it happened`, `do it again`, `leave it`), not the 2 named in the issue. This package uses the table's choices verbatim.
- `resilience.warned` and `resilience.over` have a subject helper (`from_machines_subject_warning`), not a full raise builder, because most of their 22 `what` values have no matching kind in `notice_kinds`.

## Fact table

| Fact | Notice | Cause (subject) | Title | Words | Choices | Ends with |
| --- | --- | --- | --- | --- | --- | --- |
| `disk_low` | `raise` kind 22 | `machine` u64 LE, `root` u32 LE, 0 | `Machine 3, disk 1` | `Free space on /data is below the floor.` | make room; leave it | `disk_fine` (`over`) |
| `disk_fills` | `raise` kind 22 | `machine` u64 LE, `root` u32 LE, 0 | `Machine 3, disk 1` | `Disk /data is filling up; forecast is known.` | make room; leave it | `disk_fine` (`over`) |
| `disk_fills_no_forecast` | `raise` kind 22 | `machine` u64 LE, `root` u32 LE, 0 | `Machine 3, disk 1` | `Disk /data is filling up; time until full is not known.` | make room; leave it | `disk_fine` (`over`) |
| `disk_fine` | `over` kind 22 | `machine` u64 LE, `root` u32 LE, 0 | - | - | - | - |
| `disk_gone` | `over` kind 22 | `machine` u64 LE, `root` u32 LE, 0 | - | - | - | - |
| `disk_unknown` | `raise` kind 22 | `machine` u64 LE, `root` u32 LE, 0 | `Machine 3, disk 1` | `Free space on /data is not known.` | make room; leave it | `disk_fine` (`over`) |
| `node_away_moved` | `raise` kind 20 | `node` u64 LE, 0 | `Machine 3` | `Machine 3 is away. Its work was moved.` | - | `node_healthy` (`over`) |
| `node_away_waits` | `raise` kind 20 | `node` u64 LE, 0 | `Machine 3` | `Machine 3 is away. Its work waits.` | - | `node_healthy` (`over`) |
| `node_away_unknown_work` | `raise` kind 20 | `node` u64 LE, 0 | `Machine 3` | `Machine 3 is away. Work state is not known.` | - | `node_healthy` (`over`) |
| `node_suspect` | `none` | - | - | - | - | - |
| `node_healthy` | `over` kind 20 | `node` u64 LE, 0 | - | - | - | - |
| `node_unknown` | `raise` kind 20 | `node` u64 LE, 0 | `Machine 3` | `Machine 3 health is not known.` | - | `node_healthy` (`over`) |
| `proc_unknown_single` | `raise` kind 30 | `run_id` u64 LE, `request_seq` u64 LE | `Run 88, request 2` | `Act end is not known; reason is repeated request.` | it happened; do it again; leave it | none |
| `proc_unknown_no_request` | `raise` kind 30 | `run_id` u64 LE, `request_seq` u64 LE | `Run 88` | `Act end is not known; reason is lost child.` | it happened; do it again; leave it | none |
| `proc_unknown_single_bad_reason` | `raise` kind 30 | `run_id` u64 LE, `request_seq` u64 LE | `Run 88, request 2` | `Act end is not known; reason is not known.` | it happened; do it again; leave it | none |
| `proc_unknown_group` | `raise` kind 30 | sha256(`lost_runs`, `machine`, `begin_us`) | `Machine 3` | `Machine 3 is away; 40 runs had an unknown end in the same 2 minutes.` | it happened; do it again; leave it | none |
| `copies_one` | `raise` kind 21 | `list` u64 LE, 0 | `List 2` | `Only 1 copy is left in the house.` | - | `copies_two` (`over`) |
| `copies_zero` | `raise` kind 21 | `list` u64 LE, 0 | `List 2` | `No copy is left in the house.` | - | `copies_two` (`over`) |
| `copies_two` | `over` kind 21 | `list` u64 LE, 0 | - | - | - | - |
| `capacity_short_now` | `raise` kind 27 | `resource` u64 LE, 0 | `Capacity: processor` | `Machines will not be enough for processor now.` | - | `capacity_enough` (`over`) |
| `capacity_short_days` | `raise` kind 27 | `resource` u64 LE, 0 | `Capacity: memory` | `Machines will not be enough for memory in 7 days.` | - | `capacity_enough` (`over`) |
| `capacity_short_unknown_days` | `raise` kind 27 | `resource` u64 LE, 0 | `Capacity: disk` | `Machines will not be enough for disk; when is not known.` | - | `capacity_enough` (`over`) |
| `capacity_enough` | `over` kind 27 | `resource` u64 LE, 0 | - | - | - | - |
| `capacity_unknown_verdict` | `raise` kind 27 | `resource` u64 LE, 0 | `Capacity: disk` | `Capacity state for disk is not known.` | - | `capacity_enough` (`over`) |
| `capacity_unknown_resource` | `raise` kind 27 | `resource` u64 LE, 0 | `Capacity: not known` | `Capacity state for not known is not known.` | - | none |
| `event_aside_put` | `raise` kind 32 | sha256(event_aside key) | `System 1, event 1207` | `Event 1207 of system 1 was set aside after 2 crashes.` | it happened; do it again; leave it | none |
| `event_aside_holds` | `raise` kind 32 | sha256(event_aside key) | `System 1, event 1207` | `Event 1207 of system 1 holds the list after 2 crashes.` | it happened; do it again; leave it | none |
| `event_aside_unknown` | `raise` kind 32 | sha256(event_aside key) | `System 1, event 1207` | `Event 1207 of system 1 state is not known after 2 crashes.` | it happened; do it again; leave it | none |
| `act_unknown` | `raise` kind 30 | sha256(act_unknown key) | `System 1, act 812` | `Act 812 of system 1 has an unknown end; reason is no answer in time.` | it happened; do it again; leave it | none |
| `act_unknown_bad_why` | `raise` kind 30 | sha256(act_unknown key) | `System 1, act 812` | `Act 812 of system 1 has an unknown end; reason is not known.` | it happened; do it again; leave it | none |

## Tests

| Rule | Carried by |
| --- | --- |
| Unknown act has no proposal | `from_machines_test`: `an_unknown_act_has_no_proposal` |
| Blinking machine is one entry | `from_machines_test`: `a_machine_that_blinks_is_one_entry` |
| Forty runs of a lost machine are one entry | `from_machines_test`: `forty_runs_of_a_lost_machine_are_one_entry` |
| The 2 minutes run from the given begin | `from_machines_test`: `the_two_minutes_run_from_the_given_begin` |
| A request is named only when it is known | `from_machines_test`: `a_request_that_nobody_knows_is_not_named` |
| Source, person, project, place, what waits, what it opens | `from_machines_carry_test`: `a_raise_carries_its_source_and_what_it_opens`, `an_over_carries_its_source`, `what_holds_up_is_not_known_without_a_figure` |
| A disk that is gone ends its entry | `from_machines_test`: `a_disk_that_is_gone_ends_its_entry` |
| Two copies again end the warning | `from_machines_test`: `two_copies_again_end_the_warning` |
| Unknown values say not known, never end | `from_machines_test`: `unknown_values_say_not_known_and_never_end` |
| Resilience SHA-256 subject vectors | `from_machines_test`: `resilience_subject_vectors_match_catalog` |
| Disk paths: limit, control and hidden characters, UTF-8 | `from_machines_test`: `external_text_limits_controls_and_utf8` |
| Limits and refusals | `from_machines_test`: `limits_and_refusals`, `more_field_refusals`, `resilience_upper_bounds_and_proc_time`, `node_above_last_is_refused` |
| Saturated `event_aside` crash count | `from_machines_test`: `event_aside_deaths_max_says_or_more` |
| README fact table matches emitted records | `from_machines_readme_test`: `readme_table_matches_exact_outputs`, `readme_table_has_no_extra_rows`, `readme_table_subjects_and_ends` |
| Arbitrary byte inputs | `from_machines_fuzz` |
