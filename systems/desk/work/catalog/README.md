# desk.work catalog

Subsystem catalog for `systems/desk/work` (scope 2, kinds from 8192). It has 103 entries.
The layouts of kinds 85 to 102 live in `systems/desk/work/catalog_page`.
Entry names carry the `work.` prefix required by `tools/evlock.py lint`.
Run and verify record layouts live in the header-only helper `systems/desk/work/catalog_records` (`catalog_records.h`).

| Index | Kind | Entry | Fixed | Tail (max) | Border |
|---|---|---|---|---|---|
| 0 | 8192 | `work.playbook_loaded` | 48 B | records (`work_step` 120 B, max 64 = 7680 B) | external |
| 1 | 8193 | `work.run_wanted` | 104 B | none | external |
| 2 | 8194 | `work.run_started` | 112 B | none | external |
| 3 | 8195 | `work.step_started` | 16 B | none | external |
| 4 | 8196 | `work.step_ended` | 16 B | none | external |
| 5 | 8197 | `work.verify_asked` | 48 B | none | external |
| 6 | 8198 | `work.verify_answered` | 48 B | none | external |
| 7 | 8199 | `work.gate_opened` | 40 B | none | external |
| 8 | 8200 | `work.gate_refused` | 40 B | none | external |
| 9 | 8201 | `work.run_ended` | 48 B | none | external |
| 10 | 8202 | `work.rejected` | 16 B | none | external |
| 11 | 8203 | `work.tick` | 8 B | none | external |
| 12 | 8204 | `work.typed_content` | 40 B | none | external |
| 13 | 8205 | `work.preview_fields` | 48 B | records (`work_field_ref` 40 B, max 12 = 480 B) | external |
| 14 | 8206 | `work.preview_asked` | 80 B | none | external |
| 15 | 8207 | `work.preview_ended` | 48 B | none | external |
| 16 | 8208 | `work.gate_result` | 80 B | none | external |
| 17 | 8209 | `work.readback_loaded` | 48 B | records (`work_step` 120 B, max 16 = 1920 B) | external |
| 18 | 8210 | `work.readback_started` | 48 B | none | external |
| 19 | 8211 | `work.readback_address` | 16 B | text (max 512 B) | external |
| 20 | 8212 | `work.readback_ended` | 80 B | text (max 512 B) | external |
| 21 | 8213 | `work.step_classes_set` | 40 B | records (`work_step_class` 1 B, max 64 = 64 B) | external |
| 22 | 8214 | `work.retention_set` | 16 B | none | external |
| 23 | 8215 | `work.frame_removed` | 56 B | none | external |
| 24 | 8216 | `work.verify_usage` | 48 B | none | external |
| 25 | 8217 | `work.site_rest_set` | 24 B | none | external |
| 26 | 8218 | `work.site_hours_set` | 16 B | none | external |
| 27 | 8219 | `work.site_cleared` | 48 B | none | external |
| 28 | 8220 | `work.site_clear_refused` | 48 B | none | external |
| 29 | 8221 | `work.person_needed` | 48 B | none | external |
| 30 | 8222 | `work.site_start_refused` | 56 B | none | external |
| 31 | 8223 | `work.guest_click_wanted` | 16 B | none | external |
| 32 | 8224 | `work.guest_type_wanted` | 8 B | text (max 2048 B) | external |
| 33 | 8225 | `work.guest_key_wanted` | 8 B | none | external |
| 34 | 8226 | `work.guest_screen_wanted` | 8 B | none | external |
| 35 | 8227 | `work.guest_input_refused` | 8 B | none | external |
| 36 | 8228 | `work.guest_screen_frame` | 64 B | none | external |
| 37 | 8229 | `work.guest_screen_refused` | 8 B | none | external |
| 38 | 8230 | `work.guest_console_locked` | 8 B | none | external |
| 39 | 8231 | `work.site_start_allowed` | 104 B | none | internal |
| 40 | 8232 | `work.typed_fields` | 48 B | records (`work_typed_field` 40 B, max 12 = 480 B) | internal |
| 41 | 8233 | `work.run_stop_detail` | 16 B | none | external |
| 42 | 8234 | `work.verify_replied` | 48 B | none | external |
| 43 | 8235 | `clock.tick` (library) | 8 B | none | external |
| 44 | 8236 | `clock.wake` (library) | 8 B | none | external |
| 45 | 8237 | `io.blob_stored` (library) | 40 B | none | external |
| 46 | 8238 | `outcall.want` (library) | 72 B | none | internal |
| 47 | 8239 | `outcall.go` (library) | 96 B | none | internal |
| 48 | 8240 | `outcall.result` (library) | 72 B | none | internal |
| 49 | 8241 | `outcall.done` (library) | 72 B | none | internal |
| 50 | 8242 | `outcall.request` (library) | 64 B | text (max 65440 B) | external |
| 51 | 8243 | `outcall.answered` (library) | 104 B | text (max 65400 B) | external |
| 52 | 8244 | `work.readback_wait_set` | 8 B | none | external |
| 53 | 8245 | `work.run_stop_wanted` | 48 B | none | internal |
| 54 | 8246 | `work.club_config_set` | 24 B | text (max 384 B) | external |
| 55 | 8247 | `work.club_job_claimed` | 152 B | records (`work_club_image_ref` 40 B, max 4 = 160 B) | external |
| 56 | 8248 | `work.club_report_queued` | 56 B | text (max 768 B) | external |
| 57 | 8249 | `work.club_report_done` | 48 B | none | external |
| 58 | 8250 | `work.club_claim_done` | 16 B | none | external |
| 59 | 8251 | `work.guest_move_wanted` | 16 B | none | external |
| 72 | 8264 | `work.playbook_mods_set` | 40 B | records (`work_step_mod` 1 B, max 64 = 64 B) | external |
| 73 | 8265 | `work.site_enabled_set` | 48 B | none | external |
| 74 | 8266 | `work.site_rested` | 56 B | none | external |
| 75 | 8267 | `outcall.request_headers` (library) | 80 B | text (max 65424 B) | external |
| 76 | 8268 | `outcall.answered_headers` (library) | 104 B | text (max 65400 B) | external |
| 77 | 8269 | `work.guest_landmark_wanted` | 48 B | none | external |
| 78 | 8270 | `work.guest_landmark_checked` | 16 B | none | external |
| 79 | 8271 | `outcall.request_blobs` (library) | 224 B | text (max 65280 B) | external |
| 80 | 8272 | `outcall.answered_blobs` (library) | 104 B | text (max 65400 B) | external |
| 81 | 8273 | `framecheck.wanted` (library) | 88 B | none | external |
| 82 | 8274 | `framecheck.done` (library) | 48 B | none | external |
| 83 | 8275 | `work.screen_checks_loaded` | 40 B | records (`work_screen_check` 48 B, max 128 = 6144 B) | external |
| 84 | 8276 | `work.control_checks_loaded` | 40 B | records (`work_control_check` 112 B, max 64 = 7168 B) | external |
| 85 | 8277 | `work.page_plan_loaded` | 88 B | records (`work_page_step` 8 B, max 64 = 512 B) | external |
| 86 | 8278 | `work.page_run_started` | 72 B | none | internal |
| 87 | 8279 | `work.page_moved` | 8 B | none | internal |
| 88 | 8280 | `work.page_asked` | 88 B | none | external |
| 89 | 8281 | `pageread.done` (library) | 40 B | none | external |
| 90 | 8282 | `work.page_stopped` | 24 B | none | external |
| 91 | 8283 | `work.site_looking_set` | 80 B | none | external |
| 92 | 8284 | `work.page_release_wanted` | 16 B | none | external |
| 93 | 8285 | `work.page_released` | 16 B | none | external |
| 94 | 8286 | `work.page_link_wanted` | 80 B | none | external |
| 95 | 8287 | `work.page_link_written` | 16 B | none | external |
| 96 | 8288 | `work.run_yes_set` | 152 B | none | external |
| 97 | 8289 | `work.yes_wanted` | 112 B | none | internal |
| 98 | 8290 | `work.yes_answered` | 40 B | none | internal |
| 99 | 8291 | `work.club_way_set` | 8 B | none | external |
| 100 | 8292 | `work.club_terms` | 88 B | none | internal |
| 101 | 8293 | `work.club_question` | 112 B | none | internal |
| 102 | 8294 | `work.club_answer` | 40 B | none | internal |

