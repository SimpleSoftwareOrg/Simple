# Guest image, encrypted disk, snapshots and clean stop for the desk

*Owner note for issue #343. This note does not choose; it lays out the choice for one reading.*

## 1. What exists today

- `apps/desk/README.md`, `apps/desk/root/README.md`: `desk_worker guest-args` prints the list; modes and sockets are listed; start/stop is not built.
- `systems/desk/guest/guest_launch/README.md`: fixed `1280x800`, local sockets, read-only system disk and shares, encrypted profile disk, one way out.
- The scripts that built the image, started and stopped the guest and ran its filter (`tools/desk`) went on 1 January 2027. Nothing here starts a guest.
- `lib/io/posix_proc/README.md`: starts one direct child from a fixed argument list and environment with no shell; non-blocking read, exit poll, kill step.
- `lib/drv/guestmon/README.md`: monitor driver over `lib/io/qmp`; `guestmon.down` on any failure, `guestmon.vm_event` on `STOP`, `SHUTDOWN`, `RESET`.
- `tools/deskimage/README.md`: C tool generating guest network rules and counter from playbooks; installed paths and modes in `apps/desk/root/README.md`.

## 2. Decisions

### a. Image recipe

**Options.**
1. A C command under `tools/` writes a reproducible recipe for a standard image builder.
2. Operator steps in a document with pinned image digests.
3. A prebuilt image checked by digest only.

**What Simple must build.**
1. Option (1): extend `tools/deskimage` with a recipe renderer (`src/deskimage_recipe.c`) reading pinned inputs via `lib/io/posix_fs`, checking
  `lib/fmt/sha256`, writing the kiosk recipe.
2. Option (1): the renderer writes sorted text with `1280x800`, the policy file and read-only share; bad order, digest or capacity exits `2`
  (`tools/deskimage/README.md`).
3. Option (2): add `apps/desk/ctl_cfg` image digest and size keys and check them in `apps/desk/root` before `guest-args`;
  `systems/desk/guest/guest_launch` stays the builder.
4. Option (3): build the same digest and size check only; no recipe renderer and no builder steps in Simple.

**What the operator does by hand.**
1. Run the command, feed the builder with no network, install image and pinned digest as `desk-vm:desk-vm` mode `0600` in `0700`, sign in at the console.
2. Follow the document, compute and record the digest, install image and modes as in (1), sign in.
3. Obtain the prebuilt image, verify its pinned digest, install image and modes as in (1), sign in.

**What it needs on the host.**
1. The image builder, pinned inputs and cache, disk for the build, and a boot check at `1280x800`.
2. The same builder inputs plus a person's time for every step and rebuild.
3. Only storage and a digest check tool; trust in the image producer.

**Failure modes.**
1. Builder or cache drift changes the digest; a missing pin exits `2`; a bad recipe ships undeclared software or a writable policy; rebuild loses sign-in.
2. A missed step is found only by digest; mirrors move; the document drifts; a rebuild loses sign-in if the profile is inside.
3. No rebuild without producer; hidden changes stay; a digest typo blocks start; a new image loses sign-in if the profile is inside.

**How a test proves it.**
1. `deskimage_recipe_test` fixes exact bytes, refuses bad order, digest and capacity, two runs match; `deskimage_recipe_fuzz` fuzzes input bytes.
2. `desk_ctl_settings_guest_test` pins keys; `desk_root_image_digest_test` accepts a match and refuses a digest, size, symlink or mode fault.
3. The same digest-check tests as (2); no test proves the producer's build.

### b. Encrypted disk

**Options.**
1. An encrypted image file opened by the host before start.
2. An encrypted host volume holding the image.
3. The image's own encryption by the virtual machine.

**What Simple must build.**
1. Option (1): a host adapter in `apps/desk/root` using `lib/io/posix_proc` runs one fixed unlock helper, takes the key name from
  `lib/drv/secrets` and checks the opened device.
2. Option (1): `apps/desk/ctl_cfg` adds key name and unlock bound; `systems/desk/guest/guest_launch` keeps the opened path as `guest_image_path`;
  a stop closes and unmaps; no key in events.
3. Option (2): `apps/desk/ctl_cfg` adds the mount path; `apps/desk/root` checks the image lies under that mount and has owner `desk-vm`, mode `0600`;
  `guest_launch` unchanged.
4. Option (3): extend `lib/fmt/qmp`, `lib/io/qmp` and `lib/drv/guestmon` if the emulator offers a key command, or add `lib/drv/guestkey`; the key
  comes only from `lib/drv/secrets`, never `guest.input`.

**What the operator does by hand.**
1. Create the encrypted file once and store its key in the desk secrets store; unlock before start if the adapter is absent; confirm the lock after stop.
2. Create and format the encrypted volume once, unlock and mount before start, lock after stop; keep the recovery key offline.
3. Encrypt the image inside the guest once, enroll the boot key, and recover with the offline key if boot fails.

**What it needs on the host.**
1. Host encryption support, one fixed helper binary, a key store, and a privileged unlock step because `desk-app` has no root rights
  (`docs/posting/desk.md` section 1).
