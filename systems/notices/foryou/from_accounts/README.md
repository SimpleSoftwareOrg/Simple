# systems/notices/foryou/from_accounts

Pure builder for account-limit notices in `notices.foryou`: facts in, the bytes of one `notice.raise` or `notice.over` event out, using `lib/mod/notice/catalog` and `systems/notices/foryou/notice_kinds`. It keeps no state, has no clock, measures nothing, does not recompute pace or `emptyrule` verdicts, and never changes accounts or limits.

## Limits and refusals

- `FROM_ACCOUNTS_PAYLOAD_MOST`: 1,184 bytes (`80` fixed `notice_raise` bytes plus `1,104` tail bytes).
- `FROM_ACCOUNTS_RESET_WARN_S`: 172,800 seconds (48 hours).
- Refusals (no bytes written, `out->event == FROM_ACCOUNTS_EVENT_NONE`):
  - `FROM_ACCOUNTS_BAD_ARG`: NULL pointer.
  - `FROM_ACCOUNTS_NO_ACCOUNT`: `account == 0`.
  - `FROM_ACCOUNTS_NO_OWNER`: `owner == 0`.
  - `FROM_ACCOUNTS_BAD_SOURCE`: `source == 0`, `source > INT64_MAX`, `source_system == 0`, or `source_system > 16`.
  - `FROM_ACCOUNTS_BAD_STATE`: unknown `state`, or unknown `empty.verdict`.
  - `FROM_ACCOUNTS_BAD_KIND`: `pace_ok` with `over_kind` other than 10 or 11.
  - `FROM_ACCOUNTS_NOT_LONGEST_WINDOW`: pace fact (`too_fast`, `too_slowly`, `pace_ok`) with `is_longest_window == false`.
  - `FROM_ACCOUNTS_BAD_TIME`: on `too_fast`, `too_slowly`, `used_up`, and `reset_unused`, `until_known` true with `until_s == 0` or `until_known` false with `until_s != 0`; on `money_limit`, `until_known` or `until_s != 0`; on `empty_early` (`may` or `will`), a known `empty.reset.at_ms` below 1,000 or above `UINT32_MAX * 1,000` (`empty_early` reads `empty.reset` and ignores `fact->until_known` and `fact->until_s`).
  - `FROM_ACCOUNTS_BAD_TEXT`: generated text fails `notice_raise_holds` or `notice_texts_read`.
- Non-error non-output answers (no bytes written, `out->event == FROM_ACCOUNTS_EVENT_NONE`):
  - `FROM_ACCOUNTS_STILL_WAITING`: `back` with `account_answered == false`, even when `now_s >= until_s`.
  - `FROM_ACCOUNTS_CANNOT_TELL`: `empty_early` with `EMPTYRULE_CANNOT_TELL`.
  - `FROM_ACCOUNTS_TOO_EARLY`: `reset_unused` with `until_known`, `now_s != 0`, and more than 48 hours left.
  - `FROM_ACCOUNTS_ALREADY_ENDED`: `reset_unused` with `until_known`, `now_s != 0`, and `now_s >= until_s`.

## Rules and catalog notes

