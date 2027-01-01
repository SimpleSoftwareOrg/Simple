# Posting desk: boundary, kiosk, and stop rules

*Design note for issue 341 · status: `systems/desk`, `apps/desk`, `lib/drv/guestmon`, `lib/io/qmp`, and `lib/sim/qmpsim` exist; see end for gaps*

A **post** is what will be said about one calendar event on one channel, approved by a person.
A **publication** is one attempt to put an approved post on one channel.
Channels with an official API use outside calls (`systems/outside`).
Sites without an API use a **desk**: a QEMU/KVM guest on a workstation, driven only from outside through QMP.

No agent, shell, remote debugging port, file-transfer daemon, or automation interface runs inside the guest.
The desk sends pointer and key input with `input-send-event` and reads the framebuffer with `screendump`.
The QMP client library lives in `lib/io/qmp` (with simulated peer `lib/sim/qmpsim`).

Which sites may be driven is the operator's decision, recorded outside this repository.
Site playbooks live outside this repository.
Only a playbook for a local test site lives in this repository.

## 1. Boundary table

The workstation uses separate Unix accounts: `desk-vm` (QEMU), `desk-app` (`apps/desk`), and `desk-console` (SSH login for the person).
`clubd` runs on a different host and has no workstation access.
All paths and names below are placeholders; real values live in the private deployment repository.

| Resource | Person | Desk (`apps/desk`) | `clubd` | Other agents/code | How the door is closed |
|---|---|---|---|---|---|
| Guest disk image | No | No | No | No | `desk-vm:desk-vm`, mode `0600`, in a `0700` dir |
| QMP monitor socket | No | Read/write | No | No | Unix socket, `desk-vm:desk-qmp`, mode `0660` |
| Console (VNC display) | SSH tunnel | Lock probe only | No | No | Unix socket, `desk-vm:desk-console`, mode `0660` |
| Console lock file | Holds lock | Read/probe only | No | No | `desk-console:desk-lock`, mode `0640`; non-blocking |
| Guest network | No edits | No edits | No | No | No network card on the host; one way out, the filter's Unix socket |
| Shared media folder | No | Write copy | No | No | `desk-app:desk-vm`, mode `0750`; read-only in guest |
| Evidence blobs | Via report | Append/read | Hashes only | No | `desk-app:desk-app`, dir `0700`, files `0400` |
| Raw event file | Via status | Append/read | No | No | `events.raw`, `desk-app:desk-app`, mode `0600` |
| Desk MCP credential | Rotates | Driver reads | Verifies | No | `desk-app:desk-app`, mode `0400`; never logged |

Only `desk-app` joins `desk-qmp`; only `desk-console` joins the console group.
The person never logs in as `desk-vm` or `desk-app` and never mounts the guest disk image.
The `desk-console` SSH account allows key login and forwarding only to the local VNC Unix socket; VNC binds no TCP port.
Evidence blobs are immutable files named by their SHA-256 content hash.
`desk-app` has no shell inside the guest, no root rights, and cannot change firewall rules.
The guest sees no host socket, no `events.raw`, no evidence store, and no desk MCP credential.

## 2. What the desk offers the rest of the machine

The desk offers one narrow contract:

| Direction | Shape |
|---|---|
| Input | Run named playbook `X` with approved post content `Y` |
| Output | Publication result and SHA-256 hashes of stored evidence frames |

Nothing else crosses this boundary.

- The desk accepts no arbitrary pointer move, key press, URL, script, or shell command.
- The desk accepts no ad-hoc screen capture request and serves no live framebuffer.
- The desk opens no listening control port for other programs on the workstation.
- The desk claims due **jobs** (with a **lease**) from `systems/posting` (`assist` subsystem, `desk_jobs` module) over
  the club's MCP endpoint and reports **results** and SHA-256 **evidence hashes** back.
- Fields are filled only from approved post content carried in `Y`.
- The desk never reads an inbox, direct messages, notifications, or a feed.
- A playbook name must match a local recorded file on the desk host; callers cannot supply steps.

## 3. The guest as a kiosk

The guest boots into a minimal session with one Chromium window and no window-manager menu or terminal launcher.
It has no SSH server, no `qemu-guest-agent`, no clipboard sharing, and no D-Bus keyring daemon.
A single browser profile holds site session cookies.
Chromium runs with `--password-store=basic` so no external password store is used.

