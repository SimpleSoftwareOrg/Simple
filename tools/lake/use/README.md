# tools/lake/use

Builds daily, person-free usage sums from the `visit`, `seen` and `trouble` Parquet tables written by `tools/lake/measure`, and reports multi-day summaries from those sums alone.

```
python3 -I -B tools/lake/use/use.py CONFIG build [--day YYYY-MM-DD] [--dry]
python3 -I -B tools/lake/use/use.py CONFIG report [--from YYYY-MM-DD] [--to YYYY-MM-DD] [--current-version VER] [--kind screens|elements|breakdowns|paths|all]
```

DuckDB is `duckdb==2.0.1` through `uv run --offline`, as in `../tables` and `../measure`. `LAKE_UV` names `uv`; `--dry` needs no DuckDB.

## Configuration

A plain text file. Blank lines and `#` comments are skipped. Paths are absolute or start with `~`.

| Line | Meaning |
|---|---|
| `lake FILE` | required: the `../tables` configuration (reads `lake` and `free`) |
| `program NAME` | required: program name (`1..64` of `a-z0-9_-`, not `batch`); only rows with this `program` are summed |
| `limit N` | optional, default `5`, range `1..1000`: minimum people before counts are shown |
| `agreed YYYY-MM-DD` | required when `limit < 5`: date on which all users agreed to a lower limit |
| `guest ROLE` | optional, up to 64: role number `0..255` treated as guest (limit is always at least `5`) |
| `staff ROLE` | optional, up to 64: role number `0..255` whose person count is never shown |
| `parts VERSION FILE` | optional, up to 64: `measureparts` list (`names 1`, 7 tab-separated columns) for `VERSION` (`-` for empty version) |
| `keep DAYS` | optional, default `731`, range `1..3650`: days `LAKE/use` day files are kept |

A role cannot be both `guest` and `staff`. Unknown words, duplicate entries, invalid dates, or `limit < 5` without `agreed` stop with exit code `2`. An unreadable or malformed `parts` file stops with exit code `4`.

## Files

Reads `LAKE/measure/{visit,seen,trouble}/<yyyy-mm-dd>/{day.parquet,part-*.parquet}` (filtered by `program`, plus `visit` of the day before for sessions crossing midnight) and writes:

| File | Holds |
|---|---|
| `LAKE/use/NAME/screens/<yyyy-mm-dd>.parquet` | opens, sessions, `people_at_most`, ghost taps by kind, `forms_left` per version, screen and role |
| `LAKE/use/NAME/elements/<yyyy-mm-dd>.parquet` | element visibility, use status/counts, ghost taps by kind and `forms_left` per version, screen, element and role |
| `LAKE/use/NAME/breakdowns/<yyyy-mm-dd>.parquet` | one-dimensional counts for `length`, `browser`, `window_size` and `brand` (each alone, never crossed) |
| `LAKE/use/NAME/paths/<yyyy-mm-dd>.parquet` | prefixes of 1 to 8 `(screen, element, kind)` steps taken by at least the limit of sessions and people |
| `LAKE/use/NAME/days/<yyyy-mm-dd>.json` | source record written in the same batch: for `visit`, `seen`, `trouble` and `visit` of the day before, whether rows were present and how many full hundreds (no exact count, no session or mark) |
| `LAKE/use/batch/` | shared temporary batch folder; recovered or removed on the next `build` run (without `--dry`) |

`build` (without `--dry`) holds `use.lock` and then `measure.lock`. If either lock is held by another run, or if `LAKE/measure/batch` exists (an import was cut off), `build` (without `--dry`) stops with exit code `7` without changing `LAKE/use` or repairing the import.

A stored day is built again only when nothing in its source record (`has` or full hundreds of `visit`, `seen`, `trouble`, or `visit` of the day before) became less. Otherwise all stored files of that day stay byte for byte as they were, one line to standard error names the day and kind, and the last line prints how many days were kept as stored (exit `0` for a whole run, `3` when `--day` named that day). A stored day without a valid source record stays as well. Fewer rows inside the same hundred are not noticed. To rebuild a day on purpose, put away the stored files of that day (its four Parquet files and its `days/<yyyy-mm-dd>.json`).

When no row of any target day matches `program`, `build` (without `--dry`) writes a notice to standard error.

