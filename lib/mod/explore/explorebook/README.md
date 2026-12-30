# explorebook

Pure event module over the `explore` library catalog (`lib/mod/explore/catalog`). It turns re-checked finds into cases, tracks trial rules and rule coverage, remembers closed causes across versions, and stops everything at the case limit.

## What it does

- Uses 17 bound slots (`EXPLOREBOOK_BIND_TARGET` through `EXPLOREBOOK_BIND_CLOCK_WAKE`) plus `rt.started`. It never defines fixed kind numbers.
- Keeps static tables with no heap allocation:
  - `EXPLOREBOOK_MAX_CASES = 64` open cases
  - `EXPLOREBOOK_MAX_CAUSES = 256` known causes
  - `EXPLOREBOOK_MAX_RULES = 256` rules
  - `EXPLOREBOOK_MAX_WAITS = 64` finds waiting for re-check
  - `EXPLOREBOOK_MAX_VERSIONS = 1024` versions
  - `EXPLOREBOOK_MAX_TARGETS = 1024` targets (with packed 4-bit coverage per rule, 128 bytes each)
- **Wait list for re-checks:** the first `found` of a cause that needs a case sits on `waits[]` until `checked` arrives. A second `found` of the same cause is counted and does not add a second waiting entry. `explorebook_would_list` answers whether a find would enter the list before a driver spends a piece.
- **R6 (re-check outcome):** `found` opens no case without `checked(end=1)`. `came_back == runs` opens a case with `about=EXPLORE_ABOUT_PRODUCT`. Fewer opens a case with `about=EXPLORE_ABOUT_SIMULATION`, uses `checked.cause`, and pauses only that target until that case closes. Both pauses that a case can bring are written by the handler of `case_opened`, which knows the number of the case: `paused(why=SIMULATION)` carries it in `case_number`, `paused(why=LIMIT)` follows when `place` has reached `limit`. `case_opened` carries the proof from `checked` (`list_digest`, `list_bytes`, `steps`, `runs`, `came_back`, `finished`), `find`, `version`, `good_version`, target name, and rule text.
- **R7 (one cause, counts, returns):** repeated finds of a cause are counted (saturating) and emit `case_seen` when crossing 10, 100, and 1,000 while a case is open. The count is that of the case: finds before its opening count too, but a case that comes back starts at the find that brought it back. After `case_closed`:
  - `quiet=0` (`repaired`, `not_repaired`): a new case opens with `before` set to the old case number only when the new version has a newer `app_first`, or the same non-zero `app_first` with a newer `screens_first`.
  - `quiet=1` (`right`): stays quiet until a newer `app_first` arrives; a newer `screens_first` on the same app does not reopen it.
  - `quiet=2` (`no_fault`, `rule_wrong`): stays quiet until `rule_changed` with `why=EXPLORE_CHANGE_PERSON` puts the rule live or on trial again (`rule_said` emits this for a person setting `live`, or a person or program setting `trial`).
  - Unknown `app_first` (`0`) never counts as newer.
  - A cause with an open case never waits. A `case_closed` with `no_fault`, `rule_wrong`, or `right` for a case that is not in the book drops the waiting find of its cause; only when there is none is it refused with `EXPLORE_REFUSED_CASE_NOT_OPEN`.
