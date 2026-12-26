# systems/notices/foryou/from_work

Pure helper that turns work and request facts into the wire bytes of one `notice.raise` or `notice.over` event. It keeps no state, uses no clock, allocates nothing, and never sends anything.

Kinds, first-recipient rule (`rule.first`), and end-of-wait rule (`has_end`) come from `systems/notices/foryou/notice_kinds`. Loudness rules (`rule.may_claim`, `rule.action`, `rule.at_once_by_day`) are not read because `notice.raise` has no level field. Event layouts and checks come from `lib/mod/notice/catalog`.

## Does not do

Does not read or write the work area's events, decide questions, schedule waits, count rounds across calls, seal texts, resolve person numbers to names, or store any event.

## Left out (no kind in `notice_kinds`)

- **A version waiting before everybody ("TITLE stays at 10%")**: `systems/notices/foryou/notice_kinds` has no kind with passkey-gated `to everybody` and `send back` answers (and `notice_kinds` forbids inventing kinds). Rather than squeezing it into another kind, it is left out here.

## Limits and refusals

- Plain text limits from `lib/mod/notice/catalog`: title up to `NOTICE_TITLE_MOST` (96 bytes), words up to `NOTICE_WORDS_MOST` (480 bytes). All texts written here are plain (`text_seal = 0`, `words_seal = 0`, `text_person = 0`).
- **No choices**: `choices`, `choices_bytes`, `can_undo` and `proposal` are always 0. Kinds 1 to 4 and 6 are answered at the question (door `request` in `notice_kinds`); for the others nothing is to decide. Whoever shows an entry of kinds 1 to 4 takes the words of the answers from `notice_kinds`.
- **Title**: holds only the item title, never words of the kind (so a sealed title can be handed on unchanged). A valid title longer than 96 bytes is cut at the last whole UTF-8 code point ending at or before 93 bytes, followed by `…` (3 bytes). Empty, malformed, cut UTF-8, ASCII control (`0x00` to `0x1F`, `0x7F`), or hidden characters (`json_utf8_hidden`) are refused with `FROM_WORK_BAD_TEXT`. U+FE0F and U+200D are taken where an emoji has them (`json_utf8_in_emoji`) and refused everywhere else. A cut never ends with one that has lost its emoji.
- **Other text fields** (`app_name`, `copy_reason`, `proposed`, `silence_means`, `old_priority`, `new_priority`, `reason`, `what_failed`): only the fields that a kind uses are checked; the others are not read, whatever stands in them. `live_only_for_you` uses `app_name` and `copy_reason`, `priority_set` uses `old_priority`, `new_priority` and `reason`, `agent_question` uses `proposed` and `silence_means`, `failed_handled` uses `what_failed`, and the other kinds use none. A field that is used is checked strictly for valid UTF-8, no ASCII control characters, and no `json_utf8_hidden` characters outside of an emoji, as in the title; refused with `FROM_WORK_BAD_TEXT`. Required non-empty: `app_name` on `live`; `copy_reason` on `copy`; `old_priority`, `new_priority`, `reason` on `priority_set`; `proposed`, `silence_means` on `agent_question`; `what_failed` on `failed_handled`. `app_name` is optional on `copy` and `unknown`; on `live_only_for_you`, `copy_reason` must be empty when `place_state` is not `copy`. Assembled words over 480 bytes return `FROM_WORK_TEXT_TOO_LONG`.
- `source` must be `1` to `INT64_MAX`, `source_system` must be `1` to `NOTICE_SYSTEM_MOST` (16), else `FROM_WORK_BAD_SOURCE`.
- Output buffer smaller than the encoded event returns `FROM_WORK_NO_ROOM`. On any error, `out->len` is set to 0.
- `person` must be non-zero for all requester kinds (1, 2, 3, 4, 5, 6, 40, 41). For `failed_handled` (42), `notice_kinds` names `owners`, so `person` must be 0.
- `holds_up`: when `holds_up_known` is false, `holds_up` must be 0 and `NOTICE_FACT_HOLDS_UP_NOT_KNOWN` is set.
- `subject`: question kinds (1, 2, 3, 4, 6) use the full 16-byte `ask` key `(seq, cluster, epoch)` so a new round is a new entry and the previous entry leaves via `notice.over`. Item kinds (5, 40, 41, 42) use the full 16-byte `item` key.
- `round`: `1` to `FROM_WORK_ROUND_MOST` (4) for kinds 1, 2, 3, 4 (after four rounds the next decision begins at round 1 again). Round 1 with `again = false` must have `remarks_answered = 0`. When `round` is `2` to `4` or `again` is true, kinds 2, 3, and 4 prepend `Round <round>: <remarks> remark(s) answered. ` and kind 1 uses its `again` opening. Other kinds require `round = 0`, `remarks_answered = 0`, `again = false`.
- `place_state`: used only by `live_only_for_you` (1): `0` unknown, `1` live, `2` copy. `copy` never uses the word "live" in its template words; `unknown` uses neither "live" nor "copy". Other kinds require `place_state = 0`.
- `wait_mode` and `until_s`: kinds without an end (1, 2, 5, 40, 41, 42) refuse `FROM_WORK_WAIT_UNTIL` and any non-zero `until_s`, leaving `until_s = 0` with no unknown-end bit. `examples_to_confirm` (3) and `mockups_to_look_at` (4) refuse `FROM_WORK_WAIT_FOREVER`. `agent_question` (6) accepts all three wait modes; `wait_seconds` must be 0 unless `wait_mode` is `FROM_WORK_WAIT_UNTIL`. A point in time never appears in `words`, only in `until_s`; the words of `agent_question` say how long it waits.
- `count`: must be non-zero for `examples_to_confirm` (3) and `mockups_to_look_at` (4); must be 0 for all other kinds.
- `from_work_over` writes a 32-byte `notice.over` with `how` in `1` to `3` (`NOTICE_HOW_OVER`, `NOTICE_HOW_ANSWERED`, `NOTICE_HOW_SILENCE`), non-zero `key.seq`, and the matching notice kind number.

