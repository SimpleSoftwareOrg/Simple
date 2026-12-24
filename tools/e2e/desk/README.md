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
| `src/scene_local.c` | local-check fixture frames, crop blobs, refusal run and framecheck outcome scan |
| `src/scene_control.c` | stored move and locate-reply scans, scripted locate asks and labels |
| `src/scene_run.c` | run loop, outcome text, event-file listing and selectors |
| `src/scene_case.c` | console-then-landmark cases, console status and status text |
| `kit/desk_scene_kit.h` | kit API: conversions, hashing, parsers and club reply helpers |
| `kit/src/scene_club.c` | scripted club replies, request recording and report parsing |
| `kit/src/scene_util.c` | JSON key extraction, key-run extraction and reply helpers |
| `tests/desk_e2e_test.c` | the existing thirteen named cases, club-form proof and pacing |
| `tests/desk_same_bytes_test.c` | determinism of cases 0 to 12, one test for each case |
| `tests/desk_control_e2e_test.c` | the four control lookup cases and their same-bytes tests |
| `tests/desk_scene_parse_fuzz.c` | fuzz target for the JSON and key-run parsers |
| `fixtures/` | the second and control playbooks, eleven 1280x800 PNG frames and two crop blobs |

The nested `kit/` package holds the stateless value, JSON, key-run and club reply helpers. It has its own
BUCK, header, sources and README, so the size limit counts it apart from the scene package.

## Fixture

The playbook is `apps/desk/root/tests/desk_test_site.pb`, embedded by `//apps/desk/root:desk_test_site`. The scene
pins its SHA-256 literal:

```
14981046a67859eb67af3731a6e8ed3b93f5738fd2fd8c573e59825afccb2b45
```

It has three text fields (`title`, `event_date`, `body_text`), a preview step before the submit gate, and a read-back
step. The `title_focused` screen names the non-default `no_blocker` question. The blob field object is:

```
{"title":"Шоу 1","body_text":"Врати 20:00","event_date":"2027-03-14"}
```

Its SHA-256 is `b4ef09bfda1e1463c20ff2e65c17e49eb24cf114af455052aa6a33de15106ca4`. The live read-back address is
`https://form.test.example/p/41`; the report lease sequence is 21 and its lease end is 1800100000; the wall clock
starts at 1800000000. The fixture also found and fixed a real loader defect: `desk_pb_convert_file` now marks the step
immediately before the gate as `WORK_STEP_FLAG_PREVIEW` with the preview question id. The unit test
`//apps/desk/root:desk_root_playbook_test` pins that conversion.


## Local-check fixture

`fixtures/desk_local_site.pb` is a copy of the test site playbook with local screen checks added. It has a separate
`session_home` landmark screen, so every step screen has a local record and the landmark question stays separate. Every
step screen has a `hash` check; `title_focused` also has a `crop` check with tolerance 5 and delta 5, and keeps its
`model` check. The playbook SHA-256 is
`b702085e94ded0b65bfc7458d255683202b0acd21362d45deae08cc79c4c1689`.

The frames are synthetic solid-colour PNGs made once with Python's standard `zlib` and `struct` modules; each is
1280x800 RGB. `title_focused_near.png` adds 8 to the first ten pixels of the check rectangle and 3 to the next twenty.
`title_focused_far.png` adds 20 to the blue channel of all 256 rectangle pixels. `deskcrop` made every check line and
the crop blob:

```
deskcrop --png tools/e2e/desk/fixtures/signed_in_home.png --rect 0,0,16,16 --screen signed_in_home
deskcrop --png tools/e2e/desk/fixtures/title_focused.png --rect 220,160,16,16 --screen title_focused
deskcrop --png tools/e2e/desk/fixtures/title_filled.png --rect 0,0,16,16 --screen title_filled
deskcrop --png tools/e2e/desk/fixtures/date_focused.png --rect 0,0,16,16 --screen date_focused
deskcrop --png tools/e2e/desk/fixtures/date_filled.png --rect 0,0,16,16 --screen date_filled
deskcrop --png tools/e2e/desk/fixtures/body_focused.png --rect 0,0,16,16 --screen body_focused
deskcrop --png tools/e2e/desk/fixtures/body_filled.png --rect 0,0,16,16 --screen body_filled
deskcrop --png tools/e2e/desk/fixtures/preview_shown.png --rect 0,0,16,16 --screen preview_shown
deskcrop --png tools/e2e/desk/fixtures/post_published.png --rect 0,0,16,16 --screen post_published
deskcrop --png tools/e2e/desk/fixtures/title_focused.png --rect 220,160,16,16 --screen title_focused --tol 5 --delta 5 --out tools/e2e/desk/fixtures
```

| Fixture file | Size (bytes) |
|---|---|
| `desk_local_site.pb` | 2758 |
| `desk_local_control_locate.pb` | 2832 |
| `desk_local_control_none.pb` | 2822 |
| `2d4013f3c9bee01cffa39cc29f5795634e9df9ecc1cb2fc1e04ffbb7b609bde7` | 768 |
| `45151c46a91aa47a0f82a461521528ff0cd217df1306d31be44289182f685615` | 76800 |
| `signed_in_home.png` | 4176 |
| `title_focused.png` | 4176 |
| `title_focused_near.png` | 4189 |
| `title_focused_far.png` | 4206 |
| `title_filled.png` | 4176 |
| `date_focused.png` | 4176 |
| `date_filled.png` | 4176 |
| `body_focused.png` | 4175 |
| `body_filled.png` | 4175 |
| `preview_shown.png` | 4175 |
| `post_published.png` | 4175 |