`measures.py` removes `LAKE/measure` (the `use` tables after 30 days by default; `machine`, `trace` and `rest` after 14, `few` and `measure/marks` after 90) and old `LAKE/minute/machine` files (after 731 days by default), and never touches `LAKE/use`, so `LAKE/use` stays when the raw rows are gone. `build` skips raw days already older than `keep`, and `keep` removes only old days of this `program`. `build --day YYYY-MM-DD` stops with exit code `3` when no raw `measure` files exist for that non-expired day; any earlier cut-off `LAKE/use/batch` is recovered or cleared first, while the missing day's existing files and `keep` retention stay untouched. `report` reads only `LAKE/use/NAME` and never touches `LAKE/measure`.

Each Parquet output file is written with one DuckDB thread, a total `ORDER BY`, read back before commit, synced, and renamed via `use/batch`. `days/<yyyy-mm-dd>.json` is written as sorted JSON, synced, and renamed in the same batch (without DuckDB, `ORDER BY`, or read-back). Building the same day twice from the same input gives identical bytes.

## The report

Every kind has these columns, only `days_without_number` stands in `elements` alone:

| Column | Meaning |
|---|---|
| `max_day_people_at_most` | the largest day among the days with a number, and nothing about the other days; `0` when nobody is known for every day |
| `days_used` | days on which it was opened or used and the row is not hidden (`few people` and `rare` count as used) |
| `days_without_number` | how many of `days_used` are `few people` or `rare`; such a day had fewer people than its own limit, but maybe more than the largest day |
| `days_not_known` | days that are left out because the row is hidden; see below |
| `people_summary` | `at most N on one day, on D days`, then `, without a number on W of them` when `W` of the `D` days are `few people` or `rare`, then `, not known on X days` when days are left out; or `nobody`, `not known on X days`, `too few`, `staff`, `gone` |

A day is **not known**:
- for `role=all` of a screen or element: when the day is `too_few` (for an element not in `parts`, only on days when it had a known `seen` or known `trouble` event);
- for one role: also when the day has only the `all` row, because the roles were rolled up (`nobody` is known: zero);
- for a bucket: when the day has an `other` or `all` bucket and no row for this one; for the bucket `all`: on every day that shows the split or is `too_few`;
- for a path: on every day on which its version was in use and the path is not listed. Nobody may have taken it, or too few.

`N` is the largest of the `D - W` days with a number. A day keeps the limit it was built with (`build` without `--day` makes every day again whose raw rows are still there and whose source record has not shrunk), and the limit differs between days: when the setting was changed, or with `limit < 5` when a guest or role `0` came on one day only. So a day without a number can have had more than `N` people.

With a day not known:
- `days_used`, `opens` and `sessions` leave that day out. `opens` and `sessions` are the sums of the other days, and empty instead of `0`.
- `visible_count`, `used_count` and all trouble sums are empty.
- `visible_status` and `used_status` say `not_known` instead of `never_visible`, `none` or `rare` (`too_few` when no day at all is known). `counted` and `few people` stay: they were true on at least one day.

In `screens`, the sum of `opens` is also empty when any `ok` day hid `opens` (because only `1..K-1` people opened the screen).

A version that nobody ran on a day has no row for that day, and the day is not counted anywhere.

## Rules and differences from the issue text