- **Owner:** Every `notice.raise` sets `person = owner`. In `notice_kinds`, kinds 10, 11, and 12 have ladder `person` only; kinds 13, 14, and 15 have ladder `lead (30), person`, so the lead sees those first for 30 minutes.
- **Fast then slow:** `too_fast` uses kind 10 (`limit_used_too_fast`) and `too_slowly` uses kind 11 (`limit_used_too_slowly`), both with the same 16-byte pace `subject` `(account, 0, group)` (longest window only). Because `notice_kinds` assigns separate kinds with distinct choice meanings and silence sentences, and `notice_catalog` keys causes by `(kind, subject)`, fast and slow cannot share one `notice_book` entry without changing the catalog. Callers switching pace close the old kind with `pace_ok` and raise the new kind.
- **Choices:** Choice strings are taken from `notice_kinds` verbatim. For `limit_used_too_slowly`, `notice_kinds` defines `give work` and `leave it` (not `bind my next goal to this account`).
- **No name goes in:** The title is always `Account <account>`, plain. The issue lists the name that the owner wrote as part of the fact, but `lib/mod/notice/catalog/README.md` lets accounts stand in title and words by number only, and these events are kept for ever. So the fact has no field for a name, and no text from outside reaches the event. Whoever draws the entry puts the name in, by `opens_number`. The words name the account by number too and hold no point in time.
- **Groups:** Two weekly limits of one account are two entries. The words of each entry name its group; group 0 is the whole account and is not named. On `money_limit` the group is the number of the limit.
- **Unknowns:** Unknown forecast, goal, reset/wait time, or `holds_up` stays unknown in both fields (`NOTICE_FACT_UNTIL_NOT_KNOWN`, `NOTICE_FACT_HOLDS_UP_NOT_KNOWN`) and words. For `too_fast`, `proposal` is 1 (`slow down`) only when `until_known` is true; otherwise `proposal` is 0 so `noticerule_silence` never refuses it.
- **Money limit and reset unused:** `holds_up` carries the count of waiting pieces of work. `notice.raise` has no field for naming which pieces wait.
- **Time passed while still empty:** `used_up` raises even when `now_s >= until_s`; its words then say that the time has passed and promise no return. Only `back` with `account_answered` true ends the entry.
- **The present time:** `now_s == 0` means that the caller does not say what time it is. `used_up` then says that it comes back at the end time shown, and `reset_unused` is raised without the check of 48 hours.

## Table

| Fact | Notice | Cause | Title | Words | Choices | What ends it |
| --- | --- | --- | --- | --- | --- | --- |
| `too_fast` | `raise` kind 10 | `account`, `0`, `group` | `Account <account>` | `Account <account> is used too fast.<grp> <forecast> <goal> <slow_down> <holds>` | `slow down` (proposal when the end is known); `let it run` | `pace_ok` (was too fast); an answer; the proposal at the end time |
| `too_slowly` | `raise` kind 11 | `account`, `0`, `group` | `Account <account>` | `Account <account> is used too slowly.<grp> <forecast> <goal> <wait_end> <holds>` | `give work`; `leave it` | `pace_ok` (was too slow); an answer |
| `pace_ok` (was too fast) | `over` kind 10 | `account`, `0`, `group` | - | - | - | - |
| `pace_ok` (was too slow) | `over` kind 11 | `account`, `0`, `group` | - | - | - | - |
| `used_up` | `raise` kind 12 | `account`, `window`, `group` | `Account <account>` | `Account <account> is used up<win>.<grp> <return> Closed only when the account answers again. <holds>` | - | `back` |
| `back` | `over` kind 12 | `account`, `window`, `group` | - | - | - | - |
| `empty_early` (`may`) | `raise` kind 13 | `account`, `window`, `group` | `Account <account>` | `Account <account> may be empty before the work is done<win>.<grp> <fit><guessed> <reset> <holds>` | `less work`; `wait` | `empty_early` (`enough`); an answer |
| `empty_early` (`will`) | `raise` kind 13 | `account`, `window`, `group` | `Account <account>` | `Account <account> will be empty before the work is done<win>.<grp> <fit><guessed> <reset> <holds>` | `less work`; `wait` | `empty_early` (`enough`); an answer |
| `empty_early` (`enough`) | `over` kind 13 | `account`, `window`, `group` | - | - | - | - |
| `reset_unused` | `raise` kind 14 | `account`, `window`, `group` | `Account <account>` | `Granted reset of account <account> ends unused<win>.<grp> <ends> <holds>` | `use it`; `let it end` | `reset_gone`; an answer |
| `reset_gone` | `over` kind 14 | `account`, `window`, `group` | - | - | - | - |
| `money_limit` | `raise` kind 15 | `account`, `0`, `group` | `Account <account>` | `Money limit<limit> of account <account> is reached. Spending stays stopped. <holds>` | `new limit`; `stop` | `money_open`; an answer |
| `money_open` | `over` kind 15 | `account`, `0`, `group` | - | - | - | - |

Every `over` has `how` 1 (over: the thing is gone). `0` in the cause: the window is not part of it.

## Places in the words