## Screen checks

`work.screen_checks_loaded` (83, `work_screen_checks_loaded` in `work_screen.h`) carries playbook-keyed local
screen checks for `lib/drv/framecheck`. Fixed part 40 B: `playbook_hash` 32 bytes at 0, `record_count` u16 at 32,
`reserved` 6 bytes at 34. Tail: `record_count` records (1..128) of `work_screen_check`, 48 bytes each.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `step_index` | u16 | playbook step index |
| 2 | `kind` | u8 | 1 hash, 2 crop |
| 3 | `tol_pct` | u8 | crop tolerance 0..100; 0 for hash |
| 4 | `delta` | u8 | crop channel delta; 0 for hash |
| 5 | `reserved` | u8[3] | zero |
| 8 | `left` | u16 | rectangle left |
| 10 | `top` | u16 | rectangle top |
| 12 | `width` | u16 | rectangle width, 1..1280 |
| 14 | `height` | u16 | rectangle height, 1..800 |
| 16 | `ref_hash` | u8[32] | hash expected digest, crop reference blob SHA-256 |

Records are in strictly ascending (`step_index`, `kind`) order, so a step has at most one record of each kind;
a hash record has `tol_pct` and `delta` 0. Every rectangle is non-empty and lies inside 1280x800.
`work_screen_checks_valid` checks the full value rules; `evcat_layout` checks the structural layout and
`evcat_values` checks the per-field ranges. For now, read-back steps and the landmark screen have no records yet.