2. An encrypted volume, its key, mount support, and an operator to unlock and mount it.
3. Emulator key delivery or a guest boot prompt, guest encryption tools in the image, and the offline key; no host encryption layer.

**Failure modes.**
1. Wrong or missing key blocks start; helper or device failure leaves no drive; a crash leaves an unlocked file mounted; a lost key loses the image and sign-in.
2. A forgotten unlock or mount blocks start; a changed path puts the image outside the volume; wrong owner or mode; an unlocked volume exposes all files; a
  lost key loses sign-in.
3. Boot key delivery fails or the guest hangs at a prompt; no guest shell or agent; the image is readable while running; a lost key loses the image and sign-in.

**How a test proves it.**
1. `desk_root_unlock_test` over a scripted `posix_proc` seam and secret store proves exact helper arguments, no shell, missing or bad key refusal, and no
  key in events, status or logs.
2. `desk_root_volume_test` over `lib/sim/simfs` accepts an image under the mount and refuses an outside path, symlink, wrong owner or mode;
  `desk_root_settings_guest_fuzz` covers new settings.
3. A `lib/drv/guestmon` test over `lib/sim/qmpsim` proves the key command is sent once only when configured and no key enters an event; `guestkey` tests
  cover failed delivery.

### c. Snapshots while stopped

**Options.**
1. Internal snapshots in the image file.
2. An overlay file per snapshot on a read-only base.
3. A plain file copy.

**What Simple must build.**
1. Option (1): `apps/desk/ctl` adds create, apply and delete commands running one fixed image helper via `lib/io/posix_proc` with no shell;
  `apps/desk/ctl_cfg` validates labels and counts.
2. All options: `apps/desk/root` refuses snapshot and restore while the monitor is up or the guest process exists.
3. Option (2): `apps/desk/ctl` adds overlay create, select and remove via `lib/io/posix_fs` and a fixed helper; `apps/desk/root` checks base digest,
  base mode `0400` and overlay `0600`.
4. Option (3): `apps/desk/ctl` adds one copy command using `lib/io/posix_fs`, static chunks, a temporary name and rename; `apps/desk/ctl_cfg` checks
  label, directory and free space.

**What the operator does by hand.**
1. Stop the desk, run the snapshot command with a label, keep the entire image file; restore by stopping, applying the label and starting; never snapshot a
  running guest.
2. Stop the desk, keep one overlay copy per snapshot, leave the base read-only; restore by selecting an older overlay and starting; remove old overlays by hand.
3. Stop the desk, run the copy command to a directory with free space; restore by replacing the live image with a copy while stopped and checking digest
  and modes.

**What it needs on the host.**
1. An image format and helper with internal snapshots, free space for changed blocks, a writable image file, and one file to back up.
2. Overlay support, a read-only base file, an overlay directory with free space for changed blocks, and the helper; restore switches one path.
3. Free disk equal to image size per snapshot, one file system for atomic rename, and copy time; no image format support.

**Failure modes.**
1. One corrupt image affects every snapshot; a crash during create or apply leaves partial state; a reused label overwrites; an older snapshot loses
  cookies since it; missing helper blocks snapshots.
2. A wrong backing base breaks overlays; deleting the base destroys snapshots; an overlay chain grows; a writable base breaks the rule; orphan overlays
  fill disk; an older overlay loses cookies.
3. Copy of a running guest is inconsistent, so the stopped check is required; full disk or crash leaves a partial file, removed by temp name; copy is slow;
  an older copy loses cookies.

**How a test proves it.**
1. `desk_ctl_snapshot_test` over a scripted `posix_proc` seam proves refusal while the monitor is up, exact helper arguments, label bounds, failure status
  and recovery; `desk_ctl_snapshot_fuzz` covers labels and arguments.
2. `desk_ctl_overlay_test` over `lib/sim/simfs` refuses a writable base, keeps the old overlay intact at every write point, refuses a missing base and pins
  modes.
3. `desk_ctl_copy_test` over `lib/sim/simfs` proves a byte-identical copy and mode, low-space or partial-write failure leaves no target, and restore is atomic.

### d. Clean stop and crash