| Place | When | Exact words |
| --- | --- | --- |
| `<win>` | window 2 | ` (week)` |
| `<win>` | window 1 | ` (five hours)` |
| `<win>` | window 0 | - |
| `<win>` | any other window | ` (window <window>)` |
| `<grp>` | a group | ` Group <group>.` |
| `<grp>` | group 0 | - |
| `<limit>` | a group | ` <group>` |
| `<limit>` | group 0 | - |
| `<forecast>` | known | `Forecast at reset: <forecast_permille> per mille.` |
| `<forecast>` | not known | `Forecast at reset is not known.` |
| `<goal>` | known | `Goal: <goal_permille> per mille.` |
| `<goal>` | not known | `Goal is not known.` |
| `<slow_down>` | end known | `Slow down is proposed at the end time shown.` |
| `<slow_down>` | end not known | `Wait end is not known; no proposal runs.` |
| `<wait_end>` | end known | `Wait end is in the field.` |
| `<wait_end>` | end not known | `Wait end is not known.` |
| `<return>` | end known, `now_s` before it or 0 | `Comes back at the end time shown.` |
| `<return>` | end known, `now_s` at it or later | `The end time shown has passed.` |
| `<return>` | end not known | `When it comes back is not known.` |
| `<fit>` | sum known | `Fits <fits_ppm> of <needed_ppm> ppm.` |
| `<fit>` | sum is `UINT64_MAX` | `Fits <fits_ppm> ppm; needed sum overflows.` |
| `<guessed>` | none | - |
| `<guessed>` | 1 | ` 1 piece guessed.` |
| `<guessed>` | 2 or more | ` <pieces> pieces guessed.` |
| `<reset>` | end known | `Reset is at the end time shown.` |
| `<reset>` | end not known | `Reset time is not known.` |
| `<ends>` | end known | `Ends at the end time shown.` |
| `<ends>` | end not known | `When it ends is not known.` |
| `<holds>` | 2 or more | `<waiting> pieces of work wait.` |
| `<holds>` | 1 | `1 piece of work waits.` |
| `<holds>` | 0 | `No work waits.` |
| `<holds>` | not known | `How many pieces of work wait is not known.` |

A place that is `-` writes nothing; a space in front of a text belongs to it. The other marks are numbers: `<account>`, `<window>`, `<group>`, `<forecast_permille>`, `<goal_permille>`, `<waiting>` (`holds_up`), and of `empty` `<fits_ppm>`, `<needed_ppm>`, `<pieces>` (`guessed`).

## Tests

| Rule | Test |
| --- | --- |
| Used up and unknown time | `from_accounts_test`: `used_up_says_when_it_comes_back`, `an_unknown_time_is_said_to_be_unknown` |
| Time passed while empty | `from_accounts_test`: `the_time_passed_but_the_account_is_still_empty` |
| Fast then slow cause | `from_accounts_test`: `fast_then_slow_is_one_entry` |
| Owner recipient | `from_accounts_test`: `only_the_owner_of_the_account_hears_it` |
| Empty early, reset 48h, money limit, windows | `from_accounts_test`: `empty_early_reports_fit_and_overflow`, `reset_unused_checks_forty_eight_hours`, `money_limit_has_no_end`, `pace_refuses_non_longest_window`; `from_accounts_cause_test`: `each_window_is_its_own_used_up_cause` |
| No name, the largest numbers fit | `from_accounts_cause_test`: `the_title_is_the_number_and_the_largest_numbers_fit` |
| Two groups, two texts | `from_accounts_cause_test`: `two_weekly_limits_of_one_account_have_their_own_pace_words` |
| An end has the cause of its raise | `from_accounts_cause_test`: `what_ends_an_entry_has_the_cause_of_its_raise` |
| Refusals and wording | `from_accounts_test`: `invalid_inputs_are_refused`, `unknown_pace_and_reset_words_stay_unknown`, `window_group_and_zero_holds_wording` |
| Each row of both tables is what `from_accounts_make` writes for a sample fact (event, kind, cause, title, words, choices, end) | `from_accounts_readme_test`: `readme_table_matches_all_facts`, `readme_places_have_their_exact_words` |
| Arbitrary facts | `from_accounts_fuzz` |