`fixtures/desk_local_control_locate.pb` and `fixtures/desk_local_control_none.pb` are copies of the local site
playbook with the `title_input` control given the same crop reference and fallback `locate_control` or `none`.
Their SHA-256 digests are `dc07e076b3d9e4869f200931a11e41d03c2f2c2e391789165a8b910decb59a83` and
`8ec720ed1e9ab46569acec993969ca2c90c4943275cdcc079390664b83d95950`. The new crop blob is 76800 bytes and was
made from an existing frame with:

```
deskcrop --png tools/e2e/desk/fixtures/signed_in_home.png --rect 240,180,640,40 --control title_input --tol 5 --delta 5 --out tools/e2e/desk/fixtures
```

Its name is `45151c46a91aa47a0f82a461521528ff0cd217df1306d31be44289182f685615`. The match case keeps the normal
`signed_in_home` step screen during locate and moves to the region centre `(560, 200)`. The miss cases use the
existing `title_focused.png` frame during the locate phase so the `signed_in_home` crop misses; the scripted
model answers point `(321, 456)` or `no`. Both control playbooks keep the old screen crop blob.

The scene kit writes the crop blobs into its blob directory at set-up unless the case skips them.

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
| `success` | claim, blob, typing, preview, gate, submit and read-back end in one `live` report with the address; no field text in events |
| `unexpected_screen` | a popup mid-run stops the run and the site, leaves the screen untouched, reports `stopped` with reason `screen`, and rests the site |
| `landmark_failed` | a failed landmark before typing stops with `stopped`/`signin`, sends no input and stops the site |
| `kill_after_submit` | an app restart between submit and report causes no second submit and one `unknown` report with `submitted=true` |
| `prepare_only` | the run pauses at the gate with no submit, reports `stopped`/`gate`, and awaits a person |
| `no_default_question` | `title_focused` names `no_blocker`; the verifier answers only that and returns `unavailable` for `screen_matches`; report `live` |
| `verifier_refused` | verifier refuses preview; no submit; site waits for a person; report is `stopped`/`model_bad_reply` (stop 10); no field text in events |
| `console_then_landmark` | a job runs to live; a console session ends; landmark checker asks `session_alive`; scripted `yes` unlocks; next claim runs |
| `console_then_landmark_no` | same with scripted `no`; console stays locked; next wake sends no claim; status shows `console_lock_reason=signin` |
| `local_hash_match` | every hash matches: report `live`, no step question, preview answers 3, read-back 1, eleven `framecheck.done` outcomes `1` |
| `local_crop_pass` | near `title_focused` frame: hash outcome `2` then crop outcome `1`, no step question, report `live`, twelve outcomes in order |
| `local_crop_model` | far `title_focused` frame: hash `2`, crop `2`, exactly one step question answered, report `live`, twelve outcomes in order |
| `local_crop_missing` | crop blob absent: settings refused with `crop_blob_missing` and its hash in status, no claim, report or run, zero framecheck outcomes |
| `local_control_crop_match` | control crop matches: move goes to `(560, 200)`, one stored point reply, no scripted locate question, report `live` |
| `local_control_crop_miss_locate_point` | crop misses: one scripted locate question labelled `Title` answers `(321, 456)`, move goes there, report `live` |
| `local_control_crop_miss_none` | crop misses, fallback `none`: stored no reply, run stops control missing, report reason `control`, status `control_missing` |
| `local_control_model_no` | crop misses and the scripted model answers `no`: the same control-missing stop and report |

## Determinism and pacing

For each of the nine original cases the test runs the scene twice with seed 42 and compares the sorted SHA-256 listing
of `data/events.raw` and `blobs/` byte for byte. It then runs seed 99 and checks that the outcome text (report fields,
run state, site state and request counts) is identical, and so are the listing and the QMP recording: the input pace is
fixed and a seed changes nothing. The four `desk_e2e_local_same_bytes_case_*` tests run local cases 9 to 12 twice
with seed 42 and compare the same listing. The four `desk_e2e_local_control_same_bytes_case_*` tests do the same for
control cases 13 to 16, which must contain `data/events.raw`.

## Limits

The scene holds all storage in caller-owned static memory; it allocates nothing and has no mutable file-scope state.
The limits in `desk_scene.h` are: data 41,943,040 bytes (the event host push mark), blobs 1,048,576 bytes, shots
262,144 bytes, 4 stat rows, 16 recorded club requests of 2048 body bytes and 256 auth bytes, 64 digest entries,
4000 run turns, 96 settle turns and 100 ms per turn. The original fixture uses 128-byte synthetic screen images;
the local fixture uses the PNG frames above. Their SHA-256 hashes identify screens for the scripted verifier.

## Proof

`//tools/e2e/desk:desk_e2e_test` runs the named cases, `//tools/e2e/desk:desk_same_bytes_test` the thirteen same-bytes tests.
`//tools/e2e/desk:desk_control_e2e_test` runs the four control lookup cases and their four same-bytes tests.
`//tools/e2e/desk:desk_scene_parse_fuzz` fuzzes the key-run, JSON-string and renew-reply helpers.

Wall time of `desk_e2e_test --seed 1` on the development machine for the original twelve tests, measured over
three runs with the built binaries before the local-check cases were added:

| Build | Runs | Median |
|---|---|---|
| `linux_release` | 3.354 s, 3.352 s, 3.241 s | 3.352 s |
| `linux_san` | 6.646 s, 8.569 s, 8.288 s | 8.288 s |
