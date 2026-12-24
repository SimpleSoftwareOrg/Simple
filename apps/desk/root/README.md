# desk root and `desk_worker`

`apps/desk/root` parses and validates host settings, opens the production POSIX world (or a simulated world
in tests), replays `events.raw` before running any driver, and runs `desk_app_turn`. The end-to-end scenario
lives in `tools/e2e/desk`. Its HTTPS transport (`desk_root_transport.c`) passes the wire's extra headers to
`httpsx_exchange_headers`, and calls `httpsx_exchange` unchanged when there are none.

## Commands

```text
desk_worker serve --data DIR --blobs DIR --shots DIR --credentials PATH \
  --socket PATH --lock PATH --lock-uid UID --club-host HOST \
  [--club-path PATH] [--club-secret NAME] [--verifier-secret NAME] \
  [--media-dir PATH] [--guest-media-dir PATH] \
  [--width N] [--height N] [--verifier-timeout SEC] [--qmp-timeout MS] \
  [--reader-socket PATH] [--guest-folder DIR] \
  [--settings PATH] [--status PATH] [--spool DIR] [--owner-uid UID]

desk_worker guest-args --settings PATH [--program PATH]

desk_worker status --status PATH [--max-age SEC] [--net-counter PATH]

desk_worker clear SITE --spool DIR

desk_worker rest SITE MINUTES --spool DIR

desk_worker enable SITE --spool DIR

desk_worker disable SITE --spool DIR

desk_worker look SITE --spool DIR

desk_worker nolook SITE --spool DIR

desk_worker yes SITE PLAN_SHA256 CONTENT_SHA256 --spool DIR

desk_worker noyes SITE --spool DIR
```

Exit codes: `0` success or clean stop, `1` worker not running, stale status, or failure, `2` bad CLI usage.
All arguments are validated before any directory or file is opened.
`status` opens only the status file directory and the net-counter directory. `clear`, `rest`, `enable`,
`disable`, `look`, `nolook`, `yes`, and `noyes` open only the spool directory. `guest-args` opens only the settings file, checks its owner, mode, and
symlink status as for other commands, prints the program path (`--program`, default `qemu-system-x86_64`) then one
argument per line, and exits `0`; a bad settings value prints one line `desk_worker: <key>: <reason>` and exits `1`.
The optional `--socket PATH` supplies the monitor socket default when `guest_monitor_socket_path` is absent.

## Guest argument list

`desk_worker guest-args --settings PATH [--program PATH]` prints the exact QEMU argument list from the desk's
settings so an operator's service unit and the desk cannot drift. It reads the settings file lines above and starts
nothing. The desk does not start the guest yet.

Example settings lines (invented paths):

```text
guest_name kiosk-guest
guest_kernel_path /fixture/image/vmlinuz
guest_initrd_path /fixture/image/initrd.img
guest_image_path /fixture/image/system.qcow2
guest_profile_path /fixture/profile.qcow2
guest_profile_key_path /fixture/profile.key
guest_filter_socket_path /fixture/filter/socket/filter.sock
guest_run_folder_path /fixture/run
guest_shared_folder_path /fixture/run/media
guest_reader_socket_path /fixture/run/read.sock
guest_monitor_socket_path /fixture/run/qmp.sock
guest_console_socket_path /fixture/run/vnc.sock
guest_memory_mib 3072
guest_cpu_count 4
```

Example output of `desk_worker guest-args --settings /etc/desk/desk.cfg`:

```text
qemu-system-x86_64
-name
guest=kiosk-guest
-machine
q35,accel=kvm,i8042=off,dump-guest-core=off
-cpu
host
-smp
4
-m
3072
-nodefaults
-no-user-config
-sandbox
on,obsolete=deny,resourcecontrol=deny
-kernel
/fixture/image/vmlinuz
-initrd
/fixture/image/initrd.img
-append
console=ttyS0 quiet net.ifnames=0 panic=5
-no-reboot
-serial
file:/fixture/run/console.log
-drive
file=/fixture/image/system.qcow2,format=qcow2,if=virtio,readonly=on
-object
secret,id=profile-key,file=/fixture/profile.key
-drive
file=/fixture/profile.qcow2,format=qcow2,if=virtio,encrypt.key-secret=profile-key,discard=unmap
-device
virtio-vga,edid=on,xres=1280,yres=800
-device
virtio-keyboard-pci
-device
virtio-tablet-pci
-netdev
user,id=net,restrict=on,ipv6=off,guestfwd=tcp:10.0.2.100:3128-cmd:socat -t 300 FD:0,,shut-down UNIX-CONNECT:/fixture/filter/socket/filter.sock
-device
virtio-net-pci,netdev=net
-virtfs
local,path=/fixture/run/config,mount_tag=config,security_model=none,readonly=on
-virtfs
local,path=/fixture/run/media,mount_tag=media,security_model=none,readonly=on
-device
virtio-serial-pci
-chardev
socket,id=read,path=/fixture/run/read.sock,server=on,wait=off
-device
virtserialport,chardev=read,name=desk.read
-qmp
unix:/fixture/run/qmp.sock,server=on,wait=off
-qmp
unix:/fixture/run/stop.sock,server=on,wait=off
-vnc
unix:/fixture/run/vnc.sock
-trace
enable=virtio_input_queue_full
-pidfile
/fixture/run/qemu.pid
```

## How to operate the desk step by step

1. Create directories owned by `desk-app` with mode `0700`: data, blobs, shots, status, spool, and settings.
2. Put credentials in a mode `0400` file owned by `desk-app`. Put no site credential in it.
3. Save each reviewed canonical playbook in the settings directory with mode `0600` and owner `--owner-uid`
   (default: effective UID of `desk_worker`). Compute its lowercase SHA-256 hex digest.
4. Write the settings file with mode `0600` and owner `--owner-uid` (not writable by group or others).
   Lines use single ASCII spaces with no blank-field padding:
   - `site ID NAME` (ID `1..65535`, name `[a-z][a-z0-9_]{2,31}`, max 32)
   - `playbook FILENAME SHA256HEX` (file in settings directory; hash must match)
   - `readback FILENAME SHA256HEX` (optional standalone read-back script; hash must match)
   - `page_plan FILENAME SHA256HEX` and `page_site FILENAME SHA256HEX` (optional, only together, and only with
     `--reader-socket`: a format 2 plan and the reviewed description of its site)
   - `site_hours ENABLED START_MIN_UTC END_MIN_UTC` (`0|1`, `0..1439`, global)
   - `site_rest WARN_S OTHER_S GAP_S` (`3600..2592000`, `0..2592000`, `0..86400`, global)
   - `step_classes PLAYBOOK_SHA256HEX keep,short,...` (`1..64` items)
   - `retention SHORT_S KEEP_S` (`3600..2592000`, `604800..63072000`, `SHORT_S <= KEEP_S`)
   - `verify_timeout TICKS` (`1..60`) and `readback_wait TICKS` (`1..86400`)
   - `club_config HOST PATH SECRET RENEW_S BASE_S MAX_S BUDGET_MS`
   - `guest_media_dir PATH` (absolute path seen by the guest, max `128` bytes, default `/media`)
   - the guest's own settings, `guest_name` to `guest_cpu_count`, needed by `guest-args` only: `apps/desk/guest_cfg/README.md`.
     `guest_tap_name` is refused; `guest_filter_socket_path` replaced it.
   - `console_settings PROBE_LIMIT_TICKS REST_TICKS` (`2..600`, `0..3600`)
   - `console_landmark SITE_ID PLAYBOOK_SHA256HEX CODE`
   - `input_caps ACTIONS RUNS SUBMITS`, `input_frame W H`, `input_seed SEED`, `screen_size W H`
