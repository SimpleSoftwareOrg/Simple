# Posting desk playbooks and the model's narrow role

*Design note for issue 349 · status: `lib/fmt/playbook`, `tools/deskimage`, `systems/desk`, `apps/desk`, and `work.verify_client` exist; see end for gaps*

This note specifies the playbook format, controls, screen checks, model contract, run state machine,
versioning, and loader refusals for `apps/desk` (`docs/posting/desk.md`).
A **playbook** is the versioned procedure for one posting task on one site.
Playbooks drive the desk; a vision model only answers closed questions about a single screen frame.
Site playbooks live outside this repository; only a playbook for a local test site lives in it.
All names align with `docs/posting/desk.md`, `docs/posting/records.md`, and `docs/architecture.md`
(32-byte `ev_head`, 64 KB event cap, SHA-256 blobs).

## 1. The playbook as data

A playbook is a canonical UTF-8 text file (ASCII syntax, LF line endings, no CR, no tabs, no blank lines,
no comments).
One line is one flat record separated by single ASCII spaces.
Only the trailing `label` field of `control` may contain spaces.
No nesting, quoting, escaping, or macros exist, so a small C parser reads it in one pass with zero allocation.

### Grammar

```ebnf
playbook     = header 1*host 1*precond landmark 1*control 1*screen_block 1*step
               preview gate 1*readback
header       = "playbook" SP name SP uint SP uint SP uint LF
host         = "host" SP hostname LF
precond      = "precond" SP precond_kind LF
landmark     = "landmark" SP name LF
control      = "control" SP name SP rect SP crop_ref SP opt_qid SP label LF
screen_block = screen 1*check
screen       = "screen" SP name LF
check        = "check" SP name SP "hash" SP rect SP sha256hex LF
             | "check" SP name SP "crop" SP rect SP sha256hex SP uint [SP uint] LF
             | "check" SP name SP "model" SP rect SP qid LF
step         = "step" SP uint SP step_kind SP step_arg SP name SP uint LF
preview      = "preview" SP rect SP qid SP field_csv LF
gate         = "gate" SP uint SP name SP qid LF
readback     = "readback" SP name SP qid SP uint LF

rect         = uint "," uint "," uint "," uint
crop_ref     = sha256hex ":" uint [":" uint] | "none"
opt_qid      = qid | "none"
field_csv    = item *("," item)
name         = LOWER *(LOWER / DIGIT / "_")     ; length 3..32
hostname     = label *("." label)               ; length 4..128, lowercase ASCII
sha256hex    = 64HEXDIG_LOWER
label        = 1*64(VCHAR / SP)                 ; no leading or trailing SP
```

Record order is fixed by the grammar so every playbook has one canonical byte layout.
`header` carries `name`, `format_ver` (must be `1`), `frame_w` (`1280`), and `frame_h` (`800`).
`landmark` names a declared `screen` whose checks prove the signed-in session is alive. At least one step must check it:
a `wait` for that screen, or a step that expects a screen with a `session_alive` check and is not the one that becomes
the preview (the last before the gate). Without such a step a locked console could never open, so the desk refuses it.
The first step that waits for the landmark or asks `session_alive` is the one a locked console is judged by. It must look
at the landmark screen itself (a `wait` looks at the screen it waits for); otherwise the desk refuses the playbook.
Each `check` must name the `screen` immediately above it, with at most one check of each kind (`hash`, `crop`, `model`).
Reference crop images are immutable blobs named by `sha256hex` (`docs/architecture.md` section 9.4), never inline bytes.
`upload` never embeds a filesystem path; `input` resolves `media_slot` to the job's read-only shared-folder path.

### Bounds

| Item | Bound | Rule |
|---|---|---|
| Playbook file bytes | 1..32,768 B | Fits inside one 65,504 B event payload |
| Line length | 1..160 B | Excludes LF; rejects oversized lines early |
| `host` records | 1..8 | Exact lowercase DNS names; no scheme, port, path, or wildcard |
| `precond` records | 1..8 | Unique values from `session_alive`, `console_unlocked`, `media_staged`, `host_allowed` |
| `control` records | 1..64 | Unique `name`; `rect` inside `frame_w x frame_h`; `w > 0`, `h > 0` |
| `screen` records | 1..64 | Unique `name`; 1..3 `check` lines per screen |
| `step` records | 1..64 | `seq` strictly `1..N`; `wait_ms` in `0..30000` |
| `readback` records | 1..4 | `wait_ms` in `1000..30000` |
| `name` length | 3..32 B | Matches `[a-z][a-z0-9_]{2,31}` |
| `label` length | 1..64 B | Printable ASCII `0x20..0x7E`; lookup cue only, never typed |
| `crop` tolerance | `0..100` | Max percent of differing pixels allowed |
| `crop` delta | `0..255` | Max difference of one colour channel before a pixel counts as differing; default 0 |
| `field_csv` items | 1..12 | Unique approved post fields or media slots |
| Total run wait budget | 180,000 ms | Sum of step and readback `wait_ms` capped by loader |

