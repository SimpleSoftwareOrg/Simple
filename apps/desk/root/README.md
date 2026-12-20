# desk root and `desk_worker`

`apps/desk/root` parses and validates host settings, opens the production POSIX world (or a simulated world
in tests), replays `events.raw` before running any driver, and runs `desk_app_turn`.

## Command

```text
desk_worker serve --data DIR --blobs DIR --shots DIR --credentials PATH \
  --socket PATH --lock PATH --lock-uid UID --club-host HOST \
  [--club-path PATH] [--club-secret NAME] [--verifier-secret NAME] \
  [--width N] [--height N] [--verifier-timeout SEC] [--qmp-timeout MS]
```

Exit codes: `0` clean signal stop, `1` config/credentials/host/driver failure, `2` bad CLI usage.
All settings are validated before any directory or file is opened.

## User service description (prose only; nothing is installed)

- **Unix user:** run `desk_worker` as `desk-app`, a member of `desk-qmp` (to reach the QMP Unix socket)
  and `desk-lock` (to `lstat` the console lock file). It must never run as `root`, `desk-vm`, or `desk-console`,
  and has no shell or agent inside the guest.
- **Directories and modes:**
  - Data directory (`--data`): `desk-app:desk-app`, `0700`; `events.raw` and `events.raw.lock` `0600`.
  - Blobs directory (`--blobs`): `desk-app:desk-app`, `0700`; immutable SHA-256 files `0600` (driver mode).
  - Screenshots directory (`--shots`): `desk-app:desk-vm` or `desk-app:desk-app`, `0700`; temporary PNGs removed
    after storage in blobs and swept on start.
  - Credentials file (`--credentials`): `desk-app:desk-app`, `0400` in a `0700` directory; holds only the club
    identity secret and verifier key (no site credentials).
  - QMP socket (`--socket`): `desk-vm:desk-qmp`, `0660`, Unix domain socket only.
  - Console lock file (`--lock`): `desk-console:desk-lock`, `0640`; probed with `lstat` only (never opened).
- **Network reachability:** `desk_worker` opens no listening port. Outbound network rules allow only HTTPS
  to the club endpoint (`--club-host`, port `443`) and, once built, the verifier endpoint. The guest's own
  internet access is separate and controlled by the host firewall on the guest tap interface.