5. Start `desk_worker serve` with `--settings`, `--status`, and `--spool`.
   Before any directory, file, or event log opens, the worker checks `--socket` and `--lock`. A missing path is
   allowed. A `--socket` path that is a symlink, not a Unix socket, or has any mode bit in `0007` is refused with
   `desk_worker: socket symlink`, `desk_worker: socket not a socket`, or `desk_worker: socket open to others`.
   A `--lock` path that is a symlink, not a regular file, or has any mode bit in `0007` is refused with
   `desk_worker: lock symlink`, `desk_worker: lock not a regular file`, or `desk_worker: lock open to others`.
   A refusal prints that one line on standard error, exits `1`, and opens no event log.
   The worker checks owner, mode, and symlink status on every file. A bad file changes nothing, increments
   `settings_errors`, and records `settings_error_line` and `settings_error_reason` in status.
   Valid files emit only entries that differ from current selector state. Restarting adds no duplicate entry.
6. Check health with `desk_worker status --status PATH [--net-counter PATH]`.
   It prints `worker=running` or `worker=not_running` (when missing, bad, or older than `--max-age`, default
   `10` s) followed by `key=value` lines. It also prints `refused_connections=<packets>` and
   `refused_counter_age_s=<seconds since the file changed>` from `--net-counter` (default
   `/run/desk-net/refused`). A missing, unreadable, or malformed counter file prints `refused_connections=unknown`,
   `refused_counter_age_s=unknown`, and `refused_counter_reason=missing` or `bad`, never failing the status.
   Status carries no post text, no secret, and no club host.
7. When a site stops, inspect the console over the SSH lock wrapper, fix the issue, and close the console.
   Confirm `console_locked=false` and `input_events_since_lock=0` and `capture_events_since_lock=0`.
8. Run `desk_worker clear SITE --spool DIR`, `rest SITE MINUTES --spool DIR`, `enable SITE --spool DIR`, or
   `disable SITE --spool DIR` as `--owner-uid`. `look SITE` releases a site for page plans that only look, with the
   description loaded now, and `nolook SITE` takes that back and stops such a run. `look` works for our own test pages only
   (every host below `.test.example`): a command on the host does not prove who gave it. A changed description needs a new `look`.
   `yes SITE PLAN_SHA256 CONTENT_SHA256` is a person's yes to one run of the loaded plan with exactly this content. It is good for one hour
   and used up by the start of the run; `noyes SITE` takes it back and stops such a run. It works for our own test pages only, by the same
   rule in the code; no setting, plan or job can widen it. For every other site only the answer of the club counts, and that way is not built yet.
   The worker processes spool files in name order, checks file owner and mode (`!0022`) and spool mode
   (`0700`), checks `events.raw` so each request runs at most once across crashes, refuses an unknown site,
   emits the matching site entry, stores it before removing the file, and updates `last_control_site`,
   `last_control_command`, `last_control_outcome`, and `last_control_reason` in status (clear also keeps
   `last_clear_site`, `last_clear_outcome`, and `last_clear_reason`). Clear refuses while locked or a run is
   active; rest, enable, and disable apply to one site without interrupting an active run or other sites.
   Status shows per site `enabled`, `resting_until_utc`, `rest_length_s`, and `warnings_7d`. It also shows
   `last_run_tokens_in` and `last_run_tokens_out` of the last finished run (`none` when no run finished),
   `verifier_refusals_7d` for refusal stops observed in the last seven days, and `sites_truncated=true` when site
   lines are cut at the `8192`-byte cap; a refusal stop shows `stop_reason=verifier_refused`.

## Limits and failure rules

- Settings file: max `32768` bytes, max `160` bytes per line, LF only, no CR or control bytes.
- Read-back script file: max `4096` bytes (`readback` line then `1..16` `step` lines); unmapped or bare modifier keys
  are refused at load.
- Playbooks may name only the 8 closed keys (`Enter`, `Tab`, `Shift+Tab`, `Escape`, `Backspace`, `ArrowDown`,
  `ArrowUp`, `Space`); `Shift+Tab` is emitted via `work.playbook_mods_set` (kind 8264).