### Step kinds and closed argument sets

| `step_kind` | `step_arg` | Behaviour |
|---|---|---|
| `move` | `control` name | Move pointer to validated control box center (or model point) |
| `click` | `control` name | Left-click at control; requires prior `move` to same control |
| `type` | `field_name` | Type approved post field key by key at one fixed pace |
| `upload` | `media_slot` | Type staged read-only shared-folder path into file dialog |
| `key` | `key_name` | Press one listed single key (no page-leaving chords) |
| `wait` | `screen` name | Wait up to `wait_ms` for target screen checks to pass |

Closed `field_name` set (derived from `docs/posting/content.md` and `docs/posting/records.md`):
`title`, `short_text`, `body_text`, `event_date`, `event_time`, `lineup`, `dress_code`, `ticket_note`, `event_url`.
Closed `media_slot` set (matches the 4-image cap in `records.md`):
`image_1`, `image_2`, `image_3`, `image_4`.
Closed `key_name` set:
`Enter`, `Tab`, `Shift+Tab`, `Escape`, `Backspace`, `ArrowDown`, `ArrowUp`, `Space`.

Typing emits one key event at a time, 20,000 µs apart. The pace is fixed: nothing imitates a person.
`input` refuses chords that leave the page (`Ctrl+W`, `Ctrl+L`, `Ctrl+T`, `Ctrl+Shift+I`, `F12`, `Alt+Tab`, `Alt+F4`,
`Ctrl+Q`, `Ctrl+N`, `Ctrl+R`, `F5`) regardless of what a playbook requests.

## 2. Example playbook for a local test site

The example drives a local test form at the placeholder host `form.test.example` with three text fields,
one image upload, a preview, and a submit.
An isolated test harness serves `form.test.example`; live guest firewalls keep dropping loopback ranges.
All 64-hex digests below are invented placeholders.

```text
playbook local_form_create 1 1280 800
host form.test.example
precond session_alive
precond console_unlocked
precond media_staged
precond host_allowed
landmark signed_in_home
control title_input 240,180,640,40 1111111111111111111111111111111111111111111111111111111111111111:3 locate_control Title
control date_input 240,260,320,40 2222222222222222222222222222222222222222222222222222222222222222:3 locate_control Date
control body_input 240,340,640,160 3333333333333333333333333333333333333333333333333333333333333333:3 locate_control Description
control upload_btn 240,540,180,40 4444444444444444444444444444444444444444444444444444444444444444:3 locate_control Add image
control preview_btn 720,660,160,44 5555555555555555555555555555555555555555555555555555555555555555:3 locate_control Preview
control submit_btn 920,660,160,44 6666666666666666666666666666666666666666666666666666666666666666:3 locate_control Publish
screen signed_in_home
check signed_in_home hash 0,0,1280,64 7777777777777777777777777777777777777777777777777777777777777777
check signed_in_home model 0,0,1280,800 session_alive
screen title_focused
check title_focused model 220,160,680,80 screen_matches
screen title_filled
check title_filled model 220,160,680,80 screen_matches
screen date_focused
check date_focused model 220,240,360,80 screen_matches
screen date_filled
check date_filled model 220,240,360,80 screen_matches
screen body_focused
check body_focused model 220,320,680,200 screen_matches
screen body_filled
check body_filled model 220,320,680,200 screen_matches
screen file_dialog_open
check file_dialog_open model 160,100,960,600 screen_matches
screen image_attached
check image_attached crop 240,540,260,80 8888888888888888888888888888888888888888888888888888888888888888 5
check image_attached model 220,520,320,120 screen_matches
screen preview_shown
check preview_shown crop 160,120,960,520 9999999999999999999999999999999999999999999999999999999999999999 4
check preview_shown model 160,120,960,520 screen_matches
screen post_published
check post_published hash 0,0,1280,64 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
check post_published model 160,120,960,480 screen_matches
step 1 move title_input signed_in_home 2000
step 2 click title_input title_focused 2000
step 3 type title title_filled 5000
step 4 move date_input title_filled 2000
step 5 click date_input date_focused 2000
step 6 type event_date date_filled 4000
step 7 move body_input date_filled 2000
step 8 click body_input body_focused 2000
step 9 type body_text body_filled 10000
step 10 move upload_btn body_filled 2000
step 11 click upload_btn file_dialog_open 3000
step 12 upload image_1 file_dialog_open 5000
step 13 key Enter image_attached 8000
step 14 move preview_btn image_attached 2000
step 15 click preview_btn preview_shown 8000
step 16 move submit_btn preview_shown 2000
step 17 click submit_btn post_published 10000
preview 160,120,960,520 preview_matches title,event_date,body_text,image_1
gate 17 submit_btn submit_ready
readback post_published readback_outcome 15000
```

## 3. Controls

Each control has a stable name inside the playbook and up to three ways to find it on the `1280x800` frame.
The runtime tries deterministic lookup before asking the vision model.