## Control checks

`work.control_checks_loaded` (84, `work_control_checks_loaded` in `work_control.h`) carries the
playbook-keyed control lookup data for `move` steps. Fixed part 40 B: `playbook_hash` 32 bytes at 0,
`record_count` u16 at 32, `reserved` 6 bytes at 34. Tail: `record_count` records (1..64) of
`work_control_check`, 112 bytes each.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `step_index` | u16 | playbook step index |
| 2 | `has_crop` | u8 | 1 crop lookup present, 0 absent |
| 3 | `tol_pct` | u8 | crop tolerance 0..100; 0 without a crop |
| 4 | `delta` | u8 | crop channel delta; 0 without a crop |
| 5 | `fallback_qid` | u8 | 0 none, `WORK_QID_LOCATE_CONTROL` (4) |
| 6 | `label_len` | u8 | label byte count, 1..64 with fallback else 0 |
| 7 | `reserved` | u8 | zero |
| 8 | `left` | u16 | rectangle left |
| 10 | `top` | u16 | rectangle top |
| 12 | `width` | u16 | rectangle width, 1..1280 |
| 14 | `height` | u16 | rectangle height, 1..800 |
| 16 | `crop_hash` | u8[32] | reference crop blob SHA-256; zero without a crop |
| 48 | `label` | u8[64] | printable ASCII lookup cue; zero after `label_len` |

Records are in strictly ascending `step_index` order. Every record has a crop or a `locate_control`
fallback; a record with neither is refused. Without a crop `tol_pct`, `delta` and `crop_hash` are zero.
Every rectangle is non-empty and lies inside 1280x800. With a `locate_control` fallback `label_len` is
1..64 and every byte up to `label_len` is printable ASCII 0x20..0x7E; otherwise `label_len` is 0 and
all label bytes are zero. `work_control_checks_valid` checks the full value rules; `evcat_layout`
checks the structural layout and `evcat_values` checks the per-field ranges.

## Enumerations

Stop reasons (closed list, pinned by value):
`WORK_STOP_NONE` (0), `WORK_STOP_LANDMARK_FAILED` (1), `WORK_STOP_UNEXPECTED_SCREEN` (2),
`WORK_STOP_PREVIEW_DIFFERS` (3), `WORK_STOP_CAP_REACHED` (4), `WORK_STOP_PERSON_AT_CONSOLE` (5),
`WORK_STOP_VERIFIER_UNAVAILABLE` (6), `WORK_STOP_SUBMIT_GATE_CLOSED` (7), `WORK_STOP_MONITOR_DOWN` (8),
`WORK_STOP_VM_GONE` (9), `WORK_STOP_VERIFIER_REFUSED` (10), `WORK_STOP_CONTROL_MISSING` (11).