| Area | Setting | Purpose |
|---|---|---|
| Browser and profile | One Chromium binary, one profile, fixed `1280x800` | Predictable geometry; no profile switching |
| Display resize | Disabled at QEMU and guest level | Coordinates and screen checks stay valid |
| Image files | Shared folder (virtio-fs or 9p), mounted read-only | Supplies approved media (fetched from public `https://` refs) |
| Automation | No CDP port, no WebDriver, no guest agent | Keeps control strictly outside over QMP |
| Guest OS tools | No terminal, no file manager, no keyring daemon | Shrinks what a page or stray key can reach |

Managed Chromium enterprise policies live in `/etc/chromium/policies/managed/` as a root-owned JSON file (mode `0644`).
The guest kiosk user cannot edit or override them.

| Chromium policy | Value | Effect |
|---|---|---|
| `DeveloperToolsAvailability` | `2` | Turns off Developer Tools in all contexts |
| `RemoteDebuggingAllowed` | `false` | Disallows remote debugging flags and CDP |
| `ExtensionInstallBlocklist` | `["*"]` | Blocks all browser extensions |
| `BlockExternalExtensions` | `true` | Blocks externally sideloaded extensions |
| `BrowserGuestModeEnabled` | `false` | Turns off Guest mode |
| `IncognitoModeAvailability` | `1` | Turns off Incognito mode |
| `BrowserAddPersonEnabled` | `false` | Keeps the guest to one browser profile |
| `BrowserSignin` | `0` | Turns off browser-level account sign-in |
| `SyncDisabled` | `true` | Turns off browser sync |
| `DownloadRestrictions` | `3` | Blocks all file downloads |
| `PrintingEnabled` | `false` | Turns off printing and print dialogs |
| `PasswordLeakDetectionEnabled` | `false` | Turns off password leak uploads |
| `PasswordManagerEnabled` | `false` | Avoids save prompts; cookies stay in profile |
| `DefaultNotificationsSetting` | `2` | Blocks notification prompts on screen |
| `MetricsReportingEnabled` | `false` | Turns off telemetry reporting |
| `SafeBrowsingExtendedReportingEnabled` | `false` | Turns off extended safe-browsing uploads |
| `URLBlocklist` | `["*"]` | Blocks all navigation by default |
| `URLAllowlist` | Generated host list | Allows only hosts in approved playbooks |

Example `URLAllowlist` entry (placeholder only): `["https://site-a.example", "https://media.site-a.example"]`.
If an operator allows a site that needs saved passwords instead of session cookies, that choice is reviewed outside this repository.

## 4. Guest network

The guest has no network card on the host. QEMU gives it a closed network of its own (`restrict=on`) with one address and one port,
and joins every connection to that port with the Unix socket of a filter, one per site. No such filter is in this repository.
The guest has no direct route to the host, the LAN, the club server, or any other proxy.

- **Allow list:** the filter passes on connections to the hosts of that site's list and refuses all others.
- **By name:** the filter compares the name in the request with the one in the TLS greeting. It never opens TLS, and the guest
  trusts no certificate of ours.
- **No DNS:** the guest has no name server. The filter looks names up.
- **Private ranges refused:** loopback, private, link-local and metadata addresses, also behind a listed name.
- **Egress identity:** traffic leaves from the operator's normal host address with no VPN or address rotation.
- **Same list twice:** Chrome's `URLAllowlist` is written from the filter's list when the guest starts.
- **Enforcement outside the guest:** a redirect or guest bug cannot reach an unlisted host, because the filter refuses it.

## 5. Stop rules

When any stop condition triggers, the desk halts immediately and leaves the guest screen exactly as it is.
It does not reload, click away, close the tab, or retry in place.
Every stop records a reason event and the SHA-256 hash of the current frame blob (unless the console lock forbids capture).

| What is seen | What the desk does | Who is told | When it may continue |
|---|---|---|---|
| Challenge (CAPTCHA, check, PoW) | Stops; screen untouched; saves frame hash | Person (stop report) | Person clears it and clears stop |
| Consent or terms prompt | Stops; screen untouched; saves frame hash | Person | Person handles it and clears stop |
| Sign-in, expired session, or MFA | Stops; screen untouched; saves frame hash | Person | Person signs in and clears stop |
| Unexpected screen or popup | Stops; screen untouched; saves frame hash | Person | Person inspects and clears stop |
| Site warning or rate limit | Stops; screen untouched; rests site | Person | Rest expires and person clears stop |
| Vision timeout or bad reply | Stops; sends no guessed input; saves hash | Person | Person clears stop (or pre-submit fix) |
| Console lock active | No input and no screen capture | Status view and club | Lock released and any stop cleared |
| Guest dead or QMP socket lost | Stops; marks unknown if at/after submit | Person | Guest healthy; outcome resolved |
| Network drop or blocked host | Stops; marks unknown if at/after submit | Person | Network back; outcome resolved |