| Stored field | Type | Purpose |
|---|---|---|
| `name` | `char[32]` | Identifier referenced by `move`, `click`, and `gate` |
| `region` | `x,y,w,h` (`u16[4]`) | Expected bounding box inside the fixed `1280x800` frame |
| `crop_hash` | `u8[32]` (or zero) | SHA-256 of reference RGB crop blob in the blob store |
| `crop_tol` | `u8` (`0..100`) | Max percent of differing pixels for crop match |
| `fallback_qid` | `u8` enum | `locate_control` or `none` (forbids model fallback) |
| `label` | `char[64]` | Visible button or field label text passed only to `locate_control` |

Lookup order on `move`:
1. If `crop_hash` is set, compare the stored crop inside `region` (exact size match, within `crop_tol` and
   optional delta). This lookup is built: `apps/desk/ctl_cfg` builds `work.control_checks_loaded` for `move`
   steps with a crop or a `locate_control` fallback and sets `WORK_STEP_FLAG_LOCATE` on those steps.
   `apps/desk/ctl` checks each control crop blob has length `width * height * 3` at settings load and pushes
   `work.control_checks_loaded` at desk start (`systems/desk/work/catalog`). `systems/desk/work/verify_client`
   answers `WORK_QID_LOCATE_CONTROL` from the crop through `framecheck.wanted` and `framecheck.done`, then the
   `locate_control` label fallback. `systems/desk/work/run` asks `WORK_QID_LOCATE_CONTROL` before each flagged
   `move`.
2. If the crop fails (for example after a minor layout shift) and `fallback_qid` is `locate_control`, ask the model
   to locate `label` within the full frame (`point` answer).
3. If the model returns a point inside the frame, `run` records `control_relocated` with the frame hash and moves there.
4. Any other mismatch (missing crop with `none`, model error, or non-control failure) stops the run and asks a person.

The model may relocate a named control on a layout change; it may never approve a different screen or skip a check.

## 4. Expected-screen checks

Every step ends with an expected-screen check naming one declared `screen`.
A `screen` runs checks strictly from cheapest to most expensive so local matches avoid vision calls.

| Order | Check kind | What is compared | Pass rule | Cost / privacy |
|---|---|---|---|---|
| 1 | `hash` | SHA-256 of raw pixels in `rect` | Exact 32-byte digest match | Microseconds; frame stays local |
| 2 | `crop` | Stored crop blob vs pixels in `rect` | At most `tol_pct`% of pixels differ by more than `delta` in any channel | Fast; frame stays local |
| 3 | `model` | Frame + `rect` + closed `qid` | Exact closed answer is `yes` | Slowest; only fallback when needed |

- If check 1 passes, checks 2 and 3 are skipped (unless a `screen` carries only `model`).
- If check 1 fails and check 2 exists, check 2 runs; if it passes, check 3 is skipped.
- If check 2 fails and check 3 exists, check 3 runs; on `preview` and `gate`, `model` always runs.
- On a challenge, consent dialog, sign-in prompt, or unexpected popup, `no_blocker` runs and stops immediately.
- Reference crop blobs store fixed-size RGB bytes with width and height matching `rect`.

The local step checks are built: `apps/desk/ctl_cfg` turns each step's screen `hash` and `crop` checks into
`work.screen_checks_loaded` (`systems/desk/work/catalog`), `apps/desk/ctl` refuses a missing or wrong-length crop
blob and pushes that event, `apps/desk/app` binds `lib/drv/framecheck`, and `systems/desk/work/screen_rules` picks
the step's `hash` then `crop` record. `systems/desk/work/verify_client` asks `lib/drv/framecheck` through
`framecheck.wanted` and `framecheck.done` (`lib/mod/framecheck/catalog`) before the model, and the fallback rule is
the `systems/desk/work/screen_rules` decision table: `MATCH` passes; any other outcome goes to the step's next
local check when one exists, otherwise asks the model when the question code is not `WORK_QID_NONE`, and otherwise
answers no. Landmark local checks are built: `systems/desk/work/landmark_check` asks the landmark question and
`systems/desk/work/verify_client` answers it from local records with `WORK_QKIND_LANDMARK` before falling back
to the model. Read-back questions still use the model (`systems/desk/work/verify_client`,
`systems/desk/work/verify`).

## 5. The model contract

The `verify` module enforces one request shape and one closed answer set per question id (`qid`).
No open-ended prompt is ever sent, and no free-form answer is ever accepted.

### Request shape

Every request event carries only:
- `frame_hash`: 32-byte SHA-256 of the immutable framebuffer blob.
- `region`: `x,y,w,h` (`u16[4]`, bounded to `1280x800`).
- `qid`: closed enum id listed below.
- `target`: optional bounded metadata only where required (`label` for `locate_control`, approved post field
  hashes/values for `preview_matches`, or closed option ids for `choose_next_step`).

### Closed questions and answer sets