## Differences from the issue text

- Per the 24 December decisions: a further round creates a new entry (new 16-byte `ask` key) instead of updating the first entry; kind labels stand in `words`, never in `title`; reviews, examples, and mockups all use `Round <round>: <remarks> remark(s) answered.`; rounds run 1 to 4.
- `failed_handled` (42) has `first = owners` in `notice_kinds`, so `person` is 0.
- "A version waits before everybody" has no kind in `notice_kinds` and is left out (see above).

## Table

| Fact | Kind | Cause (subject) | Title | Words | Answers at the question (not in the event) | Ends with |
| --- | --- | --- | --- | --- | --- | --- |
| `live_only_for_you` (live) | 1 `live_only_for_you` | ask (seq, cluster, epoch) | `<title>` | `Live, only for you. See it in <app_name>. Nobody else has it yet. to more people starts 10% then everybody after a day with good figures; send back switches it off for you; ask leaves it on.` | `to more people`; `send back`; `ask` | `notice.over` |
| `live_only_for_you` (live, again) | 1 `live_only_for_you` | ask (seq, cluster, epoch) | `<title>` | `Live for you again: <remarks> remark(s) answered. See it in <app_name>. Nobody else has it yet. to more people starts 10% then everybody after a day with good figures; send back switches it off for you; ask leaves it on.` | `to more people`; `send back`; `ask` | `notice.over` |
| `live_only_for_you` (copy) | 1 `live_only_for_you` | ask (seq, cluster, epoch) | `<title>` | `Ready to try on a copy. This cannot be on for you alone. <copy_reason>. You see it on a copy of the data; what you do there is not real. to more people starts with a part of the users; send back returns it to the work; ask keeps the question open.` | `to more people`; `send back`; `ask` | `notice.over` |
| `live_only_for_you` (copy, again) | 1 `live_only_for_you` | ask (seq, cluster, epoch) | `<title>` | `Ready to try on a copy again: <remarks> remark(s) answered. This cannot be on for you alone. <copy_reason>. You see it on a copy of the data; what you do there is not real. to more people starts with a part of the users; send back returns it to the work; ask keeps the question open.` | `to more people`; `send back`; `ask` | `notice.over` |
| `live_only_for_you` (unknown) | 1 `live_only_for_you` | ask (seq, cluster, epoch) | `<title>` | `Ready for your last look. Where it runs is not known. to more people moves it forward; send back returns it to the work; ask keeps the question open.` | `to more people`; `send back`; `ask` | `notice.over` |
| `live_only_for_you` (unknown, again) | 1 `live_only_for_you` | ask (seq, cluster, epoch) | `<title>` | `Ready for your last look again: <remarks> remark(s) answered. Where it runs is not known. to more people moves it forward; send back returns it to the work; ask keeps the question open.` | `to more people`; `send back`; `ask` | `notice.over` |
| `ready_for_review` | 2 `ready_for_review` | ask (seq, cluster, epoch) | `<title>` | `Ready for review. It waits until you answer.` | `approve`; `send back`; `ask` | `notice.over` |
| `ready_for_review` (round 2..4 or again) | 2 `ready_for_review` | ask (seq, cluster, epoch) | `<title>` | `Round <round>: <remarks> remark(s) answered. Ready for review. It waits until you answer.` | `approve`; `send back`; `ask` | `notice.over` |
| `examples_to_confirm` | 3 `examples_to_confirm` | ask (seq, cluster, epoch) | `<title>` | `Examples to confirm: <count>. After the wait the work goes on and the examples stay marked "not confirmed".` | `confirm`; `send back`; `ask` | `notice.over` |
| `examples_to_confirm` (unknown end) | 3 `examples_to_confirm` | ask (seq, cluster, epoch) | `<title>` | `Examples to confirm: <count>. End of wait: not known. Without an answer the examples stay marked "not confirmed".` | `confirm`; `send back`; `ask` | `notice.over` |
| `mockups_to_look_at` | 4 `mockups_to_look_at` | ask (seq, cluster, epoch) | `<title>` | `Mockups to look at: <count> variant(s). After the wait the first variant is built and marked "nobody has looked".` | `look` | `notice.over` |
| `mockups_to_look_at` (unknown end) | 4 `mockups_to_look_at` | ask (seq, cluster, epoch) | `<title>` | `Mockups to look at: <count> variant(s). End of wait: not known. Without an answer the first variant is built and marked "nobody has looked".` | `look` | `notice.over` |
| `priority_set` | 5 `priority_set` | item (seq, cluster, epoch) | `<title>` | `Priority set by an agent: from <old_priority> to <new_priority>. Reason: <reason>.` | - | `notice.over` |
| `agent_question` | 6 `agent_question` | ask (seq, cluster, epoch) | `<title>` | `Question of an agent. Proposed: <proposed>. <wait>. Without an answer: <silence_means>.` | - | `notice.over` |
| `done` | 40 `done` | item (seq, cluster, epoch) | `<title>` | `Done.` | - | `notice.over` |
| `went_live` | 41 `went_live` | item (seq, cluster, epoch) | `<title>` | `Live for everyone.` | - | `notice.over` |
| `failed_handled` | 42 `failed_handled` | item (seq, cluster, epoch) | `<title>` | `Failed: <what_failed>. Now: <tried again/waits/given back>.` | - | `notice.over` |

