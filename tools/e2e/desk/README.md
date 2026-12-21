# tools/e2e/desk: desk worker end-to-end scenario

One end-to-end scenario of the desk application in the ordinary test stage. It uses no guest, no model and no
network. It drives the real `desk_worker` composition (`apps/desk/root`) from a due job to its report, with the QMP
monitor, the HTTPS club and the verifier scripted in-process, and with `simfs`, `simclock` and `simrng` as storage,
clock and randomness. It never links `systems/posting`.

## Layout

| File | What it holds |
|---|---|
| `desk_scene.h` | public scene API, case ids, limits and caller-owned scene storage |
| `src/scene_internal.h` | shared declarations of the scene kit |
| `src/scene_state.c` | scene reset, settings, files, app start and restart |
| `src/scene_monitor.c` | scripted screens and QMP monitor answers |
| `src/scene_verifier.c` | scripted verifier, landmark frame, preview and read-back answers |
| `src/scene_club.c` | scripted club replies, request recording and report parsing |
| `src/scene_util.c` | JSON key extraction, key-run extraction and reply helpers |
| `src/scene_run.c` | run loop, outcome text, event-file listing and selectors |
| `src/scene_case.c` | console-then-landmark cases, console status and status text |
| `tests/desk_e2e_test.c` | the nine named cases, club-form proof, determinism and pacing |
| `tests/desk_scene_parse_fuzz.c` | fuzz target for the JSON and key-run parsers |

## Fixture

The playbook is `apps/desk/root/tests/desk_test_site.pb`, embedded by `//apps/desk/root:desk_test_site`. The scene
pins its SHA-256 literal:

```
14981046a67859eb67af3731a6e8ed3b93f5738fd2fd8c573e59825afccb2b45
```

It has three text fields (`title`, `event_date`, `body_text`), a preview step before the submit gate, and a read-back
step. The `title_focused` screen names the non-default `no_blocker` question. The blob field object is:

```
{"title":"Show 1","body_text":"Doors 20:00","event_date":"2027-03-14"}
```

Its SHA-256 is `b743d653d31a6acc72225671de9b53c49789da99c96de657ebf76a46cb1e6e01`. The live read-back address is
`https://form.test.example/p/41`; the report lease sequence is 21 and its lease end is 1800100000; the wall clock
starts at 1800000000. The fixture also found and fixed a real loader defect: `desk_pb_convert_file` now marks the step
immediately before the gate as `WORK_STEP_FLAG_PREVIEW` with the preview question id. The unit test
`//apps/desk/root:desk_root_playbook_test` pins that conversion.

## Scripted club forms

The scripted club answers only the HTTP call shape the desk makes. It records each request body, its bearer
authorization and the three literal MCP headers, and returns a real
JSON-RPC envelope whose text content is:

- claim: `{"status":"job", ...}` with the playbook hash, lease sequence, lease end, field hash and field bytes;
  the first job uses lease sequence 21, the second job (when scripted) uses 22, and later claims answer
  `{"status":"none"}`.
- blob: the field object above in the envelope.
- report: `{"status":"ok"}`.
- renew: `{"status":"ok","lease_end_utc":1800100000}`.

`desk_scene_build_renew_reply` is checked byte for byte by the `desk_e2e_scripted_club_forms_are_real_bytes` test.

## Cases

| Case | What it proves |
|---|---|
| `success` | claim, blob fetch, typing, preview, gate, submit and read-back end with one `live` report carrying the address; no field text is written to the event file |
| `unexpected_screen` | a popup mid-run stops the run and the site, leaves the screen untouched, reports `stopped` with reason `screen`, and rests the site |
| `landmark_failed` | a failed landmark before typing stops with `stopped`/`signin`, sends no input and stops the site |
| `kill_after_submit` | an app restart between submit and report causes no second submit and one `unknown` report with `submitted=true` |
| `prepare_only` | the run pauses at the gate with no submit, reports `stopped`/`gate`, and awaits a person |
| `no_default_question` | the `title_focused` screen names `no_blocker`; the verifier answers only `no_blocker` for that step and returns `unavailable` for the default `screen_matches`, and the run reports `live` |
| `verifier_refused` | verifier refuses preview; no submit; site waits for a person; report is `stopped`/`model_bad_reply` (stop 10); no field text in events |
| `console_then_landmark` | a job runs to live; a console session ends; landmark checker asks `session_alive`; scripted `yes` unlocks; next claim runs |
| `console_then_landmark_no` | same with scripted `no`; console stays locked; next wake sends no claim; status shows `console_lock_reason=signin` |

## Determinism and pacing

For each of the nine cases the test runs the scene twice with seed 42 and compares the sorted SHA-256 listing of
`data/events.raw` and `blobs/` byte for byte. It then runs seed 99 and checks that the outcome text (report fields,
run state, site state and request counts) is identical while the QMP recording differs, proving pacing follows the
seed without changing the outcome. The listing must contain `data/events.raw`.

## Limits

The scene holds all storage in caller-owned static memory; it allocates nothing and has no mutable file-scope state.
The limits in `desk_scene.h` are: data 41,943,040 bytes (the event host push mark), blobs 1,048,576 bytes, shots
262,144 bytes, 4 stat rows, 16 recorded club requests of 2048 body bytes and 256 auth bytes, 64 digest entries,
4000 run turns, 96 settle turns and 100 ms per turn. The scripted screen images are 128 bytes each; their SHA-256
hashes identify screens for the scripted verifier.

## Proof

`//tools/e2e/desk:desk_e2e_test` runs the twelve tests (nine named cases, scripted club bytes, same bytes each case,
second seed pacing). `//tools/e2e/desk:desk_scene_parse_fuzz` fuzzes the key-run, JSON-string and renew-reply
helpers.

Wall time of `desk_e2e_test --seed 1` on the development machine (all twelve tests), measured over
three runs with the built binaries:

| Build | Runs | Median |
|---|---|---|
| `linux_release` | 3.354 s, 3.352 s, 3.241 s | 3.352 s |
| `linux_san` | 6.646 s, 8.569 s, 8.288 s | 8.288 s |
