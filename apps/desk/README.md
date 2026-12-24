# desk application

`apps/desk` binds `systems/desk` (`desk_system_bind` with `DESK_APP_SYSTEM + 1`) to its drivers, its own raw event
file (`events.raw`), its own blob store, and its own secrets store.
Nothing links `apps/desk` or `lib/drv/guestmon` into `apps/club` or `apps/demo`.

## Packages

- `apps/desk/app`: composition root library (`desk_application`, bridge table, key/coordinate maps,
  driver loop wiring, external input gate, replay).
- `apps/desk/keys`: the keys held down on the guest's keyboard.
- `apps/desk/maps`: the key and coordinate maps and the rule for a secret's name.
- `apps/desk/pages`: loads a format 2 plan with its site's description and asks the page reader for `work.page_run`.
- `apps/desk/link`: writes the start page of the guest, with the loaded plan's start address behind its one link.
- `apps/desk/opening`: lets go of every key before a page is brought up, and passes on the order to write the link.
- `apps/desk/ctl_cfg`: pure parsers, validators, playbook/read-back converters, and path/owner helpers.
- `apps/desk/guest_cfg`: the guest's settings, from the settings file to the guest launch settings.
- `apps/desk/ctl_status`: status text and name helpers, status file reader, and net counter status renderer.
- `apps/desk/ctl_spool`: control request codec, spool clear processor, and shared desk control state types.
- `apps/desk/ctl`: settings applier, status file renderer/reader, and observer.
- `apps/desk/root`: CLI parser and validator, POSIX world, `desk_worker` binary, and end-to-end tests.
- `tools/e2e/desk`: the end-to-end scenario from a due job to its report with scripted monitor, club, and verifier.

## Bound components

| Desk port / concern | Bound driver or module | Notes |
|---|---|---|
| `work.guest_move_wanted` | `guest.input_move_wanted` | Bridge table (`desk_app_bridge_table`) |
| `work.guest_click_wanted` | `guest.input_click_wanted` | Bridge table (`desk_app_bridge_table`) |
| `work.guest_type_wanted` | `guest.input_type_wanted` | Bridge table (with tail; literals and staged media paths) |
| `work.guest_blob_type_wanted` | `guest.input_blob_type_wanted` | Bridge table (hash, offset, length, key event count only) |
| `work.guest_key_wanted` | `guest.input_key_wanted` | Bridge table |
| `work.guest_screen_wanted` | `guest.screen_wanted` | Bridge table |
| `work.run_started` | `guest.input_run_started` | Bridge table (`run_id`, `site_id`) |
| `work.run_ended`, `work.page_release_wanted` | `guest.input_end_wanted` | Bridge table (no field); parts of the ended act are dropped |
| `guest.input_refused` | `work.guest_input_refused` | Bridge table |
| `guest.input_done` | `work.guest_input_done` | Bridge table |
| `guest.screen_frame` | `work.guest_screen_frame` | Bridge table (also direct fold to `evidence`) |
| `guest.screen_refused` | `work.guest_screen_refused` | Bridge table |
| `guest.console_locked` | `work.guest_console_locked` | Bridge table; also cancels queued monitor work |
| `guest.monitor_down` | `work.guest_monitor_down` | Bridge table (also direct fold to `club_calls`) |
| `guest.vm_event` | `work.guest_vm_event` | Bridge table |
| `guest.console_landmark_wanted` | `work.guest_landmark_wanted` | Bridge table; feeds `work.landmark_check` |
| `work.guest_landmark_checked` | `guest.console_landmark_checked` | Bridge table; `guest.console_landmark_checked` stays a direct external input too |
| `guest.driver_pointer_move` | `lib/drv/guestmon` (`pointer_move`) | Scaled `0..dim-1` to `0..32767` |
| `guest.driver_button` | `lib/drv/guestmon` (`button`) | Same codes `1..3` and `pressed` `0..1` |
| `guest.driver_key` | `lib/drv/guestmon` (`key`) | Closed key map; unmapped keys refused and counted |
| `guest.driver_blob_key` | `lib/drv/guestmon` (`key`) | Reads slice from `blobs_drv` at send time; zeroes scratch |
| `guest.driver_screen_wanted` | `lib/drv/guestmon` (`screendump`) | Emitted only when `guest.screen` accepts |
| `guestmon.done` / `shot_done` | `guest.input_sent` / `guest.screen_captured` | Supplies configured `display_width`, `display_height` |
| `guestmon.failed` | `guest.input_failed` / `guest.screen_failed` | Routed by active request kind |
| `guestmon.up` / `down` / `vm_event` | `guest.monitor_up` / `down` / `vm_event` | Forwarded into `desk_system` |
| Console lock probe | `lib/drv/consolelock` | `HELD` (1) -> `PROBE_HELD`; errors `2..6` -> `UNKNOWN` |
| `work.clock_tick` / `work.clock_wake` | `lib/drv/clock` (binding 0, loop slot 0) | Asked clock over `ports_clock_t` |
| `guest.clock_tick` / `guest.clock_wake` | `lib/drv/clock` (binding 1, loop slot 0) | Asked clock over `ports_clock_t` |
| `work.outcall_request_headers` / `answered_headers` | `lib/drv/https` | Auth injected by secret name via `lib/drv/secrets` |
| `work.media_stage_wanted` / `staged` | `desk_media.c` | Stages `image_1..image_4` (`0640`); clears on run end, start, and claim |
| `work.io_blob_stored` | `lib/drv/blobs` | Shared `stored_only` row for `https` and `guestmon` |
| `framecheck.wanted` / `framecheck.done` | `lib/drv/framecheck` | Bound at driver 3; hash and crop screen checks over the blob window |
| `work.page_asked` / `pageread.done` | `lib/drv/pageread` through `apps/desk/pages` | Bound at driver 4, only with `--reader-socket`; the names come from the plan in memory |
| `work.page_stopped` | `lib/drv/pageread` | Ends an open question |
| `work.page_release_wanted` / `page_released` | `apps/desk/opening` | Alt goes up first; the answer comes when the guest has taken all of it |
| `work.page_link_wanted` / `page_link_written` | `apps/desk/link` through `apps/desk/opening` | Only with `--guest-folder`; otherwise "cannot write" |
| Playbook screen checks | `apps/desk/ctl` settings apply | Crop blobs checked via `blobs_drv`; `work.screen_checks_loaded` follows load and mods |
| Playbook control checks | `apps/desk/ctl` settings apply | Crop blobs checked; `work.control_checks_loaded` follows screen checks and load |
| `events.raw` | `lib/rt/evhost` / `lib/rt/evreplay` | Replayed before any driver runs |