Run results:
`WORK_RESULT_NONE` (0), `WORK_RESULT_DONE` (1), `WORK_RESULT_STOPPED` (2),
`WORK_RESULT_UNKNOWN` (3), `WORK_RESULT_WAITS_PERSON` (4).

Next actions on end:
`WORK_NEXT_NONE` (0), `WORK_NEXT_READBACK` (1), `WORK_NEXT_PERSON` (2).

Step kinds:
`WORK_STEP_MOVE` (1), `WORK_STEP_CLICK` (2), `WORK_STEP_TYPE` (3),
`WORK_STEP_UPLOAD` (4), `WORK_STEP_KEY` (5), `WORK_STEP_WAIT` (6).

Step flags:
`WORK_STEP_FLAG_SUBMIT` (1), `WORK_STEP_FLAG_PREVIEW` (2), `WORK_STEP_FLAG_LANDMARK` (4),
`WORK_STEP_FLAG_LOCATE` (8).

Step phases:
`WORK_PHASE_ACT` (1), `WORK_PHASE_CAPTURE` (2), `WORK_PHASE_CHECK` (3), `WORK_PHASE_LOCATE` (4).

Reject reasons:
`BUSY` (1), `NO_PLAYBOOK` (2), `HASH_MISMATCH` (3), `BAD_PLAYBOOK` (4),
`BAD_FLAGS` (5), `BAD_STEP` (6), `BAD_ANSWER` (7), `NO_RUN` (8), `CONSOLE_LOCKED` (9), `NOT_RELEASED` (10).

Preview field codes (`work.preview_fields`, `work.preview_asked`, `work.preview_ended`):
`NONE` (0), `TITLE` (1), `SHORT_TEXT` (2), `BODY_TEXT` (3), `EVENT_DATE` (4), `EVENT_TIME` (5),
`LINEUP` (6), `DRESS_CODE` (7), `TICKET_NOTE` (8), `EVENT_URL` (9), `IMAGE_COUNT` (10).

Gate results (`work.gate_result`):
`OPENED` (1), `REFUSED` (2), `WAITS_PERSON` (3), `DONE_DRY` (4).
Sub-reasons: `NONE` (0), `NOT_READY` (1), `PREVIEW` (2), `APPROVAL` (3), `LOCKED` (4),
`DRY_RUN` (5), `PREPARE_ONLY` (6).

Read-back codes:
Triggers: `SUBMIT` (1), `UNKNOWN` (2). Results: `LIVE` (1), `UNKNOWN` (2).
Defaults: 3 tries, 60 ticks apart (max 16 tries, 3600 ticks, 16 steps, 512-byte URL).

Retention classes (`work.step_classes_set`, `work.frame_removed`):
`WORK_RETENTION_KEEP` (1), `WORK_RETENTION_SHORT` (2).
Retention spans (`work.retention_set`):
Short: default 86,400 s (24 h), bounds 3,600..2,592,000 s (1 h..30 d).
Keep: default 7,776,000 s (90 d), bounds 604,800..63,072,000 s (7 d..730 d).

Site rest start reasons (`work.site_start_refused`):
`WORK_START_ALLOWED` (0), `WORK_START_WAITS_PERSON` (1), `WORK_START_RESTING` (2),
`WORK_START_OUTSIDE_HOURS` (3), `WORK_START_TOO_SOON` (4), `WORK_START_OTHER_ACTIVE` (5),
`WORK_START_DISABLED` (6).

Site clear refusal reasons (`work.site_clear_refused`):
`WORK_CLEAR_REFUSE_UNKNOWN_SITE` (1), `WORK_CLEAR_REFUSE_NOTHING_OPEN` (2),
`WORK_CLEAR_REFUSE_BAD_PERSON` (3), `WORK_CLEAR_REFUSE_BAD_REASON` (4).

Site rest spans (`work.site_rest_set`, `work.site_hours_set`):
Warning rest: default 86,400 s (24 h), bounds 3,600..2,592,000 s (1 h..30 d).
Repeat within 7 days (604,800 s) doubles the previous warning rest up to 2,592,000 s (30 d).
Person rest command minutes: 1..43,200 (1 min..30 d).
Other person-stop rest: default 0 s, bounds 0..2,592,000 s (0..30 d).
Minimum run gap: default 1,800 s (30 min), bounds 0..86,400 s (0..24 h).
Working hours: UTC minute of day `0..1439`, disabled by default (always open).