The desk never answers a challenge, consent prompt, terms dialog, or sign-in form itself.
Text returned by a vision model or visible on screen never becomes keyboard input.

## 6. What cannot be hidden

The desk does not pretend to be a manual browser session at a normal workstation.
It uses no spoofed user agent, no altered headers, no fingerprint masking, no second account, no proxy, and no evasion of site checks.

| Visible signal | Why it cannot be hidden |
|---|---|
| Input timing and behaviour | Pointer paths, click spots, key cadence, and pauses reflect a playbook runner |
| Virtual hardware and environment | Pages may see virtual display traits, software rendering, fixed `1280x800`, or kiosk defaults |
| Account activity patterns | Posting frequency, times of day, session length, and fixed step order follow scheduled jobs |
| Network origin | Requests leave from the operator's single normal address without rotation |

Because these signals remain visible, using a desk on any site is an operator policy decision made outside this repository.

## 7. The desk as a Simple app

The desk is a separate Simple application, `apps/desk`, following `docs/architecture.md`.
It has its own sequencer, its own append-only raw event file (`events.raw`), its own frame blob store, and its own secrets store.
Every event is stored before a driver acts (`docs/architecture.md` section 9).
On replay, drivers do not run; stored result events are folded instead.

### Modules and drivers in outline

| Layer | Component | Responsibility |
|---|---|---|
| Driver (`lib/io/qmp`) | QMP client | `input-send-event` / `screendump` request in; result or blob event out |
| Driver | Console lock probe | Reads lock file non-blocking; emits locked/unlocked; fails closed |
| Driver | Clock | Wakes desk for polls, step pacing, deadlines, and site rest timers |
| Driver | Blob files | Stores immutable frames named by SHA-256; emits hash and length |
| Driver | HTTPS / MCP client | Calls club MCP endpoint; adds desk credential from secrets store |
| Driver | Vision client | Sends frame hash and closed question; returns yes/no or point |
| Driver | Secrets store | Holds desk MCP credential; never emits a secret as an event |
| Pure module | `console_lock` | Selector for lockout; refuses input and capture while locked |
| Pure module | `input` | Maps step intents to bounded QMP events from approved content only |
| Pure module | `screen` | Tracks frame size, last hash, and expected-frame transitions |
| Pure module | `run` | Tracks claimed `job_id`, `lease_seq`, step cursor, deadlines, site rests, `unknown` outcome |
| Pure module | `verify` | Formats closed questions and checks replies; drops all free text |
| Pure module | `evidence` | Ties frame SHA-256 hashes to steps, stops, and result reports |
| Pure module | MCP client codec | Frames job pulls and result/stop reports for the club MCP endpoint |

Vision calls are strictly closed questions:
- "Is this the expected screen: yes or no."
- "Where is the control named `X`: a point inside the fixed framebuffer."

Free text from a vision model or from the screen is rejected by `verify` and never reaches `input`.
Drivers follow `docs/architecture.md` section 12.1: one request event in, I/O, one result event out; no decisions and no parsing beyond framing.

### How it reaches the club

The desk acts as an HTTP/1.1 client of the club's MCP endpoint (`POST /mcp`, dual-era framing per `docs/mcp-clients.md`).
Unlike the public read-only connector in `docs/mcp-clients.md`, the desk authenticates with its own identity.
The credential is added at the edge by the HTTPS driver and stripped at the club's edge before any event is stored (`docs/architecture.md` section 9.6).

Its identity grants only `desk_jobs` actions (`systems/posting`, subsystem `assist`, max 64 open jobs per
[records.md](records.md) §7); `editorial.publications` owns the resulting Publication states:
- **Claim** the next due desk **job** (receives `job_id`, `pub_id`, `playbook_hash`, approved post content, `lease_seq`,
  site rest state).
