# assist.manual_ask

Pure module handling manual posting actions (`manual_list`, `manual_pack`, `manual_posted`, `manual_skip`) in
`systems/posting` subsystem `assist` (scope 4).
It holds no writable static data, performs no I/O, reads no clock, allocates nothing, and calls no other
system module.

## Declared tools (family `posting`)

Tool indices live at `8..11` directly after `desk_setup`'s `3..7` (`desk_ask` uses `0..2`).

| Index | Tool | Action | Purpose |
|---:|---|---|---|
| 8 | `posting_manual_list` | `manual_list` | Lists waiting manual packs oldest first (max 16 per page, no text). |
| 9 | `posting_manual_pack` | `manual_pack` | Returns the approved text, also as a blob reference, the character limits, images, checklist, site name, and due time. Refuses with `bad_content` when the approval no longer holds or a picture is missing its address. |
| 10 | `posting_manual_posted` | `manual_posted` | Records a live `https://` URL and emits `assist.manual_link_recorded`. |
| 11 | `posting_manual_skip` | `manual_skip` | Closes an open pack with `close_reason` `1..5` and emits `assist.manual_closed`. |

## Caller gating (fail closed)

- Only `CALL_CALLER_PERSON` (`1`) with `person != 0` is admitted; readers (`2`), logged callers (`3`), and
  `person == 0` receive `not_allowed`.
- Active owners (from `assist.setup_owners`), enabled approvers (from bound `editorial.posting_approver_set`),
  and editors (`role == 2`, from bound `editorial.posting_editor_set`) may call all four actions.
- Readers (`role == 1` in `editorial.posting_editor_set`) may call read-only `manual_list` and `manual_pack`
  and are refused on `manual_posted` and `manual_skip`, matching `posting_ask`.
- Empty access lists and unseeded owners refuse everyone.

## Unemitted `assist.manual` folds

`assist.manual` folds `assist.manual_opened`, `assist.manual_alerted`, `assist.manual_link_recorded`,
`assist.manual_closed`, `editorial.pub_due`, `assist.clock.tick`, and `assist.clock.wake`.
Before this module, nothing emitted `assist.manual_link_recorded` (`manual_posted`) or `assist.manual_closed`
(`manual_skip`). `manual_set_image_base` has no event in `assist.manual`; `posting.content` folds
`editorial.image_base_set`.

## Wire answers

All replies are compact JSON encoded through `lib/view/rows`.

- `manual_list`: `{"status":"ok","total":N,"offset":O,"items":[{"pub_id":"...","post_id":"...","channel":C,
  "revision":R,"due_utc":T,"attempt":A,"alerted":true|false}]}`.
- `manual_pack`: `{"status":"ok","pub_id":"...","post_id":"...","channel":C,"site":"...","revision":R,
  "due_utc":T,"approval_hash":"...","text_hash":"...","text_bytes":B,"title_max_chars":H,"text_max_chars":L,
  "images":[{"variant":"...","url":"..."}],"checklist":[...]}`. When `text_bytes > 0`, emits `io.blob_part` and `io.blob_close`,
  and after the JSON the answer holds a line `text:` and then the text as it was approved, to copy from. `H` and `L` are the
  channel's limits from its description; 0 says that the description sets none.
- `manual_posted`: `{"status":"ok","duplicate":false|true,"pub_id":"...","url":"..."}`.
  Repeating the exact same address acknowledges with `duplicate:true` and emits no link event.
  A different address on a linked pack returns `already_posted`.
  An explicit `"checklist_checked":false` returns `checklist_unchecked`.
- `manual_skip`: `{"status":"ok","pub_id":"...","reason":R}`.
- URL checks: `manual_url_valid` (`https://`, non-empty host, printable non-space ASCII, `1..512` bytes).
  Neither `assist.manual` nor `editorial.route_set` records allowed hosts.

## Audit

Every handled call writes one `assist.manual_audited` (32 B): `pub_id` (or zero), `call_conn`, `person`,
`action` (`0..4`), `caller` (`0..5`), `outcome` (`1..4`), and `reason` (`0..15`), with no text or URL.

## Limits and failure cases

- Editors cap: `128`; approvers cap: `64`; site names cap: `16` (32 B each); audit ring: `64`.
- List page size: default `16`, max `16`; offset: `0..6144`.
- URL length: `1..512` bytes; `close_reason`: `1..5` (distinct from `desk_report`'s string `reason`).
- Passes over tool indices outside `8..11` so `desk_ask` (`0..2`) and `desk_setup` (`3..7`) handle theirs.
- State size: `manual_ask_state` is `4,256` bytes (`<= EV_MAX_STATE_BYTES`).

## Tests

`tests/manual_ask_bench.c` runs the module under `evtest` with invented references and local pack fixtures.
`manual_ask_access_test` and `manual_ask_actions_test` cover the original gating and action paths.
`manual_ask_audit_access_test` pins caller gates, ticket and address drops, tool pass-through and clock refusals.
`manual_ask_audit_list_test` and `manual_ask_audit_pack_test` pin list and pack argument refusals and bounds.
`manual_ask_audit_posted_test`, `manual_ask_audit_url_test` and `manual_ask_audit_skip_test` pin posted, URL and skip refusals.
`manual_ask_audit_fold_test`, `manual_ask_audit_fold_site_test` and `manual_ask_audit_caps_test` pin stored-event drops and caps.
`manual_ask_audit_envelope_test` pins reader, scratch, state and emit reserve refusals.
`manual_ask_fuzz` drives structured and raw arguments, stored calls and stored folds.