**Options.**
1. The worker sends the monitor power-down request, waits a bounded time for `SHUTDOWN` or process exit, then kills the process group.
2. The future process driver (`lib/drv/proc`, #287) owns that ladder; the desk requests stop and reads reports.
3. The operator stops by hand at the console or host service; the desk only observes.

**What Simple must build.**
1. Options (1) and (2): add a power-down command to `lib/fmt/qmp` and `lib/io/qmp` (today `lib/io/qmp/README.md` lists capabilities, pointer,
  button, key and screendump only) and a stop request in `apps/desk/root`.
2. Option (1): `apps/desk/root` sends the request, waits on the monotonic clock for `SHUTDOWN` or child exit up to the bound set in
  `apps/desk/ctl_cfg`, then calls `pproc_kill_step`; `desk_root_stop_test` covers it.
3. Option (2): add a request and result kind to `lib/drv/guestmon` if the stop goes over it, and pass the start description to `lib/drv/proc` with no
  duplicate ladder in `apps/desk/root`; option (3) adds no stop code.
4. All options: the process driver report gives exit status or death signal, whether stop was requested, whether the bound forced a kill, and
  unknown when it cannot tell; never a clean stop for a forced kill or lost monitor.

All options leave existing events in place: `guestmon.down` reports monitor loss and `guestmon.vm_event` reports `STOP`, `SHUTDOWN`, `RESET`
  (`lib/drv/guestmon/README.md`); `work.run` maps any valid VM event to `WORK_STOP_VM_GONE` and monitor loss to `WORK_STOP_MONITOR_DOWN`
  (`systems/desk/work/run/src/run_life.c`).

**What the operator does by hand.**
1. Set the wait bound in seconds, verify once that power-down flushes the browser profile, and inspect the guest after any forced kill.
2. As in (1), and wait for #287, #290 and #291 before enabling the driver-owned stop path.
3. At the console, request guest shutdown and wait for process exit; if it hangs, kill it and accept possible profile loss or damage.

**What it needs on the host.**
1. A monitor offering power-down, a guest shutdown hook that flushes the browser profile, a monotonic clock, permission to signal the child group, and disk
  space for the flush within the bound.
2. The same as (1), with the process driver and runs module present.
3. A person at the console and the same guest shutdown hook.

**Failure modes.**
1. A hung guest hits the bound and is killed, losing unflushed profile changes and risking image damage; monitor loss before ack emits `guestmon.down`;
  `STOP`, `SHUTDOWN` or `RESET` emits `guestmon.vm_event`.
2. A requested stop followed by socket close looks like `guestmon.down` unless marked; a crash during stop cannot give a clean report; double stop or a
  race with a run leaves an unknown state.
3. The person stops late or at the wrong moment; forced kill has the same profile loss and damage risk.

**How a test proves it.**
1. `lib/fmt/qmp/tests/qmp_cmd_test.c` pins exact power-down bytes; `lib/drv/guestmon/tests/guestmon_session_test.c` with `lib/sim/qmpsim` proves
  `SHUTDOWN`, `STOP`, `RESET` emit `guestmon.vm_event`.
2. The same session test proves loss emits `guestmon.down`; `desk_root_stop_test` with a scripted clock and process seam proves no kill before the bound,
  kill after it, and requested stop differs from crash.
3. Tests for option (2) wait on #287, #290 and #291; option (3) has no automatic test, only a manual checklist.

## 3. Comparison

| Option | Code to build | Hand steps | Restore time | Risk of a lost sign-in |
|---|---|---|---|---|
| a1 recipe command | renderer, digest and size check | run builder, install image | full rebuild | high if profile in image else none |
| a2 document steps | digest and size check, document | manual build, install image | slow manual build | high if profile in image else none |
| a3 prebuilt digest | digest and size check only | obtain copy, install image | copy of image | low if profile kept separate |
| b1 encrypted file | unlock adapter, secret key, helper | create file, unlock, keep key | unlock and start | low with key, total loss without |
| b2 encrypted volume | mount path and mode check | create volume, unlock, mount | unlock, mount and start | low with key, total loss without |
| b3 guest encryption | boot key path, monitor or adapter | encrypt image, enroll key | unlock at boot | low with key, total loss without |
| c1 internal snapshot | helper adapter and stopped check | stop, snapshot, keep file | apply snapshot, seconds | medium: loses cookies since snapshot |
| c2 overlay snapshot | overlay file commands, base check | stop, keep overlay copies | select overlay, seconds | low if profile overlay is separate |
| c3 file copy | copy command and stopped check | stop, copy file, free disk | full copy, slow | medium: loses cookies since copy |
| d1 worker ladder | power-down encoder, bound, report | set bound, verify once | restart after stop | low on clean flush, high on forced kill |
| d2 driver ladder | waits on #287, #290, #291 | as d1 plus wait for work | restart after stop | low on clean flush, high on forced kill |
| d3 manual stop | none beyond existing events | stop at console | manual stop, then start | medium: operator timing decides |

## 4. Work waiting on another session

The start description and the stop path in d option 2 wait on `docs/process-driver.md` work; no detail is repeated here.

- #287 `lib/drv/proc` (process driver).
- #290 factory's own pure run module.
- #291 restart cleanup.

## 5. Questions for the owner

1. Which image recipe option: 1, 2, or 3?
2. Which encrypted disk option: 1, 2, or 3?
3. Which snapshot option: 1, 2, or 3?
4. Which clean stop option: 1, 2, or 3?
5. Keep the browser profile outside the OS image: yes or no?
6. Include the browser profile in snapshots: yes or no?
7. Clean stop wait bound in seconds: number?
8. Encrypted disk key source: operator, secret, or guest?
9. Require image digest and byte size at every start: yes or no?
10. Snapshot copies to keep: number?
11. Rebuild the image when the approved site list changes: yes or no?
12. Enable clean stop from the first desk start: yes or no?