| `qid` | Used by | Closed answer set | On match |
|---|---|---|---|
| `session_alive` | `landmark`, `check` | `yes` \| `no` | `yes` continues; `no` stops (`STOP_SIGNIN`) |
| `no_blocker` | any step guard | `yes` \| `no` | `yes` continues; `no` stops (`STOP_BLOCKER`) |
| `screen_matches` | `check`, `readback` | `yes` \| `no` | `yes` passes; `no` stops (`STOP_SCREEN`) |
| `locate_control` | `control` fallback | `point(x,y)` with `0<=x<1280`, `0<=y<800` | Moves pointer; logs `control_relocated` |
| `preview_matches` | `preview` | `yes` \| `no` | `yes` reaches gate; `no` stops (`STOP_PREVIEW`) |
| `submit_ready` | `gate` | `yes` \| `no` | `yes` unlocks submit; `no` stops (`STOP_GATE`) |
| `readback_outcome` | `readback` | `present` \| `absent` \| `ambiguous` | `present` -> `live`; `absent` -> `failed`; `ambiguous` -> `unknown`/stop |
| `choose_next_step` | optional branch | one listed step id from request list | Only listed id accepted; never invents a step |

### Bad answers and the no-text rule

- Any timeout, parse error, extra JSON key, trailing text, out-of-range coordinate, or token outside the closed set
  stops the run with `STOP_MODEL_BAD_REPLY` and saves the current frame hash.
- The desk never retries a guessed input after a bad reply.
- Free text from a model never enters `input` and is dropped by `verify` before any event is stored.
- Text read from the screen never enters `input` either; keyboard input comes solely from approved post content
  or the staged media path.

### Wire form of an answer

The verifier reply is exactly one JSON object, optionally surrounded by JSON whitespace (`space`, `\t`, `\n`,
`\r`). It is at most 256 bytes and has nothing else before or after the object.

The `answer` key is always required and its value is a string from the closed set of the question id:

| `qid` | Allowed answer values | Extra keys |
|---|---|---|
| `session_alive`, `no_blocker`, `screen_matches`, `preview_matches`, `submit_ready` | `yes`, `no` | none |
| `locate_control` | `point` | `x`, `y` |
| `readback_outcome` | `present`, `absent`, `ambiguous` | none |
| `choose_next_step` | `step` | `id` |

Every allowed key appears exactly once; keys may appear in any order.
`x` is an unsigned integer in `0..1279`; `y` is an unsigned integer in `0..799`; `id` is an unsigned integer
in the request's listed step ids (`1..64` at most).
Numbers are decimal integers with no sign, fraction or exponent.
Examples: `{"answer":"yes"}`, `{"answer":"no"}`, `{"answer":"point","x":12,"y":700}`,
`{"answer":"present"}`, `{"answer":"absent"}`, `{"answer":"ambiguous"}`, `{"answer":"step","id":3}`.

Any other key, missing key, repeated key, malformed JSON, second value or object, answer from another question's
set, coordinate or step id outside its range, unknown question id, or reply over 256 bytes is a bad reply
(`WORK_VERIFY_BAD_REPLY`). A bad reply stores no byte of the reply text and never reaches `input`.

### Wire form of a question

The verifier question is one provider-neutral JSON object built by `systems/desk/work/verify_question`.
Keys appear in this order: `question`, `region`, `answers`, an optional target key, and `rule`.

- `question`: the closed question name.
- `region`: `[x,y,w,h]` inside `1280x800`, with `w > 0` and `h > 0`.
- `answers`: the exact wire answer names the reply may use for that question.
- `locate_control` target: `"label":"<label>"`, written as a JSON string with the writer's escaping.
- `preview_matches` target: `"field":"<field name>"` and `"text":"<approved field text>"`.
- `choose_next_step` target: `"steps":[id,...]` with `1..64` listed step ids.
- `rule`: one fixed sentence per question id asking for one JSON object of that form and nothing else.

The approved field text never passes through the question builder and is never stored in an event entry.
For `preview_matches`, the builder returns a prefix ending right after the opening quote of the `text` value and a
suffix starting at its closing quote. A later caller splices the field text from its blob, encoded as `json_string`
by the outgoing call chain, between the two parts. Every other question returns only a prefix with an empty suffix.
The builder refuses an unknown question id, an empty or out-of-frame region, a target the question does not take or
a missing one it needs, a label over 64 bytes, an unknown field code, more than 64 step ids, and a buffer smaller
than the needed bytes.

## 6. The run as a state machine

`run` is a pure selector fold over `events.raw` (`docs/posting/desk.md` section 7).
No driver runs until its request event is synced to `events.raw`.