- Report job **result** with SHA-256 **evidence hashes** (immutable frame digests; bytes stay in `apps/desk`):
  `live` (confirmed by read-back; `pub_live`, `actor = 3`), `failed` (absent or pre-submit failure; `pub_failed`,
  `actor = 3`), `unknown` (at/after submit, ambiguous, or fault; `pub_unknown`), or `stopped` (with reason; `desk_jobs`
  emits `pub_waits_person` or `pub_failed`, never the worker directly).

It cannot approve posts, read messages, edit calendar or people records, or call unrelated tools.

### Why `clubd` never links `lib/io/qmp` or drives a guest

- **Blast radius:** `clubd` faces remote MCP clients on the public internet; hypervisor control would widen the impact of any bug in `clubd`.
- **Trust separation:** `clubd` holds the authoritative venue record; VM control stays behind its own identity and narrow job contract.
- **Fault isolation:** a hung guest, stalled QMP socket, or full blob disk must never block `clubd`'s sequencer or fill its raw event file.
- **Placement:** KVM guests and VNC consoles live on the operator's workstation, not on the club server VM.
- **Release safety:** `clubd`'s reproducible build and rollback checks (`docs/architecture.md` section 6.4) stay untouched by desk or QEMU changes.

## 8. The person's part

A person handles three tasks that automation must never do:

1. **First sign-in:** Open an SSH tunnel to the VNC Unix socket and connect at the console.
   Sign in to each approved site once inside the single browser profile, confirm the ready screen, and close the session.
2. **Clearing a stop:** Connect to the console and inspect the screen exactly as the desk left it.
   Resolve the challenge, consent, sign-in, warning, or unexpected layout manually.
   Return the site to a known state (or verify whether the post went live), record stop-cleared, and disconnect.
3. **Verifying lockout at the console:** Before acting, confirm the desk is locked out.

How the person sees that the desk is locked out:
- The SSH console wrapper acquires the exclusive lock before opening VNC and prints `DESK LOCKED` with the lock timestamp.
- If the lock cannot be acquired, the console wrapper refuses to proceed and prints why.
- The desk's local status command prints `console_locked=true`, lock start time, and zero input or capture events since then.
- The probe fails closed: if the lock file is missing, unreadable, or ambiguous, `console_lock` blocks all input and screendump calls.

The desk resumes only when both conditions hold: the console lock is released and any active stop is explicitly cleared by a person.

## 9. Failure and recovery

Every effect request is synced to `events.raw` before the QMP driver runs (`docs/architecture.md` sections 9 and 10).
A web form cannot be trusted to deduplicate by our sequence number, so a submit uses `outcome_class` `desk` (code `4`,
[channels.md](channels.md) §3) and can have an **unknown outcome**. If a **lease** expires before a result arrives,
`desk_jobs` emits `pub_unknown` (`reason = 5`, worker lease expired).

| Failure | State at failure | Recovery rule |
|---|---|---|
| Guest dies (QMP drop/timeout) | Before submit | Emit fault, report `stopped`; retry only after guest recovers cleanly |
| Guest dies (QMP drop/timeout) | At or after submit | Report `unknown` (`pub_unknown`); do not restart and re-submit; read back first |
| Desk dies mid-run | Submit without result | Replay folds `events.raw` with no drivers; mark `unknown`, read back |
| Desk dies mid-run | Before submit | No submit logged; stop and resume from step 0 on clean start |
| Submit outcome unknown | Confirmation lost | **Never submit twice.** Read back via playbook or person first |
| Read-back sees post live | Verified present | Report `live` (`pub_live`, `actor = 3`) with read-back evidence hash; close job |
| Read-back sees post absent | Verified absent | Report `failed` (`pub_failed`, `actor = 3`); only then allow retry (or ask person) |
| Read-back cannot tell | Still ambiguous | Report `unknown` (`pub_unknown`); remain stopped and ask a person; never guess |
| Club MCP link lost | Result in `events.raw` | Pause new work for job; resend idempotent report when link returns |
| Blob disk full | Capture fails | Stop before next input step; never act without evidence |

## 10. Open questions

1. **Console lock enforcement.**
   Options: (a) advisory `flock` via SSH wrapper; (b) QMP socket proxy that drops calls during VNC; (c) stop VNC daemon when locked out.
   Recommendation: **(a) plus (b)** — clear status for the person and a tiny host gate guaranteeing zero QMP traffic during a console session.
