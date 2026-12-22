# Design note: the factory's event vocabulary

> Status: design note, draft: no catalog header is created from it before the listed open questions are answered. Issue #276. The app shell (#277) locks `factory.task` at scope 1 (`systems/factory_work/task/catalog/task.lock:1-29`) and `factory.foreign` at scope 15 with library entries only; #279 appends `task.asked`, `task.created` and `task.refused` to `factory.task` as kinds 8 to 10, laid out as below.
>
> Every claim about today's code cites `path:line` or `path:first-last`. Anything not settled by the repository or this issue is listed under [Open questions](#open-questions).

## Purpose and constraints

Catalogs are append-only and hash-chained (`docs/architecture.md:404-431`; `lib/rt/evcat/README.md:77-105`). Once an entry merges, its lock line cannot be removed, reordered, or changed, and ranges may only widen (`tools/evlock.py:1078-1104`). The factory's first vocabulary must therefore agree on names, fields, widths, tails, capacities, and crash answers before any catalog is locked.

Hard layout limits enforced by the runtime today:

- **Event head:** `EV_HEAD_BYTES = 32` (`ev_head`: `len` u32 at 0, `kind` u16 at 4, `reserved` u16 at 6, `seq` u64 at 8, `cause` u64 at 16, `time_us` i64 at 24; `lib/rt/evcontract/evcontract.h:9-27`, `docs/architecture.md:346-372`).
- **Fixed part:** at most `EV_MAX_FIXED_BYTES = 256` bytes (`lib/rt/evcontract/evcontract.h:11`); must be a multiple of 8 when the entry has a tail (`lib/rt/evcat/README.md:22`).
- **Total event:** at most `EV_MAX_EVENT_BYTES = 65536` bytes (`32 + fixed_bytes + tail_max_bytes <= 65536`), leaving `EV_MAX_PAYLOAD_BYTES = 65504` (`lib/rt/evcontract/evcontract.h:12-13`, `lib/rt/evcat/README.md:30`).
- **Alignment and padding:** little-endian fixed-width scalars (`u8 u16 u32 u64 i8 i16 i32 i64 char`) or arrays thereof, each at a multiple of its scalar size, covering `[0, fixed_bytes)` with no gaps and explicit unsigned `reserved` fields that must be zero (`docs/architecture.md:435-437`, `lib/rt/evcat/README.md:19-25`). No pointers. No ranges on `reserved` or `char` fields (`lib/rt/evcat/README.md:31`, `tools/evlock.py:840-848`).
- **Tail:** at most one variable tail (`none`, `text`, or `records`). For `text`, `part` fields (`u8`, `u16`, or `u32` scalars) must follow each other in field order and partition the tail exactly (`lib/rt/evcat/README.md:24-29`).
- **Blob hash:** `EV_BLOB_HASH_BYTES = 32` (SHA-256; `lib/rt/evcontract/evcontract.h:17`, `lib/drv/blobs/README.md:5`).
- **Names and prefixes:** `[a-z][a-z0-9_]*` words joined by `.`, 1 to 47 bytes (`lib/rt/evcat/README.md:58-60`). A subsystem catalog `<system>.<subsystem>` uses prefix `<subsystem>.`; a library catalog `<lib>` uses prefix `<lib>.`.
- **Scopes and limits:** at most `EV_MAX_SUBSYSTEMS = 5` subsystems per system (`lib/rt/evdecl/evdecl.h:20`), `EV_MAX_ENTRIES = 4095` entries per catalog (`lib/rt/evdecl/evdecl.h:23`), and `EV_MAX_FIELDS = 64` fields per fixed part (`lib/rt/evdecl/evdecl.h:33`).
- **Effects, `again`, and crashes:** every effect request is stored in the raw event file before the driver acts (`docs/architecture.md:682-683`; issue #284 also requires it to be synced before a child starts). A delivery with `again` true after a crash/restart is **never performed** (`lib/drv/loop/README.md:102-104`). Today, only the HTTPS driver (`lib/drv/https`) answers an `again` delivery: it pushes `outcall.answered` with `HTTPS_AGAIN = 9` (`lib/drv/https/https.h:27-38`, `lib/drv/https/README.md:41`), matching `OUTCALL_DRIVER_OUTCOME_MAX = 9` (`lib/mod/outcall/catalog/outcall_catalog.h:22`). Note that `OUTCALL_OUTCOME_*` (`outcall_catalog.h:24-28`) is the separate codec/`result`/`done` enum; the driver's `0..8` are `ANSWERED`, `UNREACHABLE`, `TLS`, `TIMEOUT`, `TOO_LARGE`, `BAD_ANSWER`, `NO_SECRET`, `BUSY`, and `NO_ROOM` (`lib/drv/https/https.h:27-38`). The blob, clock, console, and socket drivers drop `again` deliveries (`lib/drv/loop/README.md:102-104`, `lib/rt/evhost/README.md:378-380`). `HTTP_CLOSED_UNKNOWN = 5` (`lib/mod/http/catalog/http_catalog.h:59`) is another unknown-outcome code in an existing catalog (not emitted on `again` by the socket driver today). The process driver's `proc.unknown` and the `scm` driver's `scm.committed` (`outcome = 3`) / `scm.pushed` (`outcome = 2`) on `again` are **proposals** for those new drivers.
- **What `evhost` redelivers (and does not):** under stated limit V1 (`lib/rt/evhost/README.md:354-376`), an answer pushed by a driver can be lost. Furthermore, only the last step group's outlets are delivered again with `again` true; a request from an earlier group is not redelivered, and a process that dies between a group's commit and its delivery has lost the group's requests (`lib/rt/evhost/README.md:378-382`). Therefore, every owning module must recover its own unfinished requests at `rt.started` (`lib/rt/evhost/README.md:378-383`) and enforce a deadline on `clock.tick` steps.
- **No secrets, no personal data, no agent output in events:** credentials are named, never carried (`docs/architecture.md:656-665`); personal data is encrypted per person on the client (`docs/architecture.md:650-651`); payloads above the event cap are stored as blobs and referenced by hash and length (`docs/architecture.md:624-646`).

## Decisions

1. **One `factory` system with five subsystems and two generic library catalogs.**
   - `factory.task` owns task lifecycle entries (`task.asked`, `task.created`, `task.refused`, `task.changed`).
   - `factory.run` owns factory-level run lifecycle entries (`run.verdict`, `run.lost`), lists the generic `proc` library catalog (decision 2) and `clock`, and consumes `io.blob_stored` (`lib/drv/blobs/README.md:59-64`; `lib/mod/outcall/README.md:51-53`), `scm.committed` (decision 3), `result.checks_asked`, `result.review_asked` and `result.checks_recorded` (decision 4).
   - `factory.result` owns `result.files_changed`, `result.checks_asked`, `result.checks_recorded`, `result.review_asked`, and `result.review_recorded`, and consumes `scm.committed`, `run.lost`, and the terminal `proc` events and `proc.output_stored` of check and review runs.
   - `factory.git` owns factory-level git/PR/merge-queue entries (`git.commit_lost`, `git.push_lost`, `git.pr_opened`, `git.checks_changed`, `git.merge_queued`, `git.merge_left`, `git.pr_merged`, `git.pr_closed`) and lists `scm` (decision 3), `clock`, `outcall`, and `io` (for commit-message blobs written via `io.blob_part` / `io.blob_close`).
   - `factory.usage` owns `usage.tokens` and `usage.cost`.
   This fits `EV_MAX_SUBSYSTEMS = 5` (`lib/rt/evdecl/evdecl.h:20`) and follows `<system>.<subsystem>` catalog naming (`lib/rt/evcat/README.md:58-60`). Splitting into multiple linked systems (as `docs/architecture.md:920-973` does for the first application) is [Open question 1](#open-questions).

2. **Generic `proc` library catalog carries no factory fields (provisional until #284 lands).**
   A driver is generic library code with no knowledge of the system it serves (`docs/architecture.md:749`, `AGENTS.md:11`). `proc` carries `corr_id` (`u64`, caller-chosen correlation value) instead of `task_id`; `factory.run` keeps the `run_id → {task_id, purpose}` mapping in its own state (`purpose`: agent run, check run, or review run). `proc` defines the 9 entries shared across the `factory.run` ↔ process driver border:
   - Emitted by `factory.run` (outlets to the process driver): `proc.start_wanted`, `proc.kill_wanted`.
   - Emitted by the process driver (inputs to `factory.run`): `proc.started`, `proc.output_stored`, `proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`, and provisional `proc.start_refused` (known not-started refusals).
   Agreement with #284 is checked item by item in [Agreement with #284](#agreement-with-284).

3. **Generic `scm` library catalog for the source-control driver (commit, patch, and push).**
   For the same reason (`docs/architecture.md:749`, `AGENTS.md:11`), commit/patch creation and pushing live in a generic library catalog named `scm` (not `git`, to avoid colliding with `factory.git`'s `git.` prefix, `lib/rt/evcat/README.md:56-60`). No separate issue number is assigned yet for the `scm` driver and its catalog.
   - **Commit and patch after a run exits (lead decision):** `factory.git` emits `scm.commit_wanted` with an opaque `work_tree` handle, `base_commit_oid`, and commit message as a blob (`message_hash`, `message_bytes`). The `scm` driver commits the work tree, writes the unified patch blob via `blobs_put` (`lib/drv/blobs/README.md:59-64`), and answers `scm.committed` (`outcome`: `1 ok` with `commit_oid`, `patch_hash`, `patch_bytes`, and `files_count`; `2 failed`; or `3 unknown`). On `again`: `scm.committed` (`outcome = 3`). On `rt.started` / deadline: `factory.git` emits `git.commit_lost`.
   - **Push:** `scm.push_wanted` receives its `commit_oid` and `work_tree` handle from the `scm.committed` (`outcome = 1`) answer. Because "a driver parses nothing and decides nothing" (`docs/architecture.md:747-748`), `scm.pushed` reports only what a driver can know without reading git's text: `0 accepted` (exit 0), `1 not_accepted` (non-zero exit and a following remote-ref read shows the ref unchanged), `2 unknown` (timeout, remote ref could not be read, remote ref moved, or `again`), and `3 not_started` (`exchanged == 0` only, when the driver itself failed before starting git: credential not resolved, exec failed, bad args). There are no `auth_missing` or `unreachable` kinds; git's text goes to a log blob (`log_hash`, `log_bytes`) written via `blobs_put`.
   Replacing the dedicated `scm` driver with running `git` via `proc` is [Open question 5](#open-questions).

4. **Checks and review are process runs like the agent's own run (lead decision).**
   Checks and review run under the generic process driver; only modules and drivers exist in this design.
   - **Checks:** `factory.result` emits `result.checks_asked` (recording `task_id`, `run_id`, `check_run_id`, `commit_oid`, `suite`) and requests a run through `factory.run` → `proc.start_wanted` with a declared check command. The process driver stores stdout/stderr as blobs itself (`blobs_put`; a driver may call the blob store, a pure module may not, `lib/drv/blobs/README.md:59-64`). From the check run's terminal event and output blob, `factory.result` emits `result.checks_recorded` (pass/fail, counts, `log_hash`, `log_bytes`). If the check run is lost on restart/deadline, `run.lost` closes it.
   - **Review:** `factory.result` emits `result.review_asked` (recording `task_id`, `run_id`, `review_id`, `review_run_id`, `diff_hash`, `reviewer`) and requests a run through `factory.run` → `proc.start_wanted` with a declared review command. `factory.result` emits `result.review_recorded` (`findings_hash`, `findings_bytes`, `findings_count`, `outcome`) from the review run's terminal event and output blob (findings are always a blob; no `findings_in_blob` flag). If the review run is lost on restart/deadline, `run.lost` closes it and `factory.result` emits `result.review_recorded` (`outcome = 3`, `lost`).

5. **Full workflow coverage from task ask through merge and verdicts.**
   The vocabulary covers:
   - Asking for a task: `task.asked` (answered by `task.created` or `task.refused`).
   - Run verdicts: `run.verdict` owned by `factory.run`, computed by a pure function defined in the [verdict table](#run-verdict-rules) below.
   - Commits, patches, files changed, checks, and reviews: `scm.commit_wanted` / `scm.committed`, `result.files_changed`, `result.checks_asked` / `result.checks_recorded`, `result.review_asked` / `result.review_recorded`.
   - Pushes, pull requests, merge queue, and PR completion: `scm.push_wanted` / `scm.pushed`, `git.commit_lost`, `git.push_lost`, `git.pr_opened`, `git.checks_changed`, `git.merge_queued`, `git.merge_left`, `git.pr_merged`, and `git.pr_closed`.
   - Forge state comes from polling via `outcall` on clock ticks (decision 11); **there is no webhook input in the first version**.

6. **`run_id` (`u64`) is the sole identity of a run; no `pid` appears in any event.**
   Each effect request carries `starts` (`u64`, host start count, matching `outcall.request`, `lib/mod/outcall/catalog/outcall_catalog.h:83`) and each answer carries `request_seq` (`u64`, the `seq` of the request event; allowed to be `0` only on `proc.unknown` with `reason = 2` after restart when the new driver sees only the container's `run_id` label, and on `proc.killed` for a kill the driver started itself).

7. **Crash recovery, module-owned lost entries, and reaping orphaned children.**
   Because `evhost` redelivers only the last step group's outlets and can lose an answer even to an `again` delivery (stated limit V1, `lib/rt/evhost/README.md:354-383`), crash handling is defined here in full:
   - **Driver `again` answers (proposals for new drivers):**
     - `proc.start_wanted` delivered `again` → `proc.unknown` (`reason = 1`, `delivered_again`); child is never started.
     - `proc.kill_wanted` delivered `again` → `proc.unknown` (`reason = 1`, `delivered_again`); signal is never re-sent.
     - `scm.commit_wanted` delivered `again` → `scm.committed` (`outcome = 3`, `unknown`); commit is never re-run.
     - `scm.push_wanted` delivered `again` → `scm.pushed` (`outcome = 2`, `unknown`, `exchanged = 1`); push is never re-run.
     - `outcall.request` delivered `again` → `outcall.answered` (`HTTPS_AGAIN = 9`, `exchanged = 1`; `lib/drv/https/https.h:27-38`, `lib/drv/https/README.md:41`).
   - **Module-owned unknown entries at `rt.started` / deadline (required even when no `again` arrives):**
     - `run.lost` (owned by `factory.run`): emitted on `rt.started` for every run whose `proc.start_wanted` has no `proc.started` and no end yet, and when a run's tick deadline passes after its one `proc.kill_wanted` with no answer (#290). A run that had `proc.started` keeps counting: the driver answers it with `proc.unknown` after a restart (#291) or its deadline ends it. Never re-starts or re-kills on its own; late driver events for that run change nothing.
     - `git.commit_lost` (owned by `factory.git`): emitted on `rt.started` for every unfinished `scm.commit_wanted` of the old `starts` value, and on `clock.tick` deadline expiry. Never re-commits on its own; late `scm.committed` events change nothing.
     - `git.push_lost` (owned by `factory.git`): emitted on `rt.started` for every unfinished `scm.push_wanted` of the old `starts` value, and on `clock.tick` deadline expiry. Never re-pushes on its own; late `scm.pushed` events change nothing.
     - `outcall.queue` already emits `outcall.done` with `OUTCALL_OUTCOME_UNKNOWN = 9` at `rt.started` (`lib/mod/outcall/README.md:42, 128`) and `OUTCALL_OUTCOME_LOST = 10` at deadline (`lib/mod/outcall/README.md:41`).
   - **Reaping orphaned children on restart:** before any new run may start after a restart, the process driver finds and stops every child still alive under an old `starts` value (labelled by `run_id`, e.g., a container named by `run_id`) and emits `proc.unknown` (`reason = 2`, `driver_lost_child`) for each. This guarantees the cap on concurrent runs holds and prevents late work from an orphaned container.

8. **A push whose outcome cannot be proven unchanged is `unknown`, never a known failure.**
   `scm.pushed` includes `exchanged` (`u8`, `0..1`), mirroring `lib/mod/outcall/README.md:79` and `lib/drv/https/README.md:74-84`. `exchanged == 0` is permitted only with `outcome = 3` (`not_started`, driver failed before starting git). A non-zero exit is `1` (`not_accepted`) only when a following remote-ref read confirms the ref is unchanged. Any timeout, unreadable remote ref, moved remote ref, or `again` sets `exchanged = 1` and `outcome = 2` (`unknown`).

9. **Agent output bytes never appear in any event; failed chunk stores are recorded.**
   The process driver writes stdout/stderr chunks to the blob store via `blobs_put` (each at most `BLOBS_BYTES_MAX = 1,048,576` bytes, `lib/drv/blobs/README.md:108`) and emits `proc.output_stored` carrying only `run_id`, `stream`, `index`, `length`, and `hash` (`u8[32]`). Chunk `index` increments monotonically for every attempted chunk: if `blobs_put` returns `false` on low space or disk failure (`lib/drv/blobs/README.md:155-162`), the driver does **not** emit `proc.output_stored` for that chunk, skips its index, and sets the corresponding `store_failed` bit in the terminal event's `output_truncated` byte (bit 2 stdout, bit 3 stderr).

10. **Secrets, arguments, agent provider auth, and `caller_id`.**
    - **Credentials named, never carried:** `proc.start_wanted` and `scm.push_wanted` carry `cred_ref` names only (`docs/architecture.md:656-665`), resolved outside the event model.
    - **Arguments and `cwd`:** credentials enter a child only through `cred_ref`, never in `args` or `cwd` (e.g., never `git push https://<token>@...`). `title` and `spec` are issue text and must never be taken from tool output.
    - **Agent runs and provider authentication:** `cred_ref` is allowed only for declared non-agent programs and **must be empty (`cred_ref_bytes == 0`) for untrusted agent runs**, so no agent can read and print a credential. Model-provider authentication for agent runs is **added outside the run's reach** (for example, by an authenticating proxy outside the container, mirroring how the HTTPS driver adds credentials outside the event model, `docs/architecture.md:664-665`).
    - **`caller_id`:** `task.asked` and `task.created` carry `caller_id` (`u64`), a local numeric principal identifier scoped to a local `0600` socket (not a forge login, email, or name, and not personal data). The existing directory identity field is `person u32` (`lib/mod/caller/catalog/README.md:39`); any mapping lives outside the event model.

11. **Pull-request and forge-state polling through `outcall` (no webhooks in v1).**
    PR creation, check polling, merge-queue submission, and PR-state polling all reuse `outcall.want` / `outcall.done` (`lib/mod/outcall/README.md:22-26`) on `clock.tick` intervals. **There is no webhook input in the first version.**
    - **Codec module:** a new forge codec module (`forge_codec`, listed with `outcall` and `clock`) turns `outcall.go` into `outcall.request` and `outcall.answered` into `outcall.result`.
    - **Service and operations:** service number in `1..8` (`lib/mod/outcall/README.md:35-36`); operations `1 = open_pr`, `2 = poll_checks`, `3 = enqueue_merge`, `4 = poll_pr`.
    - **Where PR fields come from:** `outcall.want.arg` is 56 bytes (`lib/mod/outcall/catalog/outcall_catalog.h:15`). `arg` carries `{task_id u64, pr_number u64, commit_oid char[40]}` (56 bytes); `forge_codec` reads `repo`, `head_branch`, `base_branch`, and `title` from its own state folded from `factory.task` / `factory.git` external events.
    - **`done_arg` layout (48 bytes, `OUTCALL_DONE_ARG_BYTES = 48`, `outcall_catalog.h:15`):**
      - For `1 open_pr`, `2 poll_checks`, `3 enqueue_merge`: `{pr_number u64 at 0, position u32 at 8, check_state u8 at 12, reserved u8[35] at 13}`. Because `done_arg` holds no check name, `git.checks_changed.check_name` is empty (`check_name_bytes == 0`) when produced from polling (rollup only).
      - For `4 poll_pr`: `{pr_state u8 at 0, in_merge_queue u8 at 1, close_reason u8 at 2, queue_left_reason u8 at 3 (1 merged, 2 failed_checks, 3 dequeued), reserved u8[4] at 4, merge_commit_oid char[40] at 8}` (`pr_state`: `1 open, 2 merged, 3 closed`). `factory.git` compares each `poll_pr` answer with the previous state and emits `git.merge_left` (when `in_merge_queue` flips `1 -> 0`), `git.pr_merged` (when `pr_state` flips to `2`), and `git.pr_closed` (when `pr_state` flips to `3`).
    - **Non-idempotent `open_pr` recovery:** after `OUTCALL_OUTCOME_UNKNOWN = 9` or `LOST = 10` on `1 open_pr`, `factory.git` does not immediately re-ask `open_pr`; it first issues a lookup (`4 poll_pr` / head-branch lookup) so it does not open a duplicate PR.
    - `factory.git` emits `git.pr_opened` only on `OUTCALL_OUTCOME_OK`; failures, `UNKNOWN = 9`, and `LOST = 10` are in `outcall.done` (`lib/mod/outcall/README.md:77-83`).

12. **No free-text tails (lead decision).**
    All five former free-text tails (`task.refused.detail`, `task.changed.reason`, `run.verdict.detail`, `result.review_recorded.summary`, `scm.pushed.detail`) are removed. Entries carry fixed cause codes plus an optional blob id (`detail_hash` `u8[32]` or `log_hash` `u8[32]` / `findings_hash` `u8[32]`, zeros when unused). This rule covers cause and detail text only: a task's `title` is input data and stays as the entry's text tail, capped at 200 bytes (`1..200` on `title_bytes`). The task `spec` is stored as a blob only (`spec_hash`, `spec_bytes`).

13. **Naming follows existing catalogs (lead decision).**
    Requests end in `_wanted`, matching `signin.keys_wanted` (`lib/mod/signin/catalog/signin.lock:4`), `knowhow.version_wanted` (`systems/house/knowhow/catalog/knowhow.lock:70`), `channels.check_wanted` (`systems/posting/channels/catalog/channels.lock:24`), and `editorial.draft_wanted` (`systems/posting/editorial/catalog/editorial.lock:82`). Asks use `_asked`, matching `call.asked` (`lib/mod/call/catalog/call.lock:98`) and `upload.asked` (`lib/mod/upload/catalog/upload.lock:2`). Separate unknown entries follow `editorial.pub_unknown` (`systems/posting/editorial/catalog/editorial.lock:45`), `viva.unsure` (`systems/outside/viva/catalog/viva.lock:17`), `icash.unsure` (`systems/outside/icash/catalog/icash.lock:17`), and `d1.unsure` (`systems/outside/d1/catalog/d1.lock:16`). This yields `proc.start_wanted`, `proc.kill_wanted`, `scm.commit_wanted`, `scm.push_wanted`, `task.asked`, `result.checks_asked`, `result.review_asked`, and separate `proc.unknown`. Driver and library answers carry an unknown outcome as a code, as `outcall.answered` (`HTTPS_AGAIN`), `outcall.done` (`UNKNOWN`) and `http.closed` (`HTTP_CLOSED_UNKNOWN`) do; the owning subsystem records its conclusion as a separate entry, as `viva.unsure` and `editorial.pub_unknown` do. So `scm.committed` and `scm.pushed` carry `unknown` as an outcome, `git.commit_lost` and `git.push_lost` are the factory's separate entries, and `proc.unknown` is a separate driver entry because #284 lists it.

14. **Monetary costs, commit OIDs, alignment, time, chunk limits, and no force push.**
    - Costs use signed fixed-point `amount_micro` (`i64`, `10^-6` of ISO 4217 currency); no floating point.
    - Commit OIDs use `char[40]` ASCII hex (SHA-1); SHA-256 is [Open question 3](#open-questions).
    - All fixed parts are multiples of 8 bytes (`lib/rt/evcat/README.md:22`; `docs/architecture.md:435-437`).
    - Payloads omit wall-clock event timestamps; the host stamps `ev_head.time_us` once per input (`docs/architecture.md:364-366`).
    - `proc.start_wanted` carries `output_limit_chunks` (`u32`), and all three terminal events (`proc.exited`, `proc.killed`, `proc.timed_out`) carry `stdout_chunks`, `stderr_chunks`, and `output_truncated`.
    - No force-push field (including `--force-with-lease`) exists in `scm.push_wanted`.

## Open questions

Every default below not covered by Decisions 1–14 is labelled **proposed default (agent)**, not a lead decision.

1. **One `factory` system vs. multiple linked systems.** *(proposed default (agent): Option A.)*
   - *Risk:* fills `EV_MAX_SUBSYSTEMS = 5` at once, leaving no room for a separate forge or review subsystem without splitting into a second system later.
   - *Option A (used here):* one system `factory` with 5 subsystems (`task`, `run`, `result`, `git`, `usage`). *Cost:* hits `EV_MAX_SUBSYSTEMS = 5` (`lib/rt/evdecl/evdecl.h:20`) immediately.
   - *Option B:* split into 2–3 systems (e.g., `work`, `exec`, `forge`) communicating over links (`docs/architecture.md:920-973`). *Cost:* more wiring and cross-system route declarations up front, but room to grow.

2. **Task state machine (`from_state`/`to_state`) and `cause_code` enums.** *(proposed default (agent): the 12 states and 22 cause codes in `task.changed` below.)*
   - *Risk:* enum value meanings are permanent once locked, so a missing state (such as `needs_human`) or cause code forces awkward mappings forever.
   - *Risk (review):* no cause for a push not accepted (`scm.pushed` 1) or for checks asked. Values are permanent once locked. (`21 push_not_accepted` is added below; checks asked remains open.)
   - *Option A:* lock the 12 states (`0 new`..`11 needs_human`, including `reviewing` and `in_merge_queue`) and 22 cause codes (`0..21`) listed under `task.changed`. *Cost:* must agree on exact state transitions before locking.
   - *Option B:* collapse intermediate states (e.g., fold `reviewing` and `in_merge_queue` into `verifying` / `waiting_pr`). *Cost:* fewer states, less direct visibility in `task.changed`.

3. **Git SHA-256 repositories (`commit_oid` width).** *(proposed default (agent): Option A.)*
   - *Risk:* cannot hold 64-byte SHA-256 OIDs without adding v2 versions of every `scm.*`, `result.*`, and `git.*` entry that carries an OID.
   - *Option A (used here):* `commit_oid` is `char[40]` (ASCII hex SHA-1; note `char` cannot carry a range, `lib/rt/evcat/README.md:31`). *Cost:* SHA-256 requires new v2 entries (`docs/architecture.md:412-413`).
   - *Option B:* widen `commit_oid` to `char[64]` plus `oid_len` (`u8`). *Cost:* +25 bytes (+32 once aligned) on `scm.*`, `result.*`, and `git.*` entries.
   - *Option C:* store binary `u8[32]` plus `oid_len` (`u8`). *Cost:* smaller than hex now, avoids v2 later, less human-readable in raw dumps.

4. **Whether the process driver enforces wall time / deadline itself.** *(proposed default (agent): Option A, matching #284's request for `timed out`.)*
   There is a tension between `docs/architecture.md:747-748` ("Protocols, retries, deadlines and what is in flight are pure modules") and `lib/drv/https/README.md:57` ("`start_by_us` and `deadline_us` decide nothing") versus #284's ask for `proc.timed_out`.
   - *Option A:* the process driver enforces `wall_limit_ms` locally (safety net even if the host stalls) and emits `proc.timed_out`; `factory.run` also enforces a `clock.tick` deadline for recovery. *Cost:* bends the pure-module deadline rule for process isolation.
   - *Option B:* only `factory.run` enforces deadlines on `clock.tick` and sends `proc.kill_wanted` (`reason = timeout_policy`); drop `proc.timed_out` and `wall_limit_ms` from `proc`. *Cost:* requires #284 to drop `timed out`.

5. **Dedicated `scm` driver vs. running `git` through the process driver.** *(Decided by Decision 3: Option A.)*
   - *Option A (used here):* a generic `scm` driver consumes `scm.commit_wanted` and `scm.push_wanted` and emits `scm.committed` and `scm.pushed`. *Cost:* another driver to implement, test, and fuzz.
   - *Option B:* execute `git` via `proc.start_wanted` with declared non-agent programs. *Cost:* `factory.git` must interpret exit codes and output blobs rather than typed `scm.*` events.

6. **Entry naming convention (`_wanted` vs. `_requested`; separate `proc.unknown`).** *(Decided by Decision 13.)*
   - *Risk (now retired):* departing from `_wanted` on incorrect citations would have permanently split the factory's naming style from existing catalogs (`lib/mod/outcall/catalog/outcall.lock:2,12`, `lib/mod/http/catalog/http.lock:35`, `lib/mod/signin/catalog/signin.lock:4`, `systems/house/knowhow/catalog/knowhow.lock:70`, `systems/posting/channels/catalog/channels.lock:24`, `systems/posting/editorial/catalog/editorial.lock:45,82`).
   - *Resolution:* requests use `_wanted`, asks use `_asked`, and `proc.unknown` is a separate entry (matching `editorial.pub_unknown`, `viva.unsure`, `icash.unsure`, `d1.unsure`).

7. **Policy at the chunk cap (`output_limit_chunks`).** *(proposed default (agent): Option A.)*
   - *Option A:* stop storing further chunks for that stream, set `output_truncated` bit 0/1, and continue draining stdout/stderr so the child completes cleanly. *Cost:* child keeps running if it only meant to be noisy.
   - *Option B:* kill the child when the chunk cap is hit (adding a `cap_policy` bit to `proc.start_wanted`). *Cost:* one more field to agree on with #284, and risks aborting a run that produced verbose logs.

8. **Initial cap of 4 concurrent runs.** *(proposed default (agent): 4, tunable at init per `AGENTS.md:11`.)*
   No benchmark yet backs 4.
   - *Risk (review):* 32 containers of agents need tens to hundreds of GB of RAM. Built literally, this can overcommit the host. The cap should come from host memory (Option B) or start small.
   - *Option A:* start at 4 concurrent active runs (container/process memory and disk permitting). *Cost:* may overcommit small hosts or underuse large ones.
   - *Option B:* size from host RAM/CPU at startup via init config. *Cost:* same catalog layout, operator must supply the cap explicitly.

9. **Explicit "not started" refusal answer at the run border.** *(proposed default (agent): Option A — `proc.start_refused` is laid out provisionally below.)*
   A driver at its run limit, a program not on the allowlist, or a failed `exec` are **known not-started** outcomes, whereas `proc.unknown` means the child *may* have run.
   - *Option A:* include provisional `proc.start_refused` (`run_id`, `request_seq`, `reason`: `1 at_limit`, `2 program_not_allowed`, `3 bad_cwd`, `4 exec_failed`, `5 bad_args`). *Cost:* one more `proc` entry (9 total) to agree on with #284.
   - *Option B:* extend `proc.exited` with `term_kind = 3` (`not_started`). *Cost:* mixes non-runs into `proc.exited` where resource fields are all zero.

10. **Process driver output chunk size vs. `BLOBS_BYTES_MAX`.** *(proposed default (agent): Option A.)*
    `proc.output_stored.length` is bounded `1..1048576` (`lib/drv/blobs/README.md:108`).
    - *Risk (review):* output is neither durable nor visible until 1 MiB accumulates. A run that crashes loses its tail, and the live view stalls, unless a timer flush is required. The flush should be part of the default, not a cost.
    - *Option A:* allow chunks up to 1 MiB. *Cost:* higher memory/latency before a chunk is durable and visible unless the driver also flushes on a timer.
    - *Option B:* cap chunks at 64 KiB or 256 KiB in the driver while keeping the event bound `1..1048576`. *Cost:* more `proc.output_stored` events per megabyte of output.

11. **Blob retention and garbage collection.** *(proposed default (agent): Option A, matching current driver.)*
    Today the blob driver removes no blob (`lib/drv/blobs/README.md:95, 194`).
    - *Risk (review):* up to 8 GiB per run with no removal. When the disk fills, `blobs_put` fails and output is lost (`store_failed`).
    - *Option A:* keep all blobs indefinitely. *Cost:* unbounded disk growth (up to 8 GiB per run at 4,096 × 1 MiB × 2 streams).
    - *Option B:* define retention/archiving outside the event model after proving no stored record needs the hash (`lib/drv/blobs/README.md:194`). *Cost:* missing blobs become a normal read outcome (`docs/architecture.md:643-644`).

12. **`usage.cost` rounding and which module emits usage entries.** *(proposed default (agent): Option A, `amount_micro`.)*
    - *Option A:* `amount_micro` (`i64`, `10^-6`). *Cost:* minor rounding on single tiny requests.
    - *Option B:* `amount_nano` (`i64`, `10^-9`). *Cost:* same 8-byte width, holds up to ±9.2 billion currency units.
    Also confirm which module parses provider usage reports from run output (or API replies) to emit `usage.tokens` and `usage.cost`.

13. **Free-text `detail` / `reason` / `summary` tails.** *(Decided by Decision 12.)*
    - *Risk (now retired):* free-text tails risked leaking tool stderr, stdout, or URLs into permanent events and contradicted an earlier draft of the entries.
    - *Resolution:* all five free-text tails are removed in favor of fixed cause codes plus optional blob hashes (`detail_hash`, `log_hash`, `findings_hash`).

14. **What frees a slot in the 4,096-task table.** *(proposed default (agent): Option A.)*
    - *Risk (review):* duplicate detection cannot see finished tasks, so a re-asked issue spawns duplicate work and duplicate PRs.
    - *Option A:* free a slot immediately when a task reaches a terminal state (`done`, `failed`, `cancelled`). *Cost:* duplicate detection (`task.refused` reason 2) cannot see finished tasks in the live table.
    - *Option B:* evict the oldest terminal task (FIFO) only when arriving at capacity; refuse with `task.refused` (`reason = 1`) only if all 4,096 slots are non-terminal. *Cost:* slightly more eviction logic in the fold.
    - *Option C:* keep terminal tasks until an explicit archive/prune event. *Cost:* without pruning, the table fills permanently.

15. **Artifacts larger than one blob (`BLOBS_BYTES_MAX = 1,048,576`).** *(proposed default (agent): Option A.)*
    - *Risk:* a reviewer given a truncated diff can approve changes it never saw.
    - *Option A:* refuse specs > 1 MiB with `task.refused` (`bad_spec`); refuse/flag diffs, check logs, and review findings > 1 MiB rather than silently truncating a diff under review. *Cost:* zero new blob format; very large artifacts cannot be reviewed as one blob.
    - *Option B:* store a manifest blob listing ordered ≤ 1 MiB chunk hashes and total length. *Cost:* needs a manifest format and reader support within `EVSTEP_BLOB_WINDOWS = 2` (`lib/drv/blobs/README.md:89-92`).
    - *Option C:* raise `BLOBS_BYTES_MAX`. *Cost:* larger static buffers in `blobs` and `blobs_windows` (`lib/drv/blobs/README.md:188-190`).

16. **Runtime `EV_REFUSED_*` vs. `task.refused` for malformed inputs.** *(proposed default (agent): runtime refuses structural/range errors; `task.refused` records domain errors.)*
    `evcat_layout` and `evcat_values` reject structurally invalid payloads at `evhost_push` (`lib/rt/evcat/README.md:160-167`), while `task.refused` records domain-level refusals (capacity, policy, duplicates).

17. **Input path for `task.asked` and task cancellation.** *(proposed default (agent): edge driver/module to be defined with the task intake milestone.)*
    This note does not yet name the edge driver/parsing module that produces `task.asked`, nor an input entry for operator cancellation (`cause_code = 19 operator_cancel`). Issue text in `task.asked`/`task.created` (`title`, `spec`) can hold personal data; confirm whether the intake edge strips/accepts it. No entry yet carries the task's allowed path list used by the `needs_wider_scope` rule, or says who creates the work tree named by `proc.start_wanted.cwd` and `scm.*.work_tree`.

18. **Minor catalog details to confirm before locking.**
    - `border = EV_EXTERNAL` vs. `EV_INTERNAL` for internal-only entries like `task.changed` (`docs/architecture.md:406-409`; border is not in the entry hash, `lib/rt/evcat/README.md:88`).
    - `proc.unknown.request_kind` / `run.lost.request_kind`: library catalogs define no kind numbers (`lib/mod/http/catalog/README.md:4`), so `request_kind` depends on the listing system's wiring.
    - `output_limit_bytes` / `output_limit_chunks` value `0` = driver default means replay cannot tell from the event alone which cap applied unless the module always writes explicit non-zero values.
    - Container image, mounts, network policy, and CPU count are treated as driver-side program-allowlist configuration rather than per-event fields.
    - `git.checks_changed.check_name`, `result.files_changed.paths`, `result.checks_asked.suite`, `result.review_asked.reviewer`, and `usage.tokens.{model,provider}` are structured identifier/path tails from outside or allowlisted sources (not free-text diagnostics); confirm each tail's sanitization rule before locking.

## Agreement with #284

Checked item by item against issue #284's quoted process-driver requirements:

| #284 requirement | Entry / field in this note | Verdict |
|---|---|---|
| start requested: run id | `proc.start_wanted.run_id` (`u64`) | agrees |
| start requested: program by name from a declared list | `proc.start_wanted.program_bytes` (tail part 1) | agrees |
| start requested: arguments | `proc.start_wanted.arg_count`, `args_bytes` (tail part 4) | agrees |
| start requested: limits | `wall_limit_ms`, `cpu_limit_ms`, `mem_limit_bytes`, `output_limit_bytes`, `output_limit_chunks` | agrees |
| started | `proc.started` | agrees |
| output stored (run, stream, index, length, hash) | `proc.output_stored` (`run_id`, `stream`, `index`, `length`, `hash`) | agrees |
| exited: status or signal | `proc.exited` (`term_kind`, `exit_code`, `signal`) | agrees |
| exited: wall time | `proc.exited.wall_time_us` | agrees |
| exited: resource use | `proc.exited` (`user_time_us`, `sys_time_us`, `max_rss_bytes`) | agrees |
| kill requested | `proc.kill_wanted` | agrees |
| killed | `proc.killed` | agrees |
| timed out | `proc.timed_out` (see tension in [OQ 4](#open-questions)) | agrees |
| unknown | `proc.unknown` | agrees |
| "A pid is never an identity; the run id is." | Decision 6; no `pid` in any entry | agrees |
| "The request is stored and synced before the child starts; a start delivered `again` is answered `unknown` and never started." | Purpose & Decision 7; `proc.unknown` (`reason = 1`); note `docs/architecture.md:682-683` says "stored", while "synced" comes from #284 | agrees |

**Beyond #284's list (items #284 must accept or revise before locking):**
- `_wanted` naming (`proc.start_wanted`, `proc.kill_wanted`) per Decision 13
- `starts` (`u64`) on `proc.start_wanted`, `proc.started`, `proc.kill_wanted`
- `request_seq` (`u64`) on every answer (`proc.started`, `proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`, `proc.start_refused`; `0` allowed on `proc.unknown` with `reason = 2` and on a driver-initiated `proc.killed`)
- `corr_id` (`u64`) on `proc.start_wanted` (replaces `task_id`; no factory field in `proc`)
- `deadline_us` (`i64`) on `proc.start_wanted`
- `cwd` and `cred_ref` tail parts on `proc.start_wanted`
- `arg_count` (`u16`), `stream_mask` (`u8`), and `output_limit_chunks` (`u32`) on `proc.start_wanted`
- `grace_ms` (`u32`) and `reason` codes (`1..4`) on `proc.kill_wanted`
- `reason` codes (`1..4`) on `proc.killed`
- `wall_limit_ms` (`u32`), `signal` (`i32`), and `killed_cleanly` (`u8`) on `proc.timed_out`
- `term_kind` (`u8`) on `proc.exited`
- `stdout_chunks`, `stderr_chunks`, and `output_truncated` (including `store_failed` bits) on `proc.exited`, `proc.killed`, `proc.timed_out`
- `request_kind` (`u16`) and `reason` codes (`1 delivered_again`, `2 driver_lost_child`, `3 wait_failed`) on `proc.unknown`
- Provisional `proc.start_refused` entry for known not-started refusals ([OQ 9](#open-questions))
- Reaping children still alive under old `starts` values on restart before any new run starts (Decision 7)

## Run verdict rules

`run.verdict` is emitted by `factory.run` as a pure function over its inputs (`proc` terminal events, `run.lost`, the last output chunk read via `blobs_window` within `EVSTEP_BLOB_WINDOWS = 2`, `scm.committed`, and `result.checks_recorded`). Rules are evaluated in table order; first match wins:

| Priority | Verdict | Code | Triggering input |
|---:|---|---:|---|
| 1 | `timeout` | 8 | `proc.timed_out` (driver ended the process at deadline), or `proc.killed` with `reason == 2` (`timeout_policy`) |
| 2 | `crashed` | 9 | `proc.unknown`, `run.lost`, `proc.start_refused` (except `reason == 1`, `at_limit`, which requeues the task), `proc.exited` with `term_kind == 2` (signal), or non-zero `exit_code` with no harness result line in the last output chunk |
| 3 | `auth` | 6 | Harness result code in the last output chunk reports authentication failure |
| 4 | `quota` | 7 | Harness result code in the last output chunk reports quota / rate-limit exhaustion |
| 5 | `needs_wider_scope` | 3 | A path in `result.files_changed` lies outside the task's allowed path list (where that list is carried: [OQ 17](#open-questions)) |
| 6 | `incomplete` | 4 | `scm.committed` reports an empty patch (`files_count == 0` / `patch_bytes == 0`), or the harness result line reports incomplete |
| 7 | `stuck` | 5 | The configured hop limit is reached while `result.checks_recorded.overall` is still `2 failed` / `3 error` / `4 timed_out` |
| 8 | `checks_failed` | 2 | `result.checks_recorded.overall` is `2 failed`, `3 error`, or `4 timed_out` (hop limit not yet reached) |
| 9 | `done` | 1 | None of the above matched; patch is non-empty and checks passed (`overall == 1`) |

A start refused at the run limit (`proc.start_refused` with `reason == 1`, `at_limit`) gets no `run.verdict`: the run is withdrawn and its task stays `queued`.

## Capacities

Static memory requires every table to have a declared cap and a defined behaviour when full (`docs/architecture.md:325-334`). Initial capacities below are tunable at init (`AGENTS.md:11`) and not hardcoded into catalog layouts:

| Resource | Initial cap | At the cap | One past the cap |
|---|---|---|---|
| Tasks held in state (`factory.task`) | **4,096** live slots (freeing rule: [OQ 14](#open-questions)) | New task accepted | Emit `task.refused` with `reason = 1` (`capacity_tasks`); no state allocated, no run started |
| Runs held at once (`factory.run` / process driver) | **4** concurrent active runs ([OQ 8](#open-questions)) | 4th run starts normally | Do not emit `proc.start_wanted`; task stays in `queued` until a slot frees. A driver at its own limit emits `proc.start_refused` (`reason = 1`, `at_limit`), never `proc.unknown`. On restart, orphaned children of old `starts` are stopped before any new run starts (Decision 7) |
| Output chunks per run (`proc.output_stored`) | **4,096** chunks per stream (`output_limit_chunks`; stdout and stderr counted separately; up to 8 GiB per run at 1 MiB max chunk size, usually capped lower by `output_limit_bytes`) | Chunk stored and `proc.output_stored` emitted | Stop storing further chunks for that stream, set bit 0/1 in terminal `output_truncated`; continue draining or kill per [OQ 7](#open-questions) |
| Outcall queue (`outcall.queue`) | **16** wants per subsystem, **8** services (`lib/mod/outcall/README.md:136-137`) | Want queued | `outcall.done` (`LIMITED`) at once; polling many PRs must pace itself |
| Open blob streams in `lib/drv/blobs` | **8** (`BLOBS_STREAMS`, `lib/drv/blobs/README.md:110`) | Opened | First part answered `IO_STORED_LIMIT` (`outcome = 2`, `lib/drv/blobs/README.md:137`) |
| Parts per blob stream | **1,024** (`BLOBS_PARTS_MAX`, `lib/drv/blobs/README.md:109`) | Stored | Part ends its stream, answered `IO_STORED_LIMIT` (`lib/drv/blobs/README.md:137`) |
| Max blob size | **1,048,576** bytes (`BLOBS_BYTES_MAX`, `lib/drv/blobs/README.md:108`) | Stored | Refused (`IO_STORED_LIMIT` for parts; `false` for `blobs_put`) |

## Effect request–answer mapping

Every request that crosses a border lists all events that can answer it, including both `again` handling and module-owned `rt.started` / deadline recovery (`lib/drv/loop/README.md:102-104`, `lib/rt/evhost/README.md:354-383`, `docs/architecture.md:682-683`):

| Request event | Owner (emitter) | Consumer / Driver | Possible answers | On `again` after crash | On `rt.started` / deadline (module recovery) |
|---|---|---|---|---|---|
| `task.asked` | Client / edge | `factory.task` | `task.created` or `task.refused` | N/A (input event) | N/A (handled synchronously) |
| `proc.start_wanted` | `factory.run` | Process driver (#284) | `proc.start_refused` (known not started), OR `proc.started`, `proc.output_stored` (0..N), then at most one of `proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown` | Proposed: `proc.unknown` (`reason = 1`); child **never** started | `factory.run` emits **`run.lost`** (`reason = 1` restarted / `2` deadline); driver stops old-`starts` children before any new run starts |
| `proc.kill_wanted` | `factory.run` | Process driver (#284) | At most one of `proc.killed`, `proc.exited`, `proc.timed_out`, `proc.unknown` | Proposed: `proc.unknown` (`reason = 1`); signal **never** re-sent | `factory.run` emits **`run.lost`** (`reason = 1` / `2`); late driver events ignored |
| `result.checks_asked` | `factory.result` | `factory.run` → `proc` driver | `result.checks_recorded` (from check `proc` run's terminal event & output blob) | Covered by `proc.start_wanted` `again` rule | `run.lost` ends the check run; `result.checks_recorded` (`overall = 3 error`) closes the wait; a start refused with `reason == 1`, `at_limit`, is requeued, not closed as `overall = 3 error` |
| `result.review_asked` | `factory.result` | `factory.run` → `proc` driver | `result.review_recorded` (from review `proc` run's terminal event & output blob) | Covered by `proc.start_wanted` `again` rule | `run.lost` ends the review run; `result.review_recorded` (`outcome = 3 lost`) closes the wait |
| `scm.commit_wanted` | `factory.git` | `scm` driver | At most one `scm.committed` (`1 ok`, `2 failed`, `3 unknown`) | Proposed: `scm.committed` (`outcome = 3`, `unknown`); commit **never** re-run | `factory.git` emits **`git.commit_lost`** (`reason = 1` / `2`); late `scm.committed` ignored |
| `scm.push_wanted` | `factory.git` | `scm` driver | At most one `scm.pushed` (`0 accepted`, `1 not_accepted`, `2 unknown`, `3 not_started`) | Proposed: `scm.pushed` (`outcome = 2`, `exchanged = 1`); push **never** re-run | `factory.git` emits **`git.push_lost`** (`reason = 1` / `2`); late `scm.pushed` ignored |
| `outcall.want` (op 1 `open_pr`, 2 `poll_checks`, 3 `enqueue_merge`, 4 `poll_pr`) | `factory.git` | `outcall.queue` (`lib/mod/outcall/README.md:22-24`) | `outcall.done` (`outcome = 0..10`; `outcall_catalog.h:22-28`, `lib/mod/outcall/README.md:73, 77-83, 141-142`) | N/A (module request) | `outcall.queue` emits `outcall.done` (`OUTCALL_OUTCOME_UNKNOWN = 9` at `rt.started`, `OUTCALL_OUTCOME_LOST = 10` at deadline; `lib/mod/outcall/README.md:41-42, 128`) |
| `outcall.request` (forge HTTP call) | `forge_codec` | HTTPS client driver | `outcall.answered` (`https_outcome` `0..8` known, `9` `HTTPS_AGAIN`; `lib/drv/https/https.h:27-38`) | `outcall.answered` (`HTTPS_AGAIN = 9`, `exchanged = 1`; `lib/drv/https/README.md:41`) | `outcall.queue` closes call via `outcall.done` (`UNKNOWN` / `LOST`) |
| `io.blob_part` / `io.blob_close` | Module writing a blob (e.g., commit message) | `lib/drv/blobs` | `io.blob_stored` (`outcome = 0` OK, `1..4` failure; `lib/drv/blobs/README.md:42-56, 134-139`) | Dropped by driver; no `io.blob_stored` (`lib/drv/blobs/README.md:153-154`) | Owner ends wait as "not stored" at `rt.started` and at 60 s `clock.tick` deadline (`lib/drv/blobs/README.md:174-183`) |
| `blobs_put` (driver-to-driver) | Process / `scm` driver | `lib/drv/blobs` | `io.blob_stored` pushed to asking system (`lib/drv/blobs/README.md:59-64`); `false` on failure (`:155-162`) | N/A (not an outlet) | On `false`, process driver sets `store_failed` bit in terminal `output_truncated`, skips chunk index, and emits no `proc.output_stored` |

## Security, privacy, and blob invariants

- **No secrets in events:** no field in any of the 34 entries holds a password, API key, bearer token, SSH key, or webhook secret. `proc.start_wanted` and `scm.push_wanted` carry `cred_ref` names only (`docs/architecture.md:656-665`).
- **No credentials in `args`, `cwd`, or agent environments:** credentials enter a child only through `cred_ref`, never in `args` or `cwd`. `cred_ref` must be empty for untrusted agent runs; model-provider auth is added outside the run's reach (Decision 10).
- **No free-text tails:** all diagnostic details use fixed cause codes plus optional blob hashes (`detail_hash`, `log_hash`, `findings_hash`; Decision 12).
- **No agent output in events:** `proc.output_stored` holds only `run_id`, `stream`, `index`, `length`, and `hash` (`u8[32]`). One exception (#293): `run.output.window` answers a screen's request for at most 48 lines of a run's output with those lines in a text tail, cleaned (valid UTF-8, no control bytes, colour codes stripped, lines cut at 1,024 bytes); see `systems/factory_work/run/run_output/README.md`.
- **No personal data in events:** `caller_id` is a local numeric principal id on a local `0600` socket (not a forge login, email, or name). Personal data in Simple is encrypted per person on the client (`docs/architecture.md:650-651`). Issue text in `task.asked`/`task.created` is noted in [OQ 17](#open-questions).
- **No large inline blobs:** large task specs, unified diffs, file manifests, check logs, git push logs, commit messages, and review findings are stored as blobs and referenced by 32-byte SHA-256 hash ([OQ 15](#open-questions)).

## Catalog summary

All 34 entries fit within `EV_MAX_FIXED_BYTES = 256` and `EV_MAX_EVENT_BYTES = 65536`:

| Catalog | Entry | Owner | Fixed (B) | Tail form & max (B) | Total max with 32 B head |
|---|---|---|---:|---:|---:|
| `factory.task` | `task.asked` | Client emits; `factory.task` consumes | 72 | text, 520 | 624 |
| `factory.task` | `task.created` | `factory.task` | 88 | text, 520 | 640 |
| `factory.task` | `task.refused` | `factory.task` | 56 | none | 88 |
| `factory.task` | `task.changed` | `factory.task` | 56 | none | 88 |
| `proc` (library, #284) | `proc.start_wanted` | `factory.run` emits; #284 consumes | 80 | text, 65,424 | 65,536 |
| `proc` (library, #284) | `proc.started` | Process driver (#284) | 24 | none | 56 |
| `proc` (library, #284) | `proc.output_stored` | Process driver (#284) | 56 | none | 88 |
| `proc` (library, #284) | `proc.exited` | Process driver (#284) | 72 | none | 104 |
| `proc` (library, #284) | `proc.kill_wanted` | `factory.run` emits; #284 consumes | 24 | none | 56 |
| `proc` (library, #284) | `proc.killed` | Process driver (#284) | 40 | none | 72 |
| `proc` (library, #284) | `proc.timed_out` | Process driver (#284) | 48 | none | 80 |
| `proc` (library, #284) | `proc.unknown` | Process driver (#284) | 24 | none | 56 |
| `proc` (library, #284) | `proc.start_refused` | Process driver (#284, provisional) | 24 | none | 56 |
| `factory.run` | `run.verdict` | `factory.run` | 64 | none | 96 |
| `factory.run` | `run.lost` | `factory.run` | 40 | none | 72 |
| `factory.result` | `result.files_changed` | `factory.result` | 152 | text, 65,352 | 65,536 |
| `factory.result` | `result.checks_asked` | `factory.result` | 72 | text, 64 | 168 |
| `factory.result` | `result.checks_recorded` | `factory.result` | 88 | text, 64 | 184 |
| `factory.result` | `result.review_asked` | `factory.result` | 72 | text, 64 | 168 |
| `factory.result` | `result.review_recorded` | `factory.result` | 80 | none | 112 |
| `scm` (library) | `scm.commit_wanted` | `factory.git` emits; `scm` driver consumes | 104 | text, 128 | 264 |
| `scm` (library) | `scm.committed` | `scm` driver | 104 | none | 136 |
| `scm` (library) | `scm.push_wanted` | `factory.git` emits; `scm` driver consumes | 64 | text, 512 | 608 |
| `scm` (library) | `scm.pushed` | `scm` driver | 104 | none | 136 |
| `factory.git` | `git.commit_lost` | `factory.git` | 40 | none | 72 |
| `factory.git` | `git.push_lost` | `factory.git` | 40 | none | 72 |
| `factory.git` | `git.pr_opened` | `factory.git` | 64 | text, 384 | 480 |
| `factory.git` | `git.checks_changed` | `factory.git` | 64 | text, 128 | 224 |
| `factory.git` | `git.merge_queued` | `factory.git` | 64 | none | 96 |
| `factory.git` | `git.merge_left` | `factory.git` | 64 | none | 96 |
| `factory.git` | `git.pr_merged` | `factory.git` | 56 | none | 88 |
| `factory.git` | `git.pr_closed` | `factory.git` | 64 | none | 96 |
| `factory.usage` | `usage.tokens` | `factory.usage` | 56 | text, 96 | 184 |
| `factory.usage` | `usage.cost` | `factory.usage` | 32 | none | 64 |

## Entry definitions

Every entry uses little-endian fixed-width scalars, no pointers, explicit zeroed `reserved` fields, `border = EV_EXTERNAL` (see [OQ 18](#open-questions)), and `use = EV_CONSUMED`. Sizes show `head (32) + fixed + tail_max = total_max`.

---

### Tasks (`factory.task`)

#### `task.asked`

- **Owning system:** client/edge emits; `factory.task` consumes.
- **Answered by:** `task.created` or `task.refused` (each carries `request_seq` matching this event's `seq`).
- **Tail:** `text`, max `520` bytes (parts 1..4 in field order: `issue_ref`, `repo`, `branch`, `title`). The spec is stored as a blob only (`spec_hash`, `spec_bytes`).
- **Size arithmetic:** `8 + 8 + 32 + 8 + 2 + 2 + 2 + 2 + 1 + 1 + 6 = 72` fixed bytes (`72 % 8 == 0`). Tail max: `64 + 128 + 128 + 200 = 520`. Total max: `32 + 72 + 520 = 624`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `parent_task_id` | `u64` | 8 | `plain` | `0` for root task |
| 8 | `caller_id` | `u64` | 8 | `plain` | local numeric principal id on `0600` socket (Decision 10) |
| 16 | `spec_hash` | `u8[32]` | 32 | `plain` | SHA-256 of spec blob ([OQ 15](#open-questions)) |
| 48 | `spec_bytes` | `u64` | 8 | `plain` | byte size of spec blob |
| 56 | `issue_ref_bytes` | `u16` | 2 | `part` | `0..64`; tail part 1 |
| 58 | `repo_bytes` | `u16` | 2 | `part` | `1..128`; tail part 2 (logical repo name, no credentials) |
| 60 | `branch_bytes` | `u16` | 2 | `part` | `1..128`; tail part 3 (base branch) |
| 62 | `title_bytes` | `u16` | 2 | `part` | `1..200`; tail part 4 (issue title, never tool output) |
| 64 | `priority` | `u8` | 1 | `plain` | `0..3`: 0 low, 1 normal, 2 high, 3 urgent |
| 65 | `source` | `u8` | 1 | `plain` | `1..4`: 1 issue, 2 cli, 3 retry, 4 internal |
| 66 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `task.created`

- **Owning system:** `factory.task`.
- **Tail:** `text`, max `520` bytes (parts 1..4 in field order: `issue_ref`, `repo`, `branch`, `title`). The spec is stored as a blob only (`spec_hash`, `spec_bytes`).
- **Size arithmetic:** `8 + 8 + 8 + 8 + 32 + 8 + 2 + 2 + 2 + 2 + 1 + 1 + 6 = 88` fixed bytes (`88 % 8 == 0`). Tail max: `64 + 128 + 128 + 200 = 520`. Total max: `32 + 88 + 520 = 640`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | unique monotonic task id |
| 8 | `parent_task_id` | `u64` | 8 | `plain` | `0` for root task |
| 16 | `request_seq` | `u64` | 8 | `plain` | `seq` of the accepted `task.asked` |
| 24 | `caller_id` | `u64` | 8 | `plain` | local numeric principal id (Decision 10) |
| 32 | `spec_hash` | `u8[32]` | 32 | `plain` | SHA-256 of spec blob ([OQ 15](#open-questions)) |
| 64 | `spec_bytes` | `u64` | 8 | `plain` | byte size of spec blob |
| 72 | `issue_ref_bytes` | `u16` | 2 | `part` | `0..64`; tail part 1 |
| 74 | `repo_bytes` | `u16` | 2 | `part` | `1..128`; tail part 2 |
| 76 | `branch_bytes` | `u16` | 2 | `part` | `1..128`; tail part 3 |
| 78 | `title_bytes` | `u16` | 2 | `part` | `1..200`; tail part 4 (issue title, never tool output) |
| 80 | `priority` | `u8` | 1 | `plain` | `0..3`: 0 low, 1 normal, 2 high, 3 urgent |
| 81 | `source` | `u8` | 1 | `plain` | `1..4`: 1 issue, 2 cli, 3 retry, 4 internal |
| 82 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `task.refused`

- **Owning system:** `factory.task`.
- **Tail:** none (Decision 12).
- **Size arithmetic:** `8 + 8 + 32 + 1 + 7 = 56` fixed bytes (`56 % 8 == 0`). Total: `32 + 56 = 88`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | attempted task id, `0` if unassigned |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of the rejected `task.asked` |
| 16 | `detail_hash` | `u8[32]` | 32 | `plain` | optional SHA-256 of detail blob, zeros if none |
| 48 | `reason` | `u8` | 1 | `plain` | `1..6`: 1 capacity_tasks, 2 duplicate, 3 bad_repo, 4 bad_branch, 5 bad_spec, 6 policy |
| 49 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `task.changed`

- **Owning system:** `factory.task`.
- **Tail:** none (Decision 12).
- **Size arithmetic:** `8 + 8 + 32 + 1 + 1 + 1 + 5 = 56` fixed bytes (`56 % 8 == 0`). Total: `32 + 56 = 88`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | associated run, `0` if none |
| 16 | `detail_hash` | `u8[32]` | 32 | `plain` | optional SHA-256 of detail blob, zeros if none |
| 48 | `from_state` | `u8` | 1 | `plain` | `0..11`: 0 new, 1 queued, 2 running, 3 verifying, 4 reviewing, 5 pushing, 6 waiting_pr, 7 in_merge_queue, 8 done, 9 failed, 10 cancelled, 11 needs_human ([OQ 2](#open-questions)) |
| 49 | `to_state` | `u8` | 1 | `plain` | `0..11`: same enum as `from_state` |
| 50 | `cause_code` | `u8` | 1 | `plain` | `0..21`: 0 none, 1 scheduled, 2 run_started, 3 run_verdict, 4 checks_passed, 5 checks_failed, 6 review_asked, 7 review_done, 8 commit_done, 9 commit_failed, 10 commit_lost, 11 pushed, 12 push_lost, 13 pr_opened, 14 pr_unknown, 15 merge_queued, 16 merge_left, 17 merged, 18 pr_closed, 19 operator_cancel, 20 timeout, 21 push_not_accepted |
| 51 | `reserved` | `u8[5]` | 5 | `reserved` | zero |

---

### Runs (`proc` library catalog, provisional for #284; `factory.run`)

#### `proc.start_wanted`

- **Owning system:** `factory.run` emits (outlet); process driver (#284) consumes. No factory fields (`corr_id` replaces `task_id`).
- **Answered by:** `proc.start_refused` (known not started), OR `proc.started`, `proc.output_stored` (0..N), then at most one of `proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`. On `again`: proposed `proc.unknown` (`reason = 1`), never started. At `rt.started` / deadline: `factory.run` emits `run.lost`.
- **Tail:** `text`, max `65,424` bytes (parts 1..4 in field order: `program`, `cwd`, `cred_ref`, `args`).
- **Size arithmetic:** `8 + 8 + 8 + 8 + 4 + 4 + 8 + 8 + 4 + 2 + 2 + 2 + 2 + 4 + 1 + 7 = 80` fixed bytes (`80 % 8 == 0`). Tail max: `64 + 256 + 128 + 64,976 = 65,424`. Total max: `32 + 80 + 65,424 = 65,536`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `starts` | `u64` | 8 | `plain` | host `starts` count when emitted |
| 8 | `run_id` | `u64` | 8 | `plain` | unique run identity (never a PID) |
| 16 | `corr_id` | `u64` | 8 | `plain` | caller-chosen opaque correlation value (generic, no factory type) |
| 24 | `deadline_us` | `i64` | 8 | `plain` | wall-clock deadline (`INT64_MIN` if none) |
| 32 | `wall_limit_ms` | `u32` | 4 | `plain` | `1..86400000`: max wall time (up to 24 h; [OQ 4](#open-questions)) |
| 36 | `cpu_limit_ms` | `u32` | 4 | `plain` | `0..86400000`: max CPU time (`0` unset) |
| 40 | `mem_limit_bytes` | `u64` | 8 | `plain` | memory cap in bytes (`0` unset) |
| 48 | `output_limit_bytes` | `u64` | 8 | `plain` | max total output bytes per stream (`0` driver default) |
| 56 | `output_limit_chunks` | `u32` | 4 | `plain` | max output chunks per stream (`0` driver default, e.g. 4,096) |
| 60 | `arg_count` | `u16` | 2 | `plain` | `0..256`: number of arguments in `args_bytes` |
| 62 | `program_bytes` | `u16` | 2 | `part` | `1..64`; tail part 1 (name from driver's declared allowlist) |
| 64 | `cwd_bytes` | `u16` | 2 | `part` | `0..256`; tail part 2 (work-tree handle, the same value as `scm.*.work_tree`; no credentials) |
| 66 | `cred_ref_bytes` | `u16` | 2 | `part` | `0..128`; tail part 3 (credential id only; must be `0` for agent runs, Decision 10) |
| 68 | `args_bytes` | `u32` | 4 | `part` | `0..64976`; tail part 4 (NUL-terminated arguments; no credentials, Decision 10) |
| 72 | `stream_mask` | `u8` | 1 | `plain` | `0..3`: bit 0 stdout, bit 1 stderr |
| 73 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `proc.started`

- **Owning system:** process driver (#284) emits; `factory.run` consumes.
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 = 24` fixed bytes. Total: `32 + 24 = 56`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `starts` | `u64` | 8 | `plain` | host `starts` count of the driver instance |
| 8 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 16 | `request_seq` | `u64` | 8 | `plain` | `seq` of `proc.start_wanted` |

#### `proc.output_stored`

- **Owning system:** process driver (#284) emits; `factory.run` consumes.
- **Tail:** none. **Agent output bytes are never in this event.**
- **Size arithmetic:** `8 + 4 + 4 + 1 + 7 + 32 = 56` fixed bytes. Total: `32 + 56 = 88`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 8 | `index` | `u32` | 4 | `plain` | 0-based chunk index within `(run_id, stream)`; skips on failed `blobs_put` (Decision 9) |
| 12 | `length` | `u32` | 4 | `plain` | `1..1048576`: blob byte length (`BLOBS_BYTES_MAX`, `lib/drv/blobs/README.md:108`) |
| 16 | `stream` | `u8` | 1 | `plain` | `1..2`: 1 stdout, 2 stderr |
| 17 | `reserved` | `u8[7]` | 7 | `reserved` | zero |
| 24 | `hash` | `u8[32]` | 32 | `plain` | SHA-256 content hash of the stored blob |

#### `proc.exited`

- **Owning system:** process driver (#284) emits; `factory.run` consumes.
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 8 + 8 + 8 + 4 + 4 + 4 + 4 + 1 + 1 + 6 = 72` fixed bytes. Total: `32 + 72 = 104`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of `proc.start_wanted` |
| 16 | `wall_time_us` | `u64` | 8 | `plain` | elapsed monotonic wall time (µs) |
| 24 | `user_time_us` | `u64` | 8 | `plain` | user CPU time (µs) |
| 32 | `sys_time_us` | `u64` | 8 | `plain` | system CPU time (µs) |
| 40 | `max_rss_bytes` | `u64` | 8 | `plain` | peak resident set size (bytes) |
| 48 | `stdout_chunks` | `u32` | 4 | `plain` | total stdout `proc.output_stored` chunks |
| 52 | `stderr_chunks` | `u32` | 4 | `plain` | total stderr `proc.output_stored` chunks |
| 56 | `exit_code` | `i32` | 4 | `plain` | exit status when `term_kind == 1`, else `0` |
| 60 | `signal` | `i32` | 4 | `plain` | signal number when `term_kind == 2`, else `0` |
| 64 | `term_kind` | `u8` | 1 | `plain` | `1..2`: 1 exited_status, 2 signaled |
| 65 | `output_truncated` | `u8` | 1 | `plain` | `0..15`: bit 0 stdout capped, bit 1 stderr capped, bit 2 stdout `store_failed`, bit 3 stderr `store_failed` |
| 66 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `proc.kill_wanted`

- **Owning system:** `factory.run` emits; process driver (#284) consumes.
- **Answered by:** at most one of `proc.killed`, `proc.exited`, `proc.timed_out`, `proc.unknown`. On `again`: proposed `proc.unknown` (`reason = 1`), signal never re-sent. At `rt.started` / deadline: `factory.run` emits `run.lost`.
- **Tail:** none. **Size arithmetic:** `8 + 8 + 4 + 1 + 3 = 24` fixed bytes. Total: `32 + 24 = 56`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `starts` | `u64` | 8 | `plain` | host `starts` count when emitted |
| 8 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 16 | `grace_ms` | `u32` | 4 | `plain` | `0..60000`: grace window before hard kill |
| 20 | `reason` | `u8` | 1 | `plain` | `1..4`: 1 cancel, 2 timeout_policy, 3 limit_exceeded, 4 shutdown |
| 21 | `reserved` | `u8[3]` | 3 | `reserved` | zero |

#### `proc.killed`

- **Owning system:** process driver (#284) emits; `factory.run` consumes.
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 4 + 4 + 4 + 1 + 1 + 2 = 40` fixed bytes. Total: `32 + 40 = 72`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of `proc.kill_wanted`, `0` if driver-initiated |
| 16 | `wall_time_us` | `u64` | 8 | `plain` | elapsed monotonic wall time (µs) |
| 24 | `stdout_chunks` | `u32` | 4 | `plain` | total stdout `proc.output_stored` chunks |
| 28 | `stderr_chunks` | `u32` | 4 | `plain` | total stderr `proc.output_stored` chunks |
| 32 | `signal` | `i32` | 4 | `plain` | signal that ended the run |
| 36 | `reason` | `u8` | 1 | `plain` | `1..4`: matches `proc.kill_wanted.reason` |
| 37 | `output_truncated` | `u8` | 1 | `plain` | `0..15`: bit layout matches `proc.exited.output_truncated` |
| 38 | `reserved` | `u8[2]` | 2 | `reserved` | zero |

#### `proc.timed_out`

- **Owning system:** process driver (#284) emits; `factory.run` consumes.
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 4 + 4 + 4 + 4 + 1 + 1 + 6 = 48` fixed bytes. Total: `32 + 48 = 80`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of `proc.start_wanted` |
| 16 | `wall_time_us` | `u64` | 8 | `plain` | elapsed monotonic wall time (µs) |
| 24 | `stdout_chunks` | `u32` | 4 | `plain` | total stdout `proc.output_stored` chunks |
| 28 | `stderr_chunks` | `u32` | 4 | `plain` | total stderr `proc.output_stored` chunks |
| 32 | `wall_limit_ms` | `u32` | 4 | `plain` | configured wall limit that fired |
| 36 | `signal` | `i32` | 4 | `plain` | signal used to terminate, `0` if unknown |
| 40 | `killed_cleanly` | `u8` | 1 | `plain` | `0..1`: 1 if exit confirmed after timeout |
| 41 | `output_truncated` | `u8` | 1 | `plain` | `0..15`: bit layout matches `proc.exited.output_truncated` |
| 42 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `proc.unknown`

- **Owning system:** process driver (#284) emits; `factory.run` consumes.
- **Note:** `proc.unknown` means the child *may* have run. Known not-started refusals use `proc.start_refused` below.
- **Tail:** none. **Size arithmetic:** `8 + 8 + 2 + 1 + 5 = 24` fixed bytes. Total: `32 + 24 = 56`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of unanswered `proc.start_wanted` or `proc.kill_wanted`; `0` allowed when `reason == 2` after restart |
| 16 | `request_kind` | `u16` | 2 | `plain` | `head.kind` of unanswered request (wiring-dependent; [OQ 18](#open-questions)) |
| 18 | `reason` | `u8` | 1 | `plain` | `1..3`: 1 `delivered_again`, 2 `driver_lost_child` (reaped on restart), 3 `wait_failed` (child started, wait/reap syscall failed so exit status could not be observed) |
| 19 | `reserved` | `u8[5]` | 5 | `reserved` | zero |

#### `proc.start_refused`

- **Owning system:** process driver (#284, provisional) emits; `factory.run` consumes.
- **Note:** answers `proc.start_wanted` when the driver knows the child was **never started** ([OQ 9](#open-questions)).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 1 + 7 = 24` fixed bytes. Total: `32 + 24 = 56`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `run_id` | `u64` | 8 | `plain` | unique run identity |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of refused `proc.start_wanted` |
| 16 | `reason` | `u8` | 1 | `plain` | `1..5`: 1 `at_limit`, 2 `program_not_allowed`, 3 `bad_cwd`, 4 `exec_failed`, 5 `bad_args` |
| 17 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `run.verdict`

- **Owning system:** `factory.run` (see [Run verdict rules](#run-verdict-rules)).
- **Tail:** none (Decision 12).
- **Size arithmetic:** `8 + 8 + 8 + 32 + 1 + 7 = 64` fixed bytes (`64 % 8 == 0`). Total: `32 + 64 = 96`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | run being judged |
| 16 | `request_seq` | `u64` | 8 | `plain` | `seq` of `proc.start_wanted` |
| 24 | `detail_hash` | `u8[32]` | 32 | `plain` | optional SHA-256 of detail blob, zeros if none |
| 56 | `verdict` | `u8` | 1 | `plain` | `1..9`: 1 done, 2 checks_failed, 3 needs_wider_scope, 4 incomplete, 5 stuck, 6 auth, 7 quota, 8 timeout, 9 crashed |
| 57 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `run.lost`

- **Owning system:** `factory.run` (emitted on `rt.started` for every run with a start request and no `proc.started` or end, `reason = 1`; or on `clock.tick` when the deadline after the run's kill request passes with no answer, `reason = 2`; #290).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 8 + 2 + 1 + 5 = 40` fixed bytes. Total: `32 + 40 = 72`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | lost run identity |
| 16 | `request_seq` | `u64` | 8 | `plain` | `seq` of unfinished `proc.start_wanted` or `proc.kill_wanted` |
| 24 | `starts` | `u64` | 8 | `plain` | old `starts` value of the lost request |
| 32 | `request_kind` | `u16` | 2 | `plain` | `head.kind` of unfinished request |
| 34 | `reason` | `u8` | 1 | `plain` | `1..2`: 1 restarted, 2 deadline |
| 35 | `reserved` | `u8[5]` | 5 | `reserved` | zero |

---

### Results and reviews (`factory.result`)

#### `result.files_changed`

- **Owning system:** `factory.result` (emitted from `scm.committed`, Decision 3; `lines_added`, `lines_removed` and the path list are counted by `factory.result` from the patch blob read through `blobs_window`).
- **Tail:** `text`, max `65,352` bytes (part 1: `paths`, newline-separated repo-relative paths when `manifest_in_blob == 0`).
- **Size arithmetic:** `8 + 8 + 40 + 32 + 8 + 4 + 4 + 4 + 1 + 3 + 32 + 4 + 4 = 152` fixed bytes (`152 % 8 == 0`). Total max: `32 + 152 + 65,352 = 65,536`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | run that produced the changes |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | commit SHA-1 from `scm.committed` ([OQ 3](#open-questions)) |
| 56 | `diff_hash` | `u8[32]` | 32 | `plain` | SHA-256 of patch blob from `scm.committed.patch_hash` ([OQ 15](#open-questions)) |
| 88 | `diff_bytes` | `u64` | 8 | `plain` | byte size of patch blob |
| 96 | `files_count` | `u32` | 4 | `plain` | total files changed |
| 100 | `lines_added` | `u32` | 4 | `plain` | lines added |
| 104 | `lines_removed` | `u32` | 4 | `plain` | lines removed |
| 108 | `manifest_in_blob` | `u8` | 1 | `plain` | `0..1`: 1 when file list is in `manifest_hash` blob |
| 109 | `reserved_a` | `u8[3]` | 3 | `reserved` | zero |
| 112 | `manifest_hash` | `u8[32]` | 32 | `plain` | SHA-256 of file-list blob when `manifest_in_blob == 1`, else zeros |
| 144 | `paths_bytes` | `u32` | 4 | `part` | `0..65352`; tail part 1 (`0` when `manifest_in_blob == 1`) |
| 148 | `reserved` | `u8[4]` | 4 | `reserved` | zero |

#### `result.checks_asked`

- **Owning system:** `factory.result` (requests a check `proc` run through `factory.run`, Decision 4).
- **Answered by:** `result.checks_recorded`.
- **Tail:** `text`, max `64` bytes (part 1: `suite`).
- **Size arithmetic:** `8 + 8 + 8 + 40 + 2 + 6 = 72` fixed bytes (`72 % 8 == 0`). Total max: `32 + 72 + 64 = 168`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | agent run being checked |
| 16 | `check_run_id` | `u64` | 8 | `plain` | `proc` run id executing the check command |
| 24 | `commit_oid` | `char[40]` | 40 | `plain` | commit SHA-1 being checked |
| 64 | `suite_bytes` | `u16` | 2 | `part` | `1..64`; tail part 1 (declared check suite name) |
| 66 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `result.checks_recorded`

- **Owning system:** `factory.result` (emitted from the check `proc` run's terminal event and output blob; satisfies "checks reported", Decision 4).
- **Tail:** `text`, max `64` bytes (part 1: `suite`).
- **Size arithmetic:** `8 + 8 + 8 + 32 + 8 + 4 + 4 + 4 + 4 + 2 + 1 + 5 = 88` fixed bytes (`88 % 8 == 0`). Total max: `32 + 88 + 64 = 184`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | agent run being checked |
| 16 | `check_run_id` | `u64` | 8 | `plain` | matches `result.checks_asked.check_run_id` |
| 24 | `log_hash` | `u8[32]` | 32 | `plain` | SHA-256 of the check run's last stdout chunk (`proc.output_stored.hash`), from which the counts are read; the full log is that run's chunk series ([OQ 15](#open-questions)) |
| 56 | `log_bytes` | `u64` | 8 | `plain` | byte size of check log blob |
| 64 | `checks_total` | `u32` | 4 | `plain` | total checks run |
| 68 | `checks_passed` | `u32` | 4 | `plain` | checks passed |
| 72 | `checks_failed` | `u32` | 4 | `plain` | checks failed |
| 76 | `checks_skipped` | `u32` | 4 | `plain` | checks skipped |
| 80 | `suite_bytes` | `u16` | 2 | `part` | `1..64`; tail part 1 (declared check suite name) |
| 82 | `overall` | `u8` | 1 | `plain` | `1..4`: 1 passed, 2 failed, 3 error, 4 timed_out |
| 83 | `reserved` | `u8[5]` | 5 | `reserved` | zero |

#### `result.review_asked`

- **Owning system:** `factory.result` (requests a review `proc` run through `factory.run`, Decision 4).
- **Answered by:** `result.review_recorded`.
- **Tail:** `text`, max `64` bytes (part 1: `reviewer`).
- **Size arithmetic:** `8 + 8 + 8 + 8 + 32 + 2 + 6 = 72` fixed bytes (`72 % 8 == 0`). Total max: `32 + 72 + 64 = 168`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | agent run under review |
| 16 | `review_id` | `u64` | 8 | `plain` | unique review identity |
| 24 | `review_run_id` | `u64` | 8 | `plain` | `proc` run id executing the review command |
| 32 | `diff_hash` | `u8[32]` | 32 | `plain` | SHA-256 of diff blob to review |
| 64 | `reviewer_bytes` | `u16` | 2 | `part` | `1..64`; tail part 1 (logical reviewer profile name, never personal name) |
| 66 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `result.review_recorded`

- **Owning system:** `factory.result` (emitted from the review `proc` run's terminal event and output blob, or `outcome = 3 lost` on `run.lost`, Decision 4).
- **Tail:** none (Decision 12; findings are always a blob).
- **Size arithmetic:** `8 + 8 + 8 + 8 + 32 + 8 + 4 + 1 + 3 = 80` fixed bytes (`80 % 8 == 0`). Total: `32 + 80 = 112`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | reviewed run |
| 16 | `review_id` | `u64` | 8 | `plain` | matches `result.review_asked.review_id` |
| 24 | `review_run_id` | `u64` | 8 | `plain` | matches `result.review_asked.review_run_id` |
| 32 | `findings_hash` | `u8[32]` | 32 | `plain` | SHA-256 of the review run's last stdout chunk (`proc.output_stored.hash`), which holds the findings (zeros when `findings_count == 0` or `outcome != 1`) |
| 64 | `findings_bytes` | `u64` | 8 | `plain` | byte size of findings blob |
| 72 | `findings_count` | `u32` | 4 | `plain` | number of findings |
| 76 | `outcome` | `u8` | 1 | `plain` | `1..3`: 1 recorded (findings blob stored), 2 failed (review run ended without a findings blob: non-zero exit, signal or timeout; a start refused with `reason == 1`, `at_limit`, is requeued, not failed), 3 lost (`run.lost`) |
| 77 | `reserved` | `u8[3]` | 3 | `reserved` | zero |

---

### Source control (`scm` library catalog; used by `factory.git`)

#### `scm.commit_wanted`

- **Owning system:** `factory.git` emits (outlet); generic `scm` driver consumes (Decision 3).
- **Answered by:** at most one `scm.committed`. On `again`: proposed `scm.committed` (`outcome = 3`). At `rt.started` / deadline: `factory.git` emits `git.commit_lost`.
- **Tail:** `text`, max `128` bytes (part 1: `work_tree`).
- **Size arithmetic:** `8 + 8 + 40 + 32 + 8 + 2 + 6 = 104` fixed bytes (`104 % 8 == 0`). Total max: `32 + 104 + 128 = 264`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `starts` | `u64` | 8 | `plain` | host `starts` count when emitted |
| 8 | `corr_id` | `u64` | 8 | `plain` | caller-chosen opaque correlation value (generic, no factory type) |
| 16 | `base_commit_oid` | `char[40]` | 40 | `plain` | base commit SHA-1 ([OQ 3](#open-questions)) |
| 56 | `message_hash` | `u8[32]` | 32 | `plain` | SHA-256 of commit message blob |
| 88 | `message_bytes` | `u64` | 8 | `plain` | byte size of commit message blob |
| 96 | `work_tree_bytes` | `u16` | 2 | `part` | `1..128`; tail part 1 (opaque work-tree handle) |
| 98 | `reserved` | `u8[6]` | 6 | `reserved` | zero |

#### `scm.committed`

- **Owning system:** generic `scm` driver emits; `factory.git`, `factory.result`, and `factory.run` consume.
- **Tail:** none.
- **Size arithmetic:** `8 + 8 + 40 + 32 + 8 + 4 + 1 + 3 = 104` fixed bytes (`104 % 8 == 0`). Total: `32 + 104 = 136`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `corr_id` | `u64` | 8 | `plain` | matches `scm.commit_wanted.corr_id` |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of `scm.commit_wanted` |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | new commit SHA-1 when `outcome == 1`, else zeros |
| 56 | `patch_hash` | `u8[32]` | 32 | `plain` | SHA-256 of patch blob written via `blobs_put` when `outcome == 1`, else zeros |
| 88 | `patch_bytes` | `u64` | 8 | `plain` | byte size of patch blob |
| 96 | `files_count` | `u32` | 4 | `plain` | number of files changed in the commit |
| 100 | `outcome` | `u8` | 1 | `plain` | `1..3`: 1 `ok`, 2 `failed`, 3 `unknown` (incl. `again`) |
| 101 | `reserved` | `u8[3]` | 3 | `reserved` | zero |

#### `scm.push_wanted`

- **Owning system:** `factory.git` emits (outlet); generic `scm` driver consumes (Decision 3). No force-push field (Decision 14).
- **Answered by:** at most one `scm.pushed`. On `again`: proposed `scm.pushed` (`outcome = 2`, `exchanged = 1`). At `rt.started` / deadline: `factory.git` emits `git.push_lost`.
- **Tail:** `text`, max `512` bytes (parts 1..4 in field order: `work_tree`, `repo`, `branch`, `cred_ref`).
- **Size arithmetic:** `8 + 8 + 40 + 2 + 2 + 2 + 2 = 64` fixed bytes (`64 % 8 == 0`). Tail max: `128 + 128 + 128 + 128 = 512`. Total max: `32 + 64 + 512 = 608`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `starts` | `u64` | 8 | `plain` | host `starts` count when emitted |
| 8 | `corr_id` | `u64` | 8 | `plain` | caller-chosen opaque correlation value (generic, no factory type) |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | ASCII hex commit SHA-1 from `scm.committed` ([OQ 3](#open-questions)) |
| 56 | `work_tree_bytes` | `u16` | 2 | `part` | `1..128`; tail part 1 (opaque work-tree handle holding `commit_oid`) |
| 58 | `repo_bytes` | `u16` | 2 | `part` | `1..128`; tail part 2 (logical repo name) |
| 60 | `branch_bytes` | `u16` | 2 | `part` | `1..128`; tail part 3 (target branch) |
| 62 | `cred_ref_bytes` | `u16` | 2 | `part` | `1..128`; tail part 4 (credential id outside event model, never value) |

#### `scm.pushed`

- **Owning system:** generic `scm` driver emits; `factory.git` consumes. Driver reports raw `exit_code`, `outcome`, and `exchanged` without parsing git output (`docs/architecture.md:747-748`, Decision 3).
- **Tail:** none (Decision 12; git's text goes to `log_hash` blob).
- **Size arithmetic:** `8 + 8 + 40 + 32 + 8 + 4 + 1 + 1 + 2 = 104` fixed bytes (`104 % 8 == 0`). Total: `32 + 104 = 136`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `corr_id` | `u64` | 8 | `plain` | matches `scm.push_wanted.corr_id` |
| 8 | `request_seq` | `u64` | 8 | `plain` | `seq` of `scm.push_wanted` |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | pushed commit SHA-1 (zeros if not pushed / unknown) |
| 56 | `log_hash` | `u8[32]` | 32 | `plain` | SHA-256 of git output log blob written via `blobs_put`, zeros if none |
| 88 | `log_bytes` | `u64` | 8 | `plain` | byte size of git output log blob |
| 96 | `exit_code` | `i32` | 4 | `plain` | raw child exit code (`0` if not started or unknown) |
| 100 | `outcome` | `u8` | 1 | `plain` | `0..3`: 0 `accepted` (exit 0), 1 `not_accepted` (non-zero exit and following remote-ref read shows ref unchanged), 2 `unknown` (timeout, remote ref unreadable, remote ref moved, or `again`), 3 `not_started` (`exchanged == 0` only: driver failed before starting git) |
| 101 | `exchanged` | `u8` | 1 | `plain` | `0..1`: `0` only if `outcome == 3`; `1` otherwise (Decision 8) |
| 102 | `reserved` | `u8[2]` | 2 | `reserved` | zero |

---

### Pull requests and merge queue (`factory.git`)

#### `git.commit_lost`

- **Owning system:** `factory.git` (emitted on `rt.started` for every unfinished `scm.commit_wanted` of the old `starts` value, or on `clock.tick` deadline expiry).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 8 + 1 + 7 = 40` fixed bytes. Total: `32 + 40 = 72`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | run whose commit was in flight |
| 16 | `request_seq` | `u64` | 8 | `plain` | `seq` of unfinished `scm.commit_wanted` |
| 24 | `starts` | `u64` | 8 | `plain` | old `starts` value of the lost request |
| 32 | `reason` | `u8` | 1 | `plain` | `1..3`: 1 restarted, 2 deadline, 3 driver_unknown (the `scm` answer was `unknown`) |
| 33 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `git.push_lost`

- **Owning system:** `factory.git` (emitted on `rt.started` for every unfinished `scm.push_wanted` of the old `starts` value, or on `clock.tick` deadline expiry).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 8 + 1 + 7 = 40` fixed bytes. Total: `32 + 40 = 72`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | run whose push was in flight |
| 16 | `request_seq` | `u64` | 8 | `plain` | `seq` of unfinished `scm.push_wanted` |
| 24 | `starts` | `u64` | 8 | `plain` | old `starts` value of the lost request |
| 32 | `reason` | `u8` | 1 | `plain` | `1..3`: 1 restarted, 2 deadline, 3 driver_unknown (the `scm` answer was `unknown`) |
| 33 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `git.pr_opened`

- **Owning system:** `factory.git`.
- **Note:** PR creation goes through `outcall.want` (op `1 open_pr`) / `outcall.done` and `forge_codec` (Decision 11).
- **Tail:** `text`, max `384` bytes (parts 1..3 in field order: `repo`, `head_branch`, `base_branch`).
- **Size arithmetic:** `8 + 8 + 40 + 2 + 2 + 2 + 2 = 64` fixed bytes (`64 % 8 == 0`). Tail max: `128 + 128 + 128 = 384`. Total max: `32 + 64 + 384 = 480`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `pr_number` | `u64` | 8 | `plain` | forge pull-request number |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | head commit SHA-1 at open |
| 56 | `repo_bytes` | `u16` | 2 | `part` | `1..128`; tail part 1 |
| 58 | `head_branch_bytes` | `u16` | 2 | `part` | `1..128`; tail part 2 |
| 60 | `base_branch_bytes` | `u16` | 2 | `part` | `1..128`; tail part 3 |
| 62 | `reserved` | `u16` | 2 | `reserved` | zero |

#### `git.checks_changed`

- **Owning system:** `factory.git` (fed by `outcall` op `2 poll_checks`; no webhooks in v1, Decision 11).
- **Tail:** `text`, max `128` bytes (part 1: `check_name`).
- **Size arithmetic:** `8 + 8 + 40 + 1 + 1 + 2 + 4 = 64` fixed bytes (`64 % 8 == 0`). Total max: `32 + 64 + 128 = 224`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `pr_number` | `u64` | 8 | `plain` | forge pull-request number |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | commit SHA-1 the check applies to |
| 56 | `state` | `u8` | 1 | `plain` | `1..5`: 1 pending, 2 passed, 3 failed, 4 error, 5 cancelled |
| 57 | `reserved_a` | `u8` | 1 | `reserved` | zero |
| 58 | `check_name_bytes` | `u16` | 2 | `part` | `0..128`; tail part 1 (empty when source is `poll_checks` rollup) |
| 60 | `reserved` | `u8[4]` | 4 | `reserved` | zero |

#### `git.merge_queued`

- **Owning system:** `factory.git` (from `outcall` op `3 enqueue_merge` or `4 poll_pr`).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 40 + 4 + 4 = 64` fixed bytes. Total: `32 + 64 = 96`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `pr_number` | `u64` | 8 | `plain` | forge pull-request number |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | head commit SHA-1 queued |
| 56 | `position` | `u32` | 4 | `plain` | queue position (`0` if unknown) |
| 60 | `reserved` | `u8[4]` | 4 | `reserved` | zero |

#### `git.merge_left`

- **Owning system:** `factory.git` (derived from changes between `outcall` op `4 poll_pr` answers, Decision 11).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 40 + 1 + 7 = 64` fixed bytes. Total: `32 + 64 = 96`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `pr_number` | `u64` | 8 | `plain` | forge pull-request number |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | head commit SHA-1 when leaving queue |
| 56 | `outcome` | `u8` | 1 | `plain` | `1..3`: 1 merged, 2 failed_checks, 3 dequeued |
| 57 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

#### `git.pr_merged`

- **Owning system:** `factory.git` (derived from changes between `outcall` op `4 poll_pr` answers, Decision 11).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 40 = 56` fixed bytes (`56 % 8 == 0`). Total: `32 + 56 = 88`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `pr_number` | `u64` | 8 | `plain` | forge pull-request number |
| 16 | `merge_commit_oid` | `char[40]` | 40 | `plain` | resulting merge commit SHA-1 |

#### `git.pr_closed`

- **Owning system:** `factory.git` (derived from changes between `outcall` op `4 poll_pr` answers, Decision 11).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 40 + 1 + 7 = 64` fixed bytes. Total: `32 + 64 = 96`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `pr_number` | `u64` | 8 | `plain` | forge pull-request number |
| 16 | `commit_oid` | `char[40]` | 40 | `plain` | head commit SHA-1 at close |
| 56 | `reason` | `u8` | 1 | `plain` | `1..3`: 1 abandoned, 2 superseded, 3 cancelled |
| 57 | `reserved` | `u8[7]` | 7 | `reserved` | zero |

---

### Usage (`factory.usage`)

#### `usage.tokens`

- **Owning system:** `factory.usage` (source module open in [OQ 12](#open-questions)).
- **Tail:** `text`, max `96` bytes (parts 1..2 in field order: `model`, `provider`).
- **Size arithmetic:** `8 + 8 + 8 + 8 + 8 + 8 + 2 + 2 + 4 = 56` fixed bytes (`56 % 8 == 0`). Tail max: `64 + 32 = 96`. Total max: `32 + 56 + 96 = 184`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | run that consumed the tokens |
| 16 | `input_tokens` | `u64` | 8 | `plain` | input tokens |
| 24 | `output_tokens` | `u64` | 8 | `plain` | output tokens |
| 32 | `cache_read_tokens` | `u64` | 8 | `plain` | cached input tokens read |
| 40 | `cache_write_tokens` | `u64` | 8 | `plain` | cached input tokens written |
| 48 | `model_bytes` | `u16` | 2 | `part` | `1..64`; tail part 1 (model identifier) |
| 50 | `provider_bytes` | `u16` | 2 | `part` | `1..32`; tail part 2 (provider name) |
| 52 | `reserved` | `u8[4]` | 4 | `reserved` | zero |

#### `usage.cost`

- **Owning system:** `factory.usage` (source module open in [OQ 12](#open-questions)).
- **Tail:** none. **Size arithmetic:** `8 + 8 + 8 + 3 + 1 + 4 = 32` fixed bytes. Total: `32 + 32 = 64`.

| Offset | Field | Type | Width | Role | Range / notes |
|---:|---|---|---:|---|---|
| 0 | `task_id` | `u64` | 8 | `plain` | owning task |
| 8 | `run_id` | `u64` | 8 | `plain` | run charged |
| 16 | `amount_micro` | `i64` | 8 | `plain` | cost in micro-units (`10^-6` of `currency`; negative for credits/adjustments) |
| 24 | `currency` | `char[3]` | 3 | `plain` | ISO 4217 3-letter uppercase code (no range; `char` cannot be bounded) |
| 27 | `source` | `u8` | 1 | `plain` | `1..2`: 1 computed_estimate, 2 provider_reported |
| 28 | `reserved` | `u8[4]` | 4 | `reserved` | zero |