| State | Meaning | Entering event | Next states |
|---|---|---|---|
| `idle` | No active job | init / job closed | `loading` |
| `loading` | Validating playbook hash and preconditions | `job_started` | `checking_landmark`, `stopped` |
| `checking_landmark` | Verifying signed-in session | `playbook_bound` | `running`, `stopped` |
| `running` | Executing steps `1..gate.step_seq - 1` | `landmark_ok` | `running`, `previewing`, `stopped` |
| `previewing` | Running `preview` compare against approved post | `step_done` (at `gate - 1`) | `at_gate`, `stopped` |
| `at_gate` | At submit gate; running `gate.qid` | `preview_ok` | `submitting`, `waiting_person`, `stopped` |
| `submitting` | Executing irreversible `gate.step_seq` click | `gate_approved` | `reading_back`, `unknown` |
| `reading_back` | Confirming post via `readback` rules | `submit_sent` | `published`, `stopped`, `unknown` |
| `waiting_person` | Prepare-only pause at gate for human click | `prepare_only_pause` | `published`, `stopped`, `idle` |
| `published` | Read-back confirmed post live | `readback_present` | `idle` |
| `unknown` | Failure at or after submit; never auto-retry | `submit_fault` / `ambiguous` | `published`, `stopped`, `idle` |
| `stopped` | Halted with screen untouched and frame hash | `run_stopped` | `idle` (after person clears stop) |

### Submit gate, prepare-only mode, and read-back

- **Submit gate:** `gate.step_seq` is always the final step (`N`). Nothing irreversible runs until `preview`
  passes and `gate.qid` returns `yes`.
- **Prepare-only mode:** when a job sets `prepare_only=1`, `run` executes steps `1..N-1`, runs `preview` and
  `gate.qid`, and moves to `waiting_person` without clicking `submit_btn`. A person inspects and clicks at the console.
- **Read-back:** after `submit_sent` (`outcome_class` `desk`, `channels.md` §3), `run` never assumes success. It checks
  only the confirmation screen (never a feed or inbox). Via `desk_jobs`: `published` reports `live` (`pub_live`),
  `absent` reports `failed` (`pub_failed`), `ambiguous`/timeout reports `unknown` (`pub_unknown`), and `stopped`/
  `waiting_person` lets `desk_jobs` (`system`) emit `pub_waits_person` (never directly by worker).

### Stop reasons

| Reason | Trigger | Next step |
|---|---|---|
| `STOP_PLAYBOOK` | Hash mismatch, bad syntax, or refused rule | Fix playbook; reload via event |
| `STOP_LOCKED` | Console lock active or probe unreadable | Wait for lock release and person clear |
| `STOP_PRECOND` | Missing media, blocked host, or bad frame size | Fix condition; person clears stop |
| `STOP_SIGNIN` | Landmark failed or sign-in/MFA screen seen | Person signs in at console |
| `STOP_BLOCKER` | Challenge, consent dialog, popup, or warning | Person clears screen; site rests on warning |
| `STOP_CONTROL` | Control missing and no valid fallback point | Update control or inspect layout change |
| `STOP_SCREEN` | Expected screen failed all checks | Person inspects screen untouched |
| `STOP_PREVIEW` | Preview does not match approved post | Person reviews draft/site mismatch |
| `STOP_GATE` | `submit_ready` returned `no` | Person inspects form before submit |
| `STOP_MODEL_BAD_REPLY` | Timeout, malformed reply, or out-of-set answer | Person inspects frame hash and model |
| `STOP_IO` | QMP drop, guest death, or full blob disk | Mark `unknown` if at/after submit |

## 7. Versioning and loading

Playbooks are immutable versioned data loaded only by events, matching the catalog discipline in `docs/architecture.md`.

1. A host loader reads a local playbook file and validates every rule in sections 1 and 8.
2. It computes `playbook_hash = SHA-256(canonical bytes)` and emits `work.playbook_loaded` carrying `playbook_hash`,
   `wait_budget_ticks`, `step_cap`, `step_count`, `gate_step`, and parsed `work_step` records (120 B each, max 7,680 B).
3. The playbook selector indexes active playbooks by `(name, playbook_hash)`. Old versions remain in the log.
4. When a claimed job begins, `work.run_started` records `job_id`, `pub_id`, `playbook_hash`, `content_hash`,
   `run_id`, `step_count`, `site_id`, and `flags` (job, claim, lease, result, and SHA-256 evidence hashes are owned
   club-side by `systems/posting` `assist`/`desk_jobs`).
5. On replay, `run` folds the recorded `playbook.loaded` bytes matching `playbook_hash`; no file on disk is re-read.

**Midway change rule:** a running job is pinned to the `playbook_hash` written in `job_started`.
Loading a newer version for the same `name` never alters, patches, or aborts an in-flight run.
The new hash applies only to jobs started after it loads; if the old hash is retired before a pending job starts,
that job stops with `STOP_PLAYBOOK` before step 1.
Updating approved hosts regenerates Chromium `URLAllowlist` and host firewall rules before any new run starts.

## 8. Forbidden content and loader refusals

The loader fails closed: any single violation rejects the entire playbook and emits `playbook.rejected` with a reason code.