A playbook whose listed crop blob is missing or whose length is not `width * height * 3` is refused at settings load.
The refusal names the blob hash in hex: status shows `settings_error_reason=crop_blob_missing:<hash>` or
`settings_error_reason=crop_blob_size:<hash>`, and nothing of that playbook is pushed.

A blob-typed text leaves only its blob hash, slice offsets, key indices, request numbers and timing in `events.raw`, never its bytes or key codes.

## External ports and secret names

- Never reachable from outside the application: `guest.input_move_wanted`, `guest.input_click_wanted`,
  `guest.input_type_wanted`, `guest.input_blob_type_wanted`, `guest.input_key_wanted`, `work.media_staged`,
  all other bridge target inputs, and driver-only reply inputs.
- Verifier port (no client built yet): `work.verify_asked` and `work.preview_asked` remain external entries.
  Unanswered step, preview, and read-back questions
  expire inside `systems/desk` after `work.verify_timeout_set` (configured from `verifier_timeout_s`, default 5 s)
  with `WORK_STOP_VERIFIER_UNAVAILABLE` (6). A `WORK_VERIFY_REFUSED` (9) answer stops at once with
  `WORK_STOP_VERIFIER_REFUSED` (10), never retried, applies the site warning rest, and ends `unknown` after submit.
  Landmark checks capture the sentinel frame while locked, ask `work.verify_asked` (`WORK_QKIND_LANDMARK`) with
  the same timeout, and bridge `work.guest_landmark_checked` to `guest.console_landmark_checked`; a timeout, refused
  capture, or non-`yes` answer reports `passed = 0`. The capture allowance applies while the lock driver is free.
  `guest.console_landmark_checked` also remains an external input for older direct answers.
- Secret names: exactly two (`DESK_CLUB_TOKEN` and `DESK_VERIFIER_KEY` by default, configurable via
  settings and required to be distinct). No site credential exists anywhere in `apps/desk`.

## Desk keys with no `guestmon` key

| Desk key | Code | Action |
|---|---|---|
| `GUEST_KEY_NONE` | `0` | Refused before driver, counted in `unmapped_keys` |
| `GUEST_KEY_F1` .. `GUEST_KEY_F12` | `58` .. `69` | Refused before driver, counted in `unmapped_keys` |
| `GUEST_KEY_SUPER` | `73` | Refused before driver, counted in `unmapped_keys` |