When `app_name` is non-empty on `live_only_for_you` (copy or unknown), ` App: <app_name>.` is appended. When `round` is 2..4 or `again` is true on `examples_to_confirm` or `mockups_to_look_at`, `Round <round>: <remarks> remark(s) answered. ` is prepended. For `agent_question`, `<wait>` is the formatted `wait_seconds` duration, `Waits until the set time`, `Waits until you answer`, or `Wait length: not known`.

## Tests

| Rule | Carried by |
| --- | --- |
| Mockups go only to requester | `from_work_test`: `mockups_go_to_who_asked_and_to_nobody_else` |
| Second round makes a new entry | `from_work_test`: `a_second_round_makes_a_new_entry_and_the_first_leaves` |
| Copy never says "live"; unknown says neither | `from_work_test`: `a_copy_is_never_called_live`, `not_known_says_neither` |
| Sent back and live again has new cause and says "again" | `from_work_test`: `sent_back_and_live_again_has_a_new_cause_and_says_again` |
| Decided item leaves the list for every kind | `from_work_test`: `a_decided_item_leaves_the_list` |
| Review and live never go on over 60 days; mockups and examples do at named time | `from_work_test`: `a_review_and_a_live_change_never_go_on_without_an_answer` |
| The words never say that a copy or an unknown place was on | `from_work_test`: `a_copy_is_never_called_live`, `not_known_says_neither` |
| No choices in the event | `from_work_text_test`: `no_entry_has_choices_of_its_own` |
| Titles with emoji are taken, a cut leaves no hidden sign | `from_work_text_test`: `titles_with_emoji_are_taken_as_they_are`, `a_cut_leaves_no_hidden_sign_at_the_end` |
| Texts that a kind does not use are not read | `from_work_test`: `texts_a_kind_does_not_use_are_not_read` |
| Exact words of the round prefix described below the table | `from_work_test`: `a_second_round_makes_a_new_entry_and_the_first_leaves` |
| Exact words of the other parts described below the table (` App: <app_name>.`, each `<wait>`), of one variant and of each handling | `from_work_text_test`: `table_of_all_facts_with_exact_words` |
| 200-byte Greek title, text and limit edges | `from_work_text_test`: `greek_title_of_200_bytes_is_cut_to_valid_utf8`, `title_and_text_edges_are_checked`, `limits_and_refusals_hold` |
| Each row of the table is the event that `from_work_raise` writes for a sample fact (kind, cause, title, exact words) | `from_work_readme_test`: `readme_table_matches_all_rows`, `readme_has_no_extra_or_missing_rows` |
| Arbitrary inputs | `from_work_fuzz` |