| Forbidden content | How the loader refuses it |
|---|---|
| Host outside the operator allow list | Rejects with `REFUSED_HOST`; never reaches `URLAllowlist` |
| Scheme, port, path, IP literal, or wildcard in `host` | Rejects with `REFUSED_HOST` |
| Step kind outside the 6 listed kinds | Rejects with `REFUSED_STEP_KIND` |
| `type` field not in closed approved post list | Rejects with `REFUSED_FIELD` |
| `upload` slot outside `image_1..image_4` or raw path | Rejects with `REFUSED_MEDIA` |
| `key` not in closed single-key list or forbidden chord | Rejects with `REFUSED_KEY` |
| More than 64 steps (or any other bound exceeded) | Rejects with `REFUSED_BOUND` |
| Playbook over 32,768 B or line over 160 B | Rejects with `REFUSED_BOUND` |
| Step or screen that opens an inbox, DMs, or a feed | No such step kind or URL host; rejected as `REFUSED_HOST`/`REFUSED_STEP_KIND` |
| Free-text literal in a step or model question | Grammar has no literal text slot on `step`; rejected as `REFUSED_SYNTAX` |
| Missing `landmark`, `preview`, `gate`, or `readback` | Rejected as `REFUSED_SYNTAX` |
| `gate.step_seq != N` or gate step is not `click` | Rejected as `REFUSED_GATE` |
| `click` without immediately preceding `move` to same control | Rejected as `REFUSED_SEQUENCE` |
| Duplicate names, unknown refs, or out-of-frame `rect` | Rejected as `REFUSED_REF` / `REFUSED_RECT` |
| `wait_ms` above step (30 s) or run (180 s) cap | Rejected as `REFUSED_BOUND` |
| No step checks the `landmark` screen | Desk refuses settings load: `settings_error_reason` is `no step checks landmark: <screen>` (`apps/desk/ctl_cfg`) |
| The first step that waits for the landmark or asks `session_alive` looks at another screen | Desk refuses settings load: `settings_error_reason` is `landmark check looks at: <screen>` (`apps/desk/ctl_cfg`) |
| Crop blob missing/bad size | Desk refuses settings load: `settings_error_reason` is `crop_blob_missing:<hash>` or `crop_blob_size:<hash>` (`apps/desk/ctl`) |

## 9. Open questions

1. **Inline playbook text vs blob reference in `playbook.loaded`.**
   Options: (a) inline canonical text tail (<= 32 KB) in one event; (b) store text as a blob and carry only its hash.
   Recommendation: **(a)** — keeps the playbook self-contained inside the event log and under the 64 KB cap.
2. **Crop comparison metric.**
   Options: (a) per-pixel RGB channel threshold with max percent differing; (b) downscaled grayscale block hash (pHash).
   Recommendation: **(a)** for exact regions first; measure against software-rendering font drift before adding (b).
   Built: option (a) with a per-channel delta in the playbook.
3. **Relocated control persistence.**
   Options: (a) record `control_relocated` only for the current run; (b) let it update the control box for future runs.
   Recommendation: **(a)** — layout updates should become a new versioned playbook hash reviewed by a person.
4. **Optional `choose_next_step` branches in format v1.**
   Options: (a) allow multi-branch step graphs in v1; (b) keep v1 strictly linear (`1..N`) and restrict branching to `readback`.
   Recommendation: **(b)** — linear flows are easier to audit, bound, and prove up to the submit gate.
5. **Text-to-field matching inside `preview`.**
   Options: (a) vision model `preview_matches` only; (b) exact region crop on deterministic test sites plus model on real sites.
   Recommendation: **(b)** — deterministic checks cover local CI tests with no model loaded; the model handles live sites.
6. **Multi-step upload dialogs (two clicks before typing path).**
   Options: (a) model as ordinary `click`/`key` steps before `upload`; (b) add a composite `upload_dialog` step.
   Recommendation: **(a)** — keeps the step kinds small and gives each dialog state its own expected-screen check.

## Built so far and open gaps


- §1: `guest.input_type_wanted` caps `text_bytes` at 2,048 B (`GUEST_TEXT_MAX`), below `editorial.post_drafted`'s 8,192 B (`systems/desk/guest/catalog`).
- §1: playbooks carry no `site_id`, while `desk.guest` and `desk.work` entries carry `uint16_t site_id` (`lib/fmt/playbook`, `systems/desk`).
- §1: `guest.input_key_wanted` refuses `Ctrl+Shift+U` externally and uses it internally for non-ASCII typing (`systems/desk/guest/input`).
- §3: local step screen checks are built: `lib/fmt/inflate`, `lib/fmt/pngrows`, and `lib/fmt/pixcheck` decode
  and compare the frame and crop; `lib/drv/framecheck` with `lib/mod/framecheck/catalog` takes
  `framecheck.wanted` (88 B) and answers `framecheck.done` (48 B); `systems/desk/work/screen_rules` selects a
  step's `hash` then `crop` record and classifies the outcome; `systems/desk/work/verify_client` asks the driver
  before the model; `apps/desk/ctl_cfg` builds `work.screen_checks_loaded` (`systems/desk/work/catalog`),
  `apps/desk/ctl` checks crop blobs at settings load and pushes it, and `apps/desk/app` binds the driver.
  `lib/fmt/playbook` carries crop `tol_pct` and per-channel `delta`; `tools/deskcrop` writes it and
  `tools/deskimage` accepts it.