Divergent codes mapped by `desk_app_key_map`: `BACKSPACE` (`51->52`), `ESCAPE` (`52->51`),
`SHIFT` (`70->62`), `CTRL` (`71->63`), `ALT` (`72->64`).
`guestmon` keys `58..61` (`HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`) have no `GUEST_KEY_*` code and are not in the
closed key list of `docs/posting/playbooks.md`.
The playbook and read-back loaders check `desk_app_map_key` at load time so unmapped keys fail load whole.
The app tracks pressed monitor keys (`mon_keys_down`) and releases non-modifiers before modifiers on run stop,
driver failure, monitor reconnect, and after console unlock (zero input is sent while locked). A release that the
monitor refuses is tried 3 times for each new request; while a key is still held nothing else is typed, the request
is refused (`DESK_APP_ERR_STUCK_KEY`), and the run stops for a person.

A stop between the `u` and the closing key of a Ctrl+Shift+U number leaves the number open in the guest, and it takes
the next letters. The desk then releases every key, sends one Escape and releases it, only if nothing else is
possible to have closed or changed the number: the console was not locked or held since, the monitor did not go down,
and the closing key was not sent. A refused Escape is not tried again. When no Escape is sent, `status` says
`half_typed=a half-typed character is open, press Escape once` until the next run starts.

Going back to a build from before the key plan needs a fresh desk log: a log written by this build keeps `guest.input`
busy there.

## Text the keys cannot type

Text is typed with the key plan (`systems/desk/shared/key_plan`): a US QWERTY guest layout with the Bulgarian letters
on the right Alt layer. A content field with a character that needs a number (emoji, `ѝ`, `é`), a line break, a tab, a
control character or a mark that turns text around fails the job before the first key with reason `"text not typeable"`
and the total count of such characters. A key read from a content file is pressed only if it writes a character, or is
Shift or right Alt. The desk does not type partial or altered text and uses no workaround.

The key plan can spell any other character as a number (`Ctrl+Shift+U`), but the desk refuses those until a way to
close the number is measured that cannot press a button.

## Open decisions and upstream gaps

- **Club blob endpoint:** `apps/club` exposes `POST /mcp` (served by `mcpserve`). The desk calls `POST <path>`
  JSON-RPC 2.0 `tools/call` `name: "posting"` with `action: "desk_blob"`, `job_id`, `lease_seq`, and `hash`
  (`to_blob = 1`). It reads the JSON-RPC 2.0 envelope and requires `result.content[0].text` to be a JSON object
  of named approved post fields (`title`, `short_text`, `body_text`, `event_date`, `event_time`, `lineup`,
  `dress_code`, `ticket_note`, `event_url`); plain text fails with `"bad content"`. `desk_blob` has no image
  answer: `docs/posting/content.md` forbids image bytes in the club's blob store and the club refuses jobs
  carrying images.
- **Blob size cap:** `lib/drv/blobs` caps stored blobs at `1048576` bytes (1 MiB), while the catalog allows
  images up to `16777216` bytes (16 MiB). Claimed images over 1 MiB fail before fetch with `"blob too large"`.
- **Media staging:** `docs/posting/desk.md` leaves open the guest mount path (desk defaults to `/media`,
  configurable via `--guest-media-dir` or `guest_media_dir`), sharing mechanism (`virtio-fs` vs `9p`), and
  file extensions (staging writes literal slot names `image_1..image_4` with mode `0640` in a `0750` dir).

## Seams worked around inside `apps/desk`

No seam remains worked around inside `apps/desk`. Seam 1 is closed: `lib/mod/guestmon/catalog` and
`lib/mod/consolelock/catalog` entries are appended to the `guest` catalog and bound in `desk_system`; both drivers
push directly into the desk log through the ordinary `evhost` inlet, with no in-process RAM inbox. Seam 8 is closed:
`outcall.request_headers` and `outcall.answered_headers` carry the literal `MCP-Protocol-Version`, `Mcp-Method`,
and `Mcp-Name` headers. Seams 2, 3, 4, 5, 6, 7, 9, 10, and 11 are also closed in `systems/desk`.

## Local control (no listening port)

`desk_worker` opens no listening control port and keeps one writer of `events.raw`.