- **R8 (rules on trial):** new rules start in `EXPLORE_STATE_TRIAL` and open no cases. Only `judged` rows on versions with `live=1` add to `good_judged`. At 1,000 (not 999) with no find on a live version and no `EXPLORE_RULE_NOT_COUNTED` row (or `UINT32_MAX` "so often or more") on a live version, the rule emits `rule_changed` to `EXPLORE_STATE_LIVE`. A find on a live version (or on a version that later becomes live) moves the rule to `EXPLORE_STATE_WAITS` for a person. Each version row remembers in `trial_finds` which rules on trial found something there, whatever became of the find and its cause, so a version that goes live later still speaks against them. A person or program that puts a rule back on trial clears this. The rule that moves is the one named by the `found`; for `found_again` it is the rule of the known cause. At most 64 `rule_changed` events are emitted in one step; remaining changes continue on the next `clock.tick` requested via `clock.wake`.
- **R9 (coverage and naming):** `explorebook_rule_status` returns each rule's highest-ranked status per target (`looked` > `not_counted` > `not_checked` > `never_looked`). `rule_named` records the metadata of the newest description (family 4 by `app_first` then `screens_first`; families 1 to 3 prefer versions with screens, then `app_first`). Cases carry `rule_number`, `rule_family`, and `rule_part` so readers can look up the sentence.
- **R1 (case limit):** starts with `limit = 20` and `all_off = 1` (no `switched` yet). Each `case_opened` (product or simulation) increments `cases_since_limit`. When it reaches `limit`, `paused(why=LIMIT, is_on=1)` is emitted and no target reports `explorebook_target_is_on`. Waiting finds remain on the list. Closing cases does not decrement the count. Only `limit_set` with `caller == 1` resets the count, updates `limit`, and clears the limit pause.
- **Caller checks:** any `caller` other than `EXPLORE_CALLER_PERSON` (1) is treated as a program (2). Programs cannot run `limit_set`, set a rule live, say a case is right, close a case as rule wrong, or resume a paused switch. Programs may pause a single target or all targets, turn off a rule when `case_number == 0`, or put a rule back on trial (which emits `why=EXPLORE_CHANGE_PERSON` and clears `quiet=2`).
- **One path for live and replay:** the handlers of `judged`, `found`, `found_again`, `checked`, `case_closed` and `rule_named` run the fold itself on a copy of the book. The fold checks first and changes the book after that, and returns the reason of a refusal. So a refused record leaves the book as it was, live and after a replay. Two exceptions are wanted: a refused find of a rule on trial is still remembered for R8 when its version is known, and a `judged` with more rules than places counts the rows that have one.
- **Refusals:** unsound records (`explore_*_sound`, tail length), a `version` that belongs to another `target` (in `judged`, `found`, `found_again`, `case_closed`, and in `rule_named` for a rule of family 4), a `case_closed` that names another cause or target than its case, and a wrong rule said about the case of another rule give `EXPLORE_REFUSED_CONTRADICTS`. `found_again` gives `EXPLORE_REFUSED_NEEDS_FOLDER` when the book has no find to check for it: the cause is not known, or `found` would put it on the list. Unknown versions (but not in `case_closed`, which carries the ages itself), unlisted finds, cases that are not open, states that are so already and `all_off` give their own `EXPLORE_REFUSED_*` code; `answer_to` is copied when present. `explore.target` has no `refused` in the table of the catalog, so a refused `target` is seen only by `EXPLORE_REFUSED_VERSION_NOT_KNOWN` on the next records of its version.
- **A rule nobody saw** is on trial. `rule_said` can put it live or off at once.
- **Full tables:**
  - `versions[]`: the smallest version number that is off, not live, and named by no waiting find, stored proof or open case gives its place. When all are needed, the new version is not taken.
  - `targets[]`: the smallest target number that is not paused and has no version in use gives its place, with its versions and coverage. When all are needed, a new `target` is not taken, and `switched` is refused with `EXPLORE_REFUSED_VERSIONS_FULL`.
  - `rules[]`: nothing gives its place. `judged`, `found`, `rule_named` and `rule_said` are refused with `EXPLORE_REFUSED_RULES_FULL`.
  - `waits[]`: the oldest waiting find of a paused target gives its place, else `EXPLORE_REFUSED_LIST_FULL`.
  - `causes[]`: the cause seen longest ago goes. Causes with a stored proof or a closed case go only when there are no others. One that waits or has an open case never goes.
- **Differences to the table in the catalog README:**
  - `case_opened` writes `paused` (at most 2), and `found`, `found_again` and `checked` write none.
  - `limit_set` also declares `refused` (at most 1), for a `caller` that is no person or a limit of 0. The ranges of the catalog already keep both out, so it is a second guard.

## Limits and what it does NOT do

- Static memory only; all tables have fixed compile-time capacities.
- It does not create work items, choose targets, run pieces, read blobs, touch files, clocks, or the network.
- It does not modify any catalog or `.lock` file.
- It does not store sentence text from `rule_named`; readers fetch the sentence from the log using `named_seq`.
- Duplicate `checked(end=1)` for a find already removed from `waits[]` is refused with `EXPLORE_REFUSED_FIND_NOT_LISTED`.
- `checked` with `end` 2, 3, or 4 leaves the find waiting until the version is off or 24 hours (`EXPLOREBOOK_DAY_S = 86400`) have elapsed (when both event timestamps are known).
- `case_opened` requires a prior `checked(end=1)` with `list_digest`, `list_bytes`, `steps`, and `runs` set; when `checked(end=1)` arrives for a waiting find whose version is still on, the find stays on `waits[]` only while the target is paused and both `finished == 0` and `came_back < runs`. Otherwise it leaves `waits[]`, stores the proof on the cause (when not blocked), and opens on a later `found` or `found_again` once the rule is live and the target is on.
- When `explore_switched` sets `is_on=0` globally or for a target, it pauses without clearing existing waiting finds.

## Tests

`explorebook_stories_test` tells the 19 stories of the catalog to the book and compares every record it writes and every `= open`, `= rule`, `= words` and `= knows` line. `= dull` and `= rows` belong to `exploreplan`. `tests/explorebook_stories.txt` is a copy of `lib/mod/explore/catalog/tests/explore_stories.txt`, because that package shows its test files to nobody: when the stories change there, copy them again.