- §3: control lookup and landmark checks are built. `apps/desk/ctl_cfg` builds `work.control_checks_loaded` and
  sets `WORK_STEP_FLAG_LOCATE` on `move` steps. `apps/desk/ctl` checks control crop blobs at settings load and
  pushes the records at desk start. `systems/desk/work/run` asks `WORK_QID_LOCATE_CONTROL` before each flagged
  `move` and stops with `WORK_STOP_CONTROL_MISSING` (11), mapped to `WORK_CLUB_STOP_CONTROL` by
  `systems/desk/work/club_calls`. `systems/desk/work/verify_client` answers the crop then the `locate_control`
  label fallback and the landmark question from local records (`systems/desk/work/landmark_check`,
  `systems/desk/work/catalog`).
- §3: still open: read-back screens (`systems/desk/work/verify`, `systems/desk/work/verify_client`), which still
  use the model.
- §6: `desk.work` has 11 stop reasons (`WORK_STOP_*` 1..11), matching the 11 reasons in §6 and the
  club/assist stop codes (`WORK_CLUB_STOP_*` 1..11, `ASSIST_STOP_*` 1..11)
  (`systems/desk/work/catalog`, `systems/posting/assist/catalog`).
- §6: `work.verify` preview checks one field hash at a time; `readback` emits `LIVE` (1) or `UNKNOWN` (2) only, never `failed` (`systems/desk/work/verify`).
- §7: `work.playbook_loaded` stores `work_step` records (max 7,680 B) and omits `name`, `format_ver`, `host_count`, and raw text;
  `apps/desk/ctl_cfg` converts playbook text to `work_step` records (`systems/desk/work/catalog`, `apps/desk/ctl_cfg`).
- §8: no host loader driver emits `playbook.rejected` with `REFUSED_HOST` yet; the desk refuses a missing or
  wrong-length crop blob at settings load with `crop_blob_missing:<hash>` or `crop_blob_size:<hash>` in
  `settings_error_reason`, not `REFUSED_BLOB` (`apps/desk/ctl`, `apps/desk/root`, `lib/fmt/playbook`).

## Format 2

Format 2 (`lib/fmt/deskplan`) replaces pixel rectangles and crop hashes with visible control names and path checks.
It is one canonical UTF-8 text file with LF endings only, no CR, no blank lines, no comments, single spaces, and no escaping.
The quoted part is always last on its line. A quoted name matches a name the page shows; the plan never carries text to type.
It has `1..128` bytes of valid UTF-8 and may not contain `"`, control, hidden or direction characters, combining marks,
letters that only imitate others (full-width, circled, mathematical, ligatures), a space that is not the ASCII one,
or a space at an end or two in a row. One word may not mix letters of two alphabets.

Two names **look the same** when they are equal after this folding: Latin and Cyrillic letters to lower case, the Cyrillic
letters `а в е к м н о р с т у х і ј ѕ һ` to the Latin ones they look like, typographic apostrophes to `'`, dashes to `-`.
`lib/fmt/deskplan/names` holds both rules, and `lib/fmt/deskplan/address` the ones for hosts and paths.

### Grammar

```ebnf
deskplan  = header 1*host *8frame_host start signed_in 1*control 0*8forbidden 1*screen 1*step
            *compare [money_name money_limit] [gate] *readback
header    = "deskplan" SP name SP job SP "2" LF
host      = "host" SP host_pat LF
frame_host = "frame_host" SP quoted LF       ; an exact host, no "*."
start     = "start" SP url LF
signed_in = "signed_in" SP "text" SP quoted LF
control   = "control" SP name SP ctrl_kind SP quoted LF
forbidden = "forbidden" SP quoted LF
screen    = "screen" SP name SP path *(SP name) LF
step      = "step" SP "open" SP name SP wait_ms LF
          | "step" SP "click" SP name LF
          | "step" SP "type" SP name SP field_name LF
          | "step" SP "select" SP name SP quoted LF
          | "step" SP "check" SP name LF
          | "step" SP "upload" SP name SP media_slot SP quoted LF
          | "step" SP "key" SP key_name LF
          | "step" SP "scroll" SP name LF
          | "step" SP "wait" SP wait_ms LF
compare   = "compare" SP name SP field_name LF
money_name  = "money" SP name SP "text" SP quoted LF
money_limit = "money" SP "limit" SP "approved" LF
gate      = "gate" SP name SP name SP wait_ms LF
readback  = "readback" SP name SP name LF

job       = "create" | "change" | "delete" | "check_live" | "check_signed_in"
          | "prepare" | "submit"
ctrl_kind = "entry" | "combo" | "button" | "link" | "checkbox" | "radio" | "text"
key_name  = "Tab" | "Shift+Tab" | "Escape" | "Backspace" | "ArrowDown" | "ArrowUp"
host_pat  = ["*."] label 1*("." label)
path      = "/" 1*(PCHAR / "/")              ; no "//", no segment "." or ".."
name      = LOWER *(LOWER / DIGIT / "_")     ; length 3..32
quoted    = DQUOTE 1*128(UTF8_VISIBLE) DQUOTE
wait_ms   = "0" | NONZERO *DIGIT             ; 0..30000
```