- Status file: max `8192` bytes, atomic replace with mode `0600`, written at most once per `1000` ms
  (heartbeat every `2000` ms); site blocks that do not fit are omitted and marked `sites_truncated=true`.
- Page plan and site description: max `32768` bytes each. A question to the reader goes over `--reader-socket`,
  the guest's `guest_reader_socket_path`. Without that option no question is ever asked.
- Guest folder: `--guest-folder` is the run folder of the guest. The worker reads `hosts` in it and writes
  `config/start.html`, nothing else, and never makes a folder. Both are opened anew for each link, because the folder is
  new after each start of the guest. Without that option no link is written, and a page run stops before its first key.
  Until the club can say yes to a run it opens pages below `.test.example` only: `page_run` refuses the start of any
  other plan, and `apps/desk/link` writes no other link.
- Net-counter file: read with a bounded read of at most `64` bytes; digits only, no overflow; format
  `refused_count <packets> <bytes>` written by the root counter service and timer from `tools/deskimage`.
  Install that generator's `# deskimage: counter` script as `/usr/local/libexec/desk-net-counter` (mode `0755`)
  together with the `desk-net-counter.service` and `desk-net-counter.timer` units.
- Request file: max `256` bytes, mode `0600`, filename `<20d>-<16hex>.req`.
  Forms: `clear|enable|disable|look|nolook|noyes 1 SITE TIME_US NONCE_HEX`, `rest 1 SITE MINUTES TIME_US NONCE_HEX` and
  `yes 1 SITE PLAN_HEX CONTENT_HEX TIME_US NONCE_HEX`.
  `MINUTES` is `1..43200` (1 minute to the 30-day warning rest cap).
- Spool files from wrong owners, writable by others, symlinks, or invalid text are ignored and counted in
  `spool_ignored`.

## User service description (prose only; nothing is installed)

- **Unix user:** run `desk_worker` as `desk-app`, a member of `desk-qmp` (to reach the QMP Unix socket)
  and `desk-lock` (to `lstat` the console lock file). It must never run as `root`, `desk-vm`, or `desk-console`,
  and has no shell or agent inside the guest.
- **Directories and modes:**
  - Data directory (`--data`): `desk-app:desk-app`, `0700`; `events.raw` and `events.raw.lock` `0600`.
  - Blobs directory (`--blobs`): `desk-app:desk-app`, `0700`; immutable SHA-256 files `0600` (driver mode).
  - Screenshots directory (`--shots`): `desk-app:desk-vm` or `desk-app:desk-app`, `0700`; temporary PNGs removed
    after storage in blobs and swept on start.
  - Media staging directory (`--media-dir`): `desk-app:desk-vm`, `0750`; holds only the current job's
    `image_1..image_4` files with mode `0640` and is emptied on run end, start, and before each claim.
  - Credentials file (`--credentials`): `desk-app:desk-app`, `0400` in a `0700` directory; holds only the club
    identity secret and verifier key (no site credentials).
  - QMP socket (`--socket`): `desk-vm:desk-qmp`, `0660`, Unix domain socket only; checked at start for not symlink,
    socket type, and no mode bits in `0007`.
  - Console lock file (`--lock`): `desk-console:desk-lock`, `0640`; probed with `lstat` only (never opened);
    checked at start for not symlink, regular file, and no mode bits in `0007`.
  - Net-counter directory: root-owned `/run/desk-net`, `0755`; file `refused`, `0644`, written atomically by
    `/usr/local/libexec/desk-net-counter` (mode `0755`, installed with the generated `desk-net-counter.service`
    and `desk-net-counter.timer` units) every `60` s. The desk user only reads it.
- **Network reachability:** `desk_worker` opens no listening port. Outbound network rules allow only HTTPS
  to the club endpoint (`--club-host`, port `443`) and, once built, the verifier endpoint. The guest's own
  internet access is separate: its one way out is the filter's Unix socket (`tools/desk/filter`).