- **People are only ever counted for one day.** `report` gives the largest day (`MAX` over days) and the number of days. Days are never summed into people.
- **Restarts.** A non-zero `mark` is keyed by `(hub, start, mark)`, so a person after a restart counts twice (at most so many). A zero `mark` is keyed by `(hub, start, visit)` so anonymous sessions never merge into one person.
- **R15 (minimum people).** For a screen on a day, if `all` people are below `K_all` (`max(5, limit)` when any guest role or unknown role `0` is present, else `limit`), only one row `role=all`, `status=too_few` is emitted with all counts NULL, and each of its elements listed in `parts` or given a known `seen` or known `trouble` event that day also says `too_few` with NULL counts. On an `ok` screen, `opens` counts open events, while the people who opened it are tracked separately in `open_people`: `opens` is `NULL` while `1..K-1` people opened it (`0` stays `0`), and `open_people` also enters the role roll-up check. `seen`/`trouble` sessions without a `visit` row on that day look in the `visit` rows of the day before for `role`, `mark` and (when empty) `version`; they count for `screens`, `elements` and `paths`, while `breakdowns` stays based on same-day `visit` rows so a session is not counted on two days there. A `phase=2` row on the next day with `role=0` and `mark=0` and no same-day `phase=1` inherits `role`, `mark` and empty `version` from the day before. Still not found (or only a zeroed `phase=2` row without a `phase=1` start on either day): role `0` ("not known"), keeping the minimum of `5` when `limit < 5`, and when `staff` is configured, no number of people (`NULL`) on any row that holds such a session. With two or more roles, if any single role is below its limit `K_r` (for screen people, `open_people`, or any non-zero trouble kind), all per-role rows for that screen are omitted and only `role=all` is emitted. A screen on which only one role was present has a row for that role and an equal row `all`.
- **Pages nobody opened.** A screen of the `parts` list without any row that day gets `role=all`, `status=nobody` and zeros, and its elements `never_visible` and `none` with zeros. So `too_few` on a listed screen means 1 to `K-1` people. Zero is the number of no person.
- **Elements.** An element in `parts` for that version with zero visible and zero used on an `ok` screen gets `visible_status=never_visible`, `used_status=none`, and zeros for `visible_count`, `used_count`, and `used_people_at_most`. Without known `trouble` events its `sessions`, `people_at_most`, and trouble columns are also zero; known `trouble` events populate `sessions`, `people_at_most`, and those trouble columns (or `NULL` when suppressed). In both cases `opens` inherits the screen's `opens` (which may be `NULL`), and `people_at_most` is `NULL` on a staff role row or a staff-containing rolled-up screen. An element seen and never used gets `visible_status=counted` (or `rare`/`few people`) and `used_status=none`. Elements receive the screen's suppressed `opens`; when `opens` is `NULL`, `rare` cannot be decided and `few people` is used. When `0 < used_people < K`, counts are NULL and `used_status` is `rare` if `opens` is known, `screen_opens > 0`, and `used_count * 100 <= screen_opens`, else `few people`. With two or more roles, if any role on an element has a suppressed non-zero count, that element rolls up to `role=all`. In multi-day reports, if any included day is suppressed (`few people`/`rare` for elements, or `NULL` trouble on an `ok` screen day), that summed count stays `NULL` instead of counting the suppressed day as `0`. When every day is known (no `too_few` or rolled-up day), an element that nobody used on any day says `people_summary=nobody` with a maximum of `0`, also for staff.
- **Old versions.** Only the `parts` list of each row's own `version` produces `never_visible` rows. In `report --current-version VER`, `VER` must have a `parts` entry in the config (otherwise exit `2`), and an element of another version (`version != VER`) absent from `VER`'s `parts` list is reported with `visible_status`, `used_status` and `people_summary` set to `gone` (never `none` or `never_visible`).
- **Staff.** For any row containing a `staff` role (including `role=all`, breakdowns, or paths whose parent/subtree includes staff), `people_at_most` and `used_people_at_most` are NULL, and in multi-day reports `max_day_people_at_most` is NULL with `people_summary=staff` (including `few people`/`rare` staff elements, joined against `screens` when present). The known zero of an element that nobody used is shown.
- **Ghost taps and forms.** `lib/mod/measure/catalog/measure_catalog.h` defines ghost tap codes 1..6 and `MEASURE_FORM_LEFT = 7`. It has no event code for forms begun or finished, so `forms_begun` and `forms_finished` are always NULL (not fabricated as `0`). On an `ok` screen or element row, any trouble kind seen by `1..K-1` people is NULL; on an element also one that is hidden because of its neighbours (next section).
- **`useparts` name.** The repository's tool is `tools/measure/parts` (`measureparts`), whose list format starts with `names 1`.
- **R16 (no session or mark).** No output file or report holds `visit`, `mark`, `hub`, `file_start`, `start`, `source` or raw row `number`.

## Differencing checks made, and what stays possible

Checked and blocked:
- **Screen role difference (`all - role` and overlap):** if any role on a screen is below its `K_r` for screen people, `open_people`, or any non-zero trouble kind, or if overlapping-role person differences (`all - role`, `sum(roles) - all`, `all - sum(other roles)`, or for 3+ roles `all - union(other roles)`) for `people` or `open_people` fall in `1..K_all-1`, no per-role rows are emitted for that screen; only `all` is emitted.
- **Element role difference (`all - role` and overlap):** if any role on an element has `0 < people < K_r` for visible, used, or trouble counts, or if overlapping-role differences for `people`, `vis_people`, or `used_people` fall in `1..K_all-1`, no per-role rows are emitted for that element; only `all` is emitted.
- **Trouble of a screen minus its elements:** the rest `screen - shown elements` belongs to the hidden elements and to taps without an element. While that rest comes from `1..K-1` people, the shown element with the fewest people is hidden too. This is checked for each trouble kind, for `all` and for each role; a rest of one role hides that kind in all role rows of the element, and its `all` row stays.
- **Breakdown `other` bucket:** buckets below `K` fold into `other`. If `other` has `1..K-1` people, the smallest remaining buckets are folded into `other` until `other` is empty or has at least `K` people (or all fold into `all`).
- **Path prefix difference (`parent - sum(children)` and `parent - child`):** prefixes require at least `K` sessions and `K` people. For every kept prefix, if `0 < sessions(parent) - sum(sessions(kept children)) < K`, or (when not staff-masked) `0 < people(parent) - sum(people(kept children)) < K` or `0 < people(parent) - people(child) < K` for any kept child, the smallest kept child (and its subtree) is dropped until no residual is in `1..K-1`.
- **Staff subtraction:** if a staff role shares a screen, breakdown dimension, or path prefix, `people_at_most` is NULL on the combined row too.
- **Single-person repeated element clicks:** `rare` vs `few people` is decided by integer ratio `used_count * 100 <= screen_opens` without publishing the count.