`field_name` and `media_slot` are the closed sets of Format 1 (section 1).
`key_name` excludes `Enter` and `Space` in every plan.
`radio` controls work with `click` and `check`.
`move` is not a step in Format 2; clicking includes moving the pointer.
`upload` ends with the name the page must show afterwards.

### Limits

| Item | Limit | Rule |
|---|---|---|
| File bytes | `1..32768` | One canonical file fits inside a single event payload |
| Line bytes (excluding LF) | `1..4096` | Holds a full 64-control `screen` line |
| Format version | `2` | Exact decimal `"2"`, no leading zero or sign |
| `host` records | `1..32` | Unique lowercase ASCII, `4..128` B, label `1..63` B, 2+ labels, letters-only TLD (2+); `*.` needs 2+ labels |
| `frame_host` records | `0..8` | After `host`, unique, quoted, exact hosts under the rules of `host`, without `*.` |
| `start` URL | `<= 392` B | `https://` on an exact listed host (`http://` only strictly below `.test.example`), path `2..256` B |
| `control` records | `1..64` | Unique names, used once; clickable roles (`button`, `link`, `checkbox`, `radio`, `combo`) never look the same |
| `forbidden` records | `0..8` | After `control`; no two look the same; `prepare` requires at least one |
| `screen` records | `1..16` | Unique names, path `2..256` B (not `/`), `0..64` unique control names; used at least once |
| `step` records | `1..64` | `check_live` and `check_signed_in` allow only `open` and `scroll` (and no `compare`, `money`, or `gate`) |
| `compare` records | `0..64` | Exact 1:1 match with `step type` `(control, field)` pairs; another field does not count |
| `money` lines | `0` or `2` | Required on `prepare` and `submit`, forbidden on all other jobs; `money limit approved` must follow |
| `gate` record | `0` or `1` | Required on `create`, `change`, `delete`, `submit`; forbidden on `check_live`, `check_signed_in`, `prepare` |
| `readback` records | `0..4` | Unique `(screen, control)`; required (`>= 1`) except on `check_signed_in` and `prepare` |
| `name` | `3..32` B | Matches `[a-z][a-z0-9_]{2,31}` |
| Path | `2..256` B | Starts with one `/`; only `A-Z a-z 0-9 . _ ~ - /`; no `//`, `.`, `..`, `?`, `#`, `%`, or `\` |
| `quoted` name | `1..128` B | Rules at the top of this section |
| `wait_ms` | `0..30000` | Decimal with no leading zero or `+` |

Wildcard host patterns cover any depth of subdomains and require at least two labels after `*.`.
A wildcard whose tail is only a bare public ending (a two-letter last label preceded by `co`, `com`, `net`, `org`,
`gov`, `edu`, or `ac`, such as `*.co.uk`) is refused; `*.shop.co.uk` is accepted.
`start` requires an exact listed `host`, never one covered by `*.` only.
A screen path ending in `/` matches what stands below it; any other path matches only itself.
The path `/` alone is refused in both `screen` and `start`.
The gate's control must be a `button` or `link` and must be listed on the gate's screen. The last `step open` must name that
screen. A plan without `step open` begins at `start`, so the path of `start` must then lead to the gate's screen.
No step may use a control that looks like the gate or like a `forbidden` name, and no `select` may choose such an option.
A `forbidden` name may not look like the gate. It must also be a clickable control listed on a screen that the plan visits
before the gate: a screen of a `step open`, or the gate's. The program looks for every listed control when it arrives,
so a misspelt or renamed `forbidden` button stops the run instead of protecting nothing.
A plan runs only together with the reviewed description of its site (`lib/fmt/desksite`): which hosts and paths a run may visit,
which are closed to it, and which page keeps the focus while somebody types. A description is code and comes through review and merge.
So far the desk runs only plans of the job `check_signed_in` whose steps are all `open`; it refuses to start any other.
For an `open` it waits until the page shows with the plan's controls. It does not bring the page up itself yet.
A `frame_host` names the host of an embedded frame, such as a video player. A frame of such a host may stay unread while the
program works. Any other frame that was not read stops the run. A `frame_host` gives no permission to open or click anything there.
`deskplan_write` emits the exact canonical bytes of any accepted plan, including `forbidden` lines in order,
and any non-canonical spelling is refused.

### Example

```text
deskplan local_form create 2
host form.test.example
host *.media.test.example
frame_host "player.test.example"
start https://form.test.example/new
signed_in text "Signed in as test_club"
control title entry "Title"
control kind combo "Category"
control agree radio "Public"
control picture button "Picture"
control publish button "Publish"
control remove button "Delete"
forbidden "Delete"
screen form /new title kind agree publish remove
screen live /event/
step open form 8000
step type title title
step select kind "Party"
step check agree
step upload picture image_1 "image_1.png"
step scroll title
compare title title
gate publish form 15000
readback live title
```