2. **Vision model placement.**
   Options: (a) local model on workstation; (b) remote HTTPS API; (c) template/pixel match first, model only as fallback.
   Recommendation: **(c) with (a) preferred** — template match avoids sending frames off-host; use a local model when a site needs flexible checks.
3. **Approved image folder lifecycle.**
   Options: (a) single read-only virtio-fs/9p folder staged per job; (b) content-addressed read-only folder; (c) small read-only disk image attached per job.
   Recommendation: **(a)** — smallest surface; stage only the current job's approved media and clear it after the run.
4. **Site rest duration after a warning.**
   Options: (a) fixed cooldown (for example 24 hours); (b) growing backoff on repeats; (c) indefinite until a person lifts it.
   Recommendation: **(b) with person clear** — rest 24 hours, double on repeat within 7 days, and always require a person to clear the stop.
5. **Desk MCP authentication.**
   Options: (a) signed token via existing issuer path (`RS256`); (b) mutual TLS; (c) static bearer key in secrets store.
   Recommendation: **(a)** — reuses `lib/io/rs256` and the existing `signin.check` edge flow with a dedicated desk identity and narrow scope.
6. **Guest disk lifecycle across runs.**
   Options: (a) persistent single disk image; (b) copy-on-write OS overlay with a separate persistent browser profile partition.
   Recommendation: **(b)** — OS drift resets on reboot while site session cookies stay inside the single profile.
7. **Who runs read-back on unknown outcome.**
   Options: (a) automated playbook read-back step; (b) always a person at the console.
   Recommendation: **(a) where a safe read-back view exists, else (b)** — check only the published post view or profile, never a feed or inbox.

## Evidence retention

Each playbook step assigns one of two retention classes to the frames it captures: `short` or `keep`.
Steps marked as showing a sign-in screen or personal data default to `short`; all other steps default to `keep`.
An explicit `work.step_classes_set` event sets the class of every step for a given playbook hash.

| Class | Default span | Allowed bounds |
|---|---|---|
| `short` | 24 hours (86,400 s) | 1 hour to 30 days (3,600 s to 2,592,000 s) |
| `keep` | 90 days (7,776,000 s) | 7 days to 730 days (604,800 s to 63,072,000 s) |

On each tick, `systems/desk/work/evidence` compares every unremoved frame against its class span using the event timestamp.
Expired frames emit `work.frame_removed` with the run id, step index, frame hash, class, and removal time; at most 64 are emitted per tick.
A blob driver deletes the frame bytes only once no unremoved frame record still shares that hash.

After removal, the index keeps the frame's step index, capture time, retention class, SHA-256 hash, and removal timestamp.
A later fetch by hash can therefore distinguish a removed frame from a hash that never existed.
The events in `events.raw` are the input log: each run record stores its first and last sequence numbers instead of copying input bytes.
Replaying the event log after a sweep rebuilds the same index and reports removed frames as removed, never as an error.

## Built so far and open gaps


- §1: `systems/desk` (`guest`, `work`, `system`), `apps/desk` (`app`, `ctl`, `ctl_cfg`, `root`/`desk_worker`),
  `lib/drv/guestmon`, `lib/drv/consolelock`, `lib/io/qmp`, and `lib/sim/qmpsim` are built; no production verifier
  codec/service, guest VM start/stop lifecycle, or club-side image answer is built (`apps/desk`).
- §7: `desk_jobs` sets `pub_live.confirmed = 1` on a worker `live` report with at least one evidence hash (0 without) and uses `EDITORIAL_UNKNOWN_LOST` (2)
  for `unknown` (`systems/posting/assist/desk_jobs`).
- §9: `work.site_rest` doubles the warning rest on a repeat warning within 7 days up to the 30-day cap and applies
  `warning_rest_s` (default 86,400 s, bounds 3,600..2,592,000 s) otherwise (`systems/desk/work/site_rest`).
- §9: `work.site_rest` keys sites by the 16-bit `site_id` encoded little-endian in bytes `0..1` of `site_key`
  (`systems/desk/work/site_rest`).
- §5/§8: the club's open desk-stop alert is one record per `(site_id, reason)` (site mapped by `assist.desk_site_set`,
  defaulting to the channel), shown by `where` and per site in `waiting_all`, and closed by the approver posting
  action `clear` (`editorial.desk_cleared`), in addition to the desk's own clear spool (`posting_alerts`,
  `posting_ask`, `posting_view`).