- `desk_worker guest-args --settings PATH [--program PATH]` prints the program path (`qemu-system-x86_64` by
  default) then the guest launch argument list one per line from the settings file, and opens only that settings
  file. The desk does not start the guest yet; `systems/desk/guest/guest_launch` builds the list.
- `desk_worker status --status PATH [--max-age SEC] [--net-counter PATH]` prints the status file written
  atomically by the worker (mode `0600`) and the guest refused-connection counter.
  `--net-counter` defaults to `/run/desk-net/refused`; the file is read with a bounded read of at most 64 bytes
  and must hold one line `refused_count <packets> <bytes>`. It prints `refused_connections=<packets>` and
  `refused_counter_age_s=<seconds since the file changed>`. A missing, unreadable, or malformed file prints
  `refused_connections=unknown`, `refused_counter_age_s=unknown`, and `refused_counter_reason=missing` or `bad`
  without failing the status. It opens no event log, blob store, socket, credentials file, spool directory, or network.
  The root `desk-net-counter.service` and timer from `tools/deskimage` run the installed
  `/usr/local/libexec/desk-net-counter` script (mode `0755`) every `60` s; install the script with both units.
- `desk_worker clear SITE --spool DIR`, `rest SITE MINUTES --spool DIR`, `enable SITE --spool DIR`, and
  `disable SITE --spool DIR`, `look SITE --spool DIR`, `nolook SITE --spool DIR`,
  `yes SITE PLAN_SHA256 CONTENT_SHA256 --spool DIR` and `noyes SITE --spool DIR` each write one request file atomically (mode `0600`) to a `0700` spool
  directory and exit. Each opens only that directory.
- A settings file (`--settings PATH`) loads playbooks (checked by SHA-256), read-back scripts, hours, rest,
  step classes, retention, verifier timeout, read-back wait, club config, console settings, landmarks,
  input caps, frame, seed, and screen size. Only differing values emit events.
- `site_hours` and `site_rest` remain global defaults; per-site `rest`, `enable`, and `disable` requests
  append `work.site_rested` or `work.site_enabled_set` for one site; `look` and `nolook` append
  `work.site_looking_set`, and `yes` and `noyes` append `work.run_yes_set`, for our own test pages only.
- The status file shows per site `enabled`, `resting_until_utc`, `rest_length_s`, and `warnings_7d`, plus
  `last_control_site`, `last_control_command`, `last_control_outcome`, and `last_control_reason`.
- The status file says which yes a run used (`run_yes`, its way, person and times) and why no run starts while the
  keys of the last one are not known to be released (`page_run_ending`).
- The status file also shows `last_run_tokens_in` and `last_run_tokens_out` of the last finished run from
  `evidence` (`none` when no run finished), `verifier_refusals_7d` counting refusal stops observed since the
  worker started, in the last seven days (at most `256` saved timestamps), and `sites_truncated=true` when site lines exceed the `8192`-byte
  cap; the status stop reason `verifier_refused` names a refusal stop.
- After a run has started, the status file shows the active or last run's local screen check counts from
  `verify_client`: `local_checks_asked`, `local_checks_matched`, `local_checks_model` (fell back to the model),
  and `local_checks_no`. Those four lines are absent before any run. A playbook refused for a crop blob shows
  its reason in `settings_error_reason` (`crop_blob_missing:<hash>` or `crop_blob_size:<hash>`); no
  `playbook_refused` line is written.

See [root/README.md](root/README.md) for step-by-step operation.

## Not built yet

- Verifier client (HTTP/local model).
- Guest VM start/stop lifecycle management.
- Club-side image answer for `desk_blob` and image blob size above `1048576` bytes in `lib/drv/blobs`.

**Enter, line breaks and focus.** A number is closed with space. The desk presses a plain Enter only for a step
that asks for the Enter key, never while a text is typed; the key gate refuses it otherwise. A line break is
Shift+Enter and is typed only when the request says that the field has several lines. Nothing says so yet, so a
text with a line break is refused before the first key, and so is a tab. The app keeps what is known about the
focus in `mon_focus`; "elsewhere" stops before the first key and before every number. Nothing reads the focus
from the page yet, that comes with the page reader.

**A space waits for the word.** While a text is typed, every space is a waiting point. `desk_app_word_waiting`
gives its number; the caller answers it with `desk_app_word_answer` when the field shows the word and still has
the focus. "No", or no answer within 5 seconds, stops the run for a person, and a late answer is not taken.
Nothing answers yet, that comes with the page reader, so outside the tests no text with a space gets through.
Characters that need the Ctrl+Shift+U number are refused before the first key.