What stays possible:
- **Seen minus used:** `people_at_most` minus `used_people_at_most` of one element, or the people of a screen minus those who used one of its elements, can say that exactly 1 person did **not** use it. It is not blocked: that would hide the number of every button that nearly everybody uses.
- **App restarts:** a person who restarts the app gets a second key (`(hub, start, mark)`), so 4 people who each restart once appear as `at most 8`. The output says `at most`.
- **Across days:** comparing day D1 and day D2 when a screen or role changes by 1 person can narrow a change across days.
- **Across dimensions of `breakdowns`:** `length`, `browser`, `window_size` and `brand` are not checked against each other, and one person with several sessions on a day can stand in several buckets. So this table alone can give an exact number under the limit. When a dimension has a single bucket, it shows all people of the version. Minus the people of a bucket of another dimension, that is the number of people without that bucket. When a dimension has exactly two buckets, their sum minus all people is the number who stand in both; with more buckets, two of them give only a lower bound of it. Example: 10 people with one brand, 9 with chrome, 5 with edge: 1 person never used chrome, 4 used both. It is not blocked.
- **Across screens:** two screens are not checked against each other either. When everybody opened the first screen (10 people) and 9 opened another one, 1 person did not open it. It is not blocked.
- **Across tables:** two tables are compared only for the trouble of a screen minus its elements (above), and a `too_few` screen hides its elements; no other sum of one table is checked against another table. **The difference of two rows from two tables can be an exact number under the limit:**
  - `breakdowns` minus `paths`: the buckets of one dimension add up to all sessions of a version. Minus the sessions of its listed first steps (`length` 1), that leaves the sessions with a hidden first step or without any step. Example: 6 sessions of 6 people, `a||visible` has 5, screen `b` is `too_few`: 1 session of 1 person began on `b`.
  - `breakdowns` minus `screens`: the sessions or people of a version minus those of one screen are those who did not open it. In the example that is again 1, and it can be the number for a `too_few` screen.
  - `screens` minus `paths`: the sessions that opened a screen but did not begin with it.
  - `screens` minus `elements`: the people who opened a screen but did not see an element.

  It is not blocked: hiding first steps in `paths` would not help, because `screens` gives the same number, and hiding the total or the screen would take away every screen that nearly everybody opens. Whoever may not learn such a number must not get two of these tables, and must not get `breakdowns` or `screens` whole either (see the two points above).
- **Existence of `NULL` vs `0`:** on an `ok` screen, a suppressed trouble kind is `NULL` while zero occurrences is `0`, which shows that somebody experienced it (without giving a count). In the same way `too_few` beside `nobody` shows that 1 to `K-1` people had an event on a listed screen.
- **Exact `role=all` with 2+ large roles:** if a reader knows one role's count from outside the lake, they can still narrow another role.
- **3+ role subset overlaps:** arbitrary subset combinations across 3 or more roles (for example `role_a + role_b - all` when a third role is present) are not exhaustively checked.
- **`mark=0` anonymous visits:** each session without a mark gets its own key (`(hub, start, visit)`), so one anonymous person opening 5 sessions counts as `at most 5`.
- **Overlapping people across kept path children:** if the same people take multiple child branches, `sum(people(kept children))` can exceed `people(parent)`, showing that overlap occurred without giving a count under `K`.
- **`agreed` date syntax:** `agreed YYYY-MM-DD` is checked for presence and valid date syntax, not compared against each built day.

## What it does not do

Advice, screens, names of people, joining use with trace (`tap`, `wire`, `step`) or application events.

## Exit codes

From `../tables/lake_files.py`: `0` done, `1` usage, `2` configuration, `3` lake folder (or `--day` kept as stored), `4` unreadable or malformed `parts` file, `5` too little room, `6` DuckDB or read-back failure, `7` another run holds `use.lock` or `measure.lock`, or `LAKE/measure/batch` is present.

## Tests

```
python3 -B tools/lake/use/tests/test_use_rules.py -v
python3 -B tools/lake/use/tests/test_use.py -v
```