Verify question kinds (`work.verify_replied.question_kind`):
`WORK_QKIND_STEP` (1), `WORK_QKIND_PREVIEW` (2), `WORK_QKIND_READBACK` (3).
`work.verify_replied` leaves `question_kind` unbounded at input so modules ignore or reject unknown kinds.
`work.typed_fields` carries `field_hash[32]`, `field_len` (`0..2048`), and `field_code` (`1..10`) with no text.
`work.run_stop_detail` reports the failing field index (`detail`) alongside `stop_reason` (`0..11`).

Verify answer codes (closed list, pinned by value):
`WORK_VERIFY_YES` (1), `WORK_VERIFY_NO` (2), `WORK_VERIFY_POINT` (3), `WORK_VERIFY_PRESENT` (4),
`WORK_VERIFY_ABSENT` (5), `WORK_VERIFY_AMBIGUOUS` (6), `WORK_VERIFY_UNAVAILABLE` (7),
`WORK_VERIFY_BAD_REPLY` (8), `WORK_VERIFY_REFUSED` (9).

Site control entries:
- `work.site_enabled_set`: `site_key[32]`, `changed_time_us` (i64), `person_id` (1..UINT32_MAX), `enabled` (0..1), `reserved[3]`.
- `work.site_rested`: `site_key[32]`, `rest_until_us` (i64), `requested_time_us` (i64), `person_id` (1..UINT32_MAX), `reserved[4]`.

## Ranges and padding

Every struct uses fixed-width integers and explicit zero-checked `reserved` bytes with no implicit padding.
Intent inputs leave enum/flag fields open where the `run` module rejects or stops on invalid values.

Read-back wait limit (`work.readback_wait_set`): default 600 ticks, bounds 1..86400 ticks.

Stop request reasons (`work.run_stop_wanted`):
`WORK_STOP_REQ_LEASE_LOST` (1), `WORK_STOP_REQ_JOB_UNKNOWN` (2), `WORK_STOP_REQ_NOT_ALLOWED` (3),
`WORK_STOP_REQ_NOT_SENDABLE` (4).

Club call results (`work.club_report_queued`, `work.club_report_done`):
`WORK_CLUB_RES_LIVE` (1), `WORK_CLUB_RES_FAILED` (2), `WORK_CLUB_RES_UNKNOWN` (3), `WORK_CLUB_RES_STOPPED` (4).

Club report outcomes (`work.club_report_done`):
`WORK_CLUB_REP_ACKED` (1), `WORK_CLUB_REP_LEASE_LOST` (2), `WORK_CLUB_REP_JOB_UNKNOWN` (3),
`WORK_CLUB_REP_NOT_ALLOWED` (4).

Club claim/renew outcomes (`work.club_claim_done`):
`WORK_CLUB_CLAIM_EMPTY` (1), `WORK_CLUB_CLAIM_BAD_JOB` (2), `WORK_CLUB_CLAIM_REFUSED` (3),
`WORK_CLUB_CLAIM_FAILED` (4), `WORK_CLUB_CLAIM_LEASE_LOST` (5), `WORK_CLUB_CLAIM_RENEWED` (6),
`WORK_CLUB_CLAIM_STOPPED` (7). With 7, `detail` is one of `WORK_CLUB_WHY_*` (`1..12`): why the club refused the post.

## Fuzz smoke

`work_values_fuzz` validates all 103 entries, including the page events (85 to 102), `work.guest_landmark_wanted` (77),
`work.guest_landmark_checked` (78), `outcall.request_headers` (75), `outcall.answered_headers` (76),
`outcall.request_blobs` (79), `outcall.answered_blobs` (80), `framecheck.wanted` (81), `framecheck.done` (82),
`work.screen_checks_loaded` (83), `work.control_checks_loaded` (84), `work.playbook_mods_set` (72),
`work.site_enabled_set` (73), `work.site_rested` (74), `work_club_image_ref` records, and reserved bytes.

## Lock file

`work.lock` is generated by `python3 -I -B tools/evlock.py write systems/desk/work/catalog > systems/desk/work/catalog/work.lock`.
