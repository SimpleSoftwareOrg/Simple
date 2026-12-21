# Verifier options for the desk

*Owner note for issue #351. This note does not choose a service; it lays out the choice for one reading.*
*The tree already has blob body parts with a `base64` encoding (`lib/drv/https/README.md`, `lib/mod/outcall/README.md`).*

## 1. What the verifier must do

- Closed questions only (`docs/posting/playbooks.md` §5): `session_alive`, `no_blocker`, `screen_matches`, `preview_matches`, `submit_ready`,
  `locate_control`, `readback_outcome`, `choose_next_step`.
- One frame per question: `work.verify_asked` carries `frame_hash`, `run_id`, `step_index`, `question_code` (48 B,
  `systems/desk/work/catalog/work_catalog.h`); §5 adds `region` and bounded `target`.
- Answer sets: `yes`/`no` on the five yes/no ids; `point(x,y)` for `locate_control`; `present`/`absent`/`ambiguous` for `readback_outcome`; one listed step
  id only (`docs/posting/playbooks.md` §5).
- Timeout: unanswered step, preview, and read-back questions stop after `work.verify_timeout_set`, configured from `verifier_timeout_s` (default 5 s, 1..60)
  (`apps/desk/README.md`; `docs/posting/operate.md`).
- No answer or refusal stops with `WORK_STOP_VERIFIER_UNAVAILABLE` (6), leaves the screen untouched, and saves the frame hash (`docs/posting/desk.md` §5;
  `systems/desk/work/run/README.md`).

## 2. Options

### a. A hosted provider through the HTTPS driver

- **What it is.** A hosted vision service reached through `lib/drv/https` by an `outcall` call (`lib/drv/https/README.md`; `lib/mod/outcall/README.md`). Two
  shapes: a computer-use style tool interface (one screenshot-bearing tool call; issue #351 says it carries screenshot checks for injected instructions and
  the desk uses it for perception only), or a plain image-plus-question call. Both send one frame and one closed question and accept only a closed answer
  (`docs/posting/playbooks.md` §5).
- **What Simple must build.** A verifier client with a codec slot: the request codec turns `work.verify_asked` and `work.preview_asked` into `outcall.want`
  and `outcall.request_blobs`, and the answer into `work.verify_replied` and `work.verify_usage` (`systems/desk/README.md`;
  `systems/desk/work/catalog/work_catalog.h`; `apps/desk/README.md` says the client is not built). Put the PNG frame in an `outcall.request_blobs` part with
  encoding `2` (`base64`): at most 4 parts, shared `CRED_BODY_MAX` 16,384 B template budget, encoded body at most 1,048,576 B (`lib/drv/https/README.md`;
  `lib/mod/outcall/catalog/outcall_catalog.h`). An inline `outcall.request` body template is at most 16,384 B and the event tail at most 65,440 B
  (`lib/fmt/cred/cred.h`; `lib/mod/outcall/catalog/outcall_catalog.h`); frames are PNG up to 1,048,576 B (`lib/drv/guestmon/README.md`). Base64 turns 3
  frame bytes into 4 body bytes, so the largest raw frame is floor((1,048,576 - template bytes) * 3 / 4), at most 786,432 B; a 1,048,576 B frame encodes to
  1,398,104 B and is refused `HTTPS_BAD_BLOB` (10) with `exchanged` 0 before sending (`lib/drv/https/README.md`; `lib/drv/https/https.h`). A tool interface
  needs its exact fields and headers; `outcall.request` has no custom header slot (seam 8, `apps/desk/README.md`) and `lib/io/httpsx` sends a fixed header
  set (`lib/io/httpsx/README.md`). Add verifier settings (host, path, timeout, frame cap) and a host line for its secret; `apps/desk` today has
  `club_config` only (`apps/desk/root/README.md`; `docs/posting/operate.md`). Set `verify_timeout` for provider latency: the default 5 s is short, the
  `outcall` budget cap is 15,000 ms, and a go leaves only on a clock tick (`lib/drv/https/README.md`; `lib/mod/outcall/README.md`).
- **What leaves the workstation.** The PNG frame bytes (whole frame unless the client crops), the closed question id, and bounded target metadata such as a
  label or field hashes go to the provider (`docs/posting/playbooks.md` §5). The API key goes in the authorization header filled by the HTTPS driver
  (`lib/drv/https/README.md`). The frame can show personal data or session contents; desk retention covers stored evidence frames, not provider copies
  (`docs/posting/desk.md` §Evidence retention; `systems/desk/work/evidence/README.md`). Free text from the answer is rejected and never stored
  (`docs/posting/playbooks.md` §5). No site credential exists in the desk (`apps/desk/README.md`).
- **Secrets.** `DESK_VERIFIER_KEY` is one of exactly two distinct names in the desk credentials file; `DESK_CLUB_TOKEN` is the other (`apps/desk/README.md`;
  `docs/posting/operate.md`). A `<NAME>_HOSTS` line binds it to the verifier host, and a secret without a host line is never sent
  (`lib/drv/secrets/README.md`). The driver fills templates only for the request host, refuses other hosts, and refuses an answer that echoes a held secret
  (`lib/drv/https/README.md`).
- **Cost and latency per question.** Let `F` be frame PNG bytes, `W=1280`, `H=800` (`docs/posting/desk.md`), `P` prompt tokens, `I` image tokens, `O` output
  tokens, and `R_in`/`R_out` the provider rates per million tokens. Mark all numbers as estimates: typical `F` is 100,000–400,000 B; `I` is about
  (W*H)/750 = 1,366 tokens, or about 1,334 by a 28-pixel patch estimate; `P` is 50–200; `O` is 1–20. Then `T_in = I(F, W, H) + P + S` and `T_out = O +
  U`, where `S` and `U` are provider tool-interface overhead estimates (0–500). Cost per question is `(T_in * R_in + T_out * R_out) / 1,000,000`; a run of
  `N` questions costs `N` times that. Upload bytes are `ceil(F / 3) * 4`. Latency per question is about 1–4 s typical with a tail over 5 s: `L = L_connect
  + F_encoded / B_up + L_queue + L_infer + T_out / r_out`, with `B_up` and `L_infer` estimates. `work.verify_usage` carries `tokens_in` and `tokens_out`,
  and `evidence` folds them per exchange and per run; no rate or cost-per-run selector is stored in the tree (`systems/desk/work/catalog/work_catalog.h`;
  `systems/desk/work/evidence/src/evidence_fold.c`; `systems/desk/work/evidence/evidence.h`).
- **Failure modes.** No network, TLS failure, timeout, refusal status, quota, rate limit, provider change, or malformed answer stops the run with
  `WORK_STOP_VERIFIER_UNAVAILABLE` (6) today (`apps/desk/README.md`; `systems/desk/work/run/README.md`); a distinct `STOP_MODEL_BAD_REPLY` is planned
  (`docs/posting/playbooks.md` §6). Frames over the base64 or template cap are refused before send with `HTTPS_BAD_BLOB` (10), `exchanged` 0
  (`lib/drv/https/README.md`). Screen text is untrusted; the answer parser accepts only the closed answer (`docs/posting/playbooks.md` §5); tool-interface
  screenshot checks help against injected instructions (issue #351) but are not a guarantee. The default 5 s timeout is shorter than many latency estimates
  (`apps/desk/README.md`).
- **What it means for `docs/posting/desk.md` "what cannot be hidden".** The signals in §6 stay visible: input timing and behaviour, virtual hardware and
  environment, account activity patterns, network origin. Hosted calls add an outside observer of frames, timing, and the operator's normal address; they
  change nothing inside the guest and hide none of the §6 signals. Tool-interface checks do not change the desk's stop rules (`docs/posting/desk.md` §5).

### b. A local model on the workstation over loopback

- **What it is.** A vision model on the workstation reached over loopback by the same `lib/drv/https` and `outcall` path (`lib/drv/https/README.md`;
  `lib/mod/outcall/README.md`). Frames stay on the workstation; model software and weights run on the workstation.
- **What Simple must build.** The same verifier client and codec slot as hosted, with a codec for the local model's HTTP answer (`apps/desk/README.md` lists
  the verifier client as not built). `lib/io/httpsx` always opens TLS on port 443 and accepts a DNS name or IPv4 literal (`lib/io/httpsx/README.md`), so
  either the model serves TLS on loopback port 443 with a certificate trusted by the configured `ca_pem` (`lib/io/httpsx/README.md`), or Simple adds a
  loopback port or transport option (planned). Add settings for local host, path, timeout, and frame cap; the `outcall` budget cap is 15,000 ms
  (`lib/drv/https/README.md`). Optionally supervise the model process; `apps/desk` has no model process lifecycle today (`apps/desk/README.md`). The frame
  body uses the same blob-part `base64` path, limits, and refusal as hosted (`lib/drv/https/README.md`; `lib/mod/outcall/README.md`).
- **What leaves the workstation.** No frame or question leaves the workstation for the verifier; loopback traffic stays local (`lib/io/httpsx/README.md`;
  `docs/architecture.md` §9.6). The guest's site traffic still leaves from the operator's normal address as today (`docs/posting/desk.md` §4, §6). Local
  model logs or caches, if any, are workstation data outside the evidence retention rules (`systems/desk/work/evidence/README.md`).
- **Secrets.** No provider key leaves; a local token is optional. `apps/desk` today requires exactly two distinct secret names including `DESK_VERIFIER_KEY`
  (`apps/desk/README.md`), so either hold a local-only token or change that check (planned). If a local token is used, a host line binds it to the loopback
  host and it never enters events (`lib/drv/secrets/README.md`; `docs/architecture.md` §9.6).
- **Cost and latency per question.** No service fee; marginal cost is power and hardware amortisation. Estimate: workstation `P_w` = 100–400 W, `L_q`
  seconds, `C_q = (P_w * L_q / 3,600,000) * E + H / Q_life`, where `E` is energy price, `H` hardware cost, and `Q_life` questions over life; fill locally
  (no amount in this note). Tokens use the same formula: `T_in = I(F, W, H) + P`, `T_out = O`, with local time about `T_in / r_prefill + T_out / r_decode`
  (rates are hardware and model estimates). Latency estimate: 0.5–3 s per question on a suitable GPU, 10–60+ s on CPU only. The default 5 s timeout and
  15,000 ms `outcall` budget make CPU-only unlikely to pass (`apps/desk/README.md`; `lib/drv/https/README.md`). Hardware estimate: a 4-bit quantised 7B–8B
  parameter model needs 6–8 GB GPU or unified memory; larger models need more; disk is several GB (all estimates).
- **Failure modes.** Model crash, slow start, out-of-memory, loopback TLS or port mismatch, wrong or out-of-set answer, or timeout stops as
  `WORK_STOP_VERIFIER_UNAVAILABLE` (6) today (`systems/desk/work/run/README.md`). Hardware contention with the desk or guest can slow both. Screen text
  remains untrusted; the closed parser applies and there are no provider screenshot checks (issue #351). A frame over the base64 or template cap is refused
  before send (`lib/drv/https/README.md`). Quality varies with model size and version; software and hardware upkeep falls on the operator.
- **What it means for `docs/posting/desk.md` "what cannot be hidden".** No new off-host receiver, so the signals in §6 are unchanged. A local model and GPU
  do not hide input timing, virtual hardware, account activity patterns, or network origin; guest network rules still drop loopback and private ranges
  (`docs/posting/desk.md` §4).

### c. No model: deterministic checks only

- **What it is.** Local pixel checks compare a frame region with a reviewed reference frame: playbook `hash` compares the exact SHA-256 of raw pixels in
  `rect`, and `crop` compares a stored crop blob with per-channel tolerance `tol_pct` 0..100 (`docs/posting/playbooks.md` §4). Playbooks already parse
  these checks (`lib/fmt/playbook/README.md`); the pixel checks themselves are not built (`systems/desk/README.md`; `systems/desk/work/run/README.md`).
- **What Simple must build.** A PNG decoder in static memory, or a raw-pixel capture path; `guestmon` stores compressed PNG up to 1,048,576 B, while a raw
  1280x800 24-bit RGB frame is 3,072,000 B plus header, above the blob cap (`lib/drv/guestmon/README.md`). A local hash and crop check module and wiring in
  `work.run` before `work.verify_asked` (`docs/posting/playbooks.md` §4; `systems/desk/work/run/README.md`). A reference-frame review and blob-storage
  workflow; reference crops are immutable blobs named by SHA-256 (`docs/posting/playbooks.md` §1; `docs/architecture.md` §9.4). A reviewed reference for
  each deterministic screen and a playbook mapping; no verifier client or verifier key is needed. For preview fields, today `work.verify` asks one field
  hash at a time (`systems/desk/work/verify/README.md`).
- **What leaves the workstation.** No frame or question leaves the workstation; frames and references stay in local blobs (`docs/architecture.md` §9.4).
  Guest site traffic is unchanged (`docs/posting/desk.md` §4).
- **Secrets.** No verifier key is needed; only `DESK_CLUB_TOKEN` is used. `apps/desk` currently requires two distinct secret names including
  `DESK_VERIFIER_KEY` (`apps/desk/README.md`), so that requirement must change or hold an unused local value (planned).
- **Cost and latency per question.** Token counts are `T_in = T_out = 0`; service cost is 0. Cost per run is reference-frame review time and local blob
  storage (no amount here). Latency estimate: SHA-256 and pixel comparison are microseconds per check (`docs/posting/playbooks.md` §4); add PNG decode time
  proportional to frame bytes `F`, estimated at 1–50 ms per frame with a small C decoder. Per run of `N` checks, latency is the sum over checked regions
  of decode plus compare, with no network latency.
- **Failure modes.** Rendering and font drift, cursor or caret, animations, time or date, theme or layout changes cause false `no`; a stale reference fails
  after a site change (`docs/posting/playbooks.md` §9.2). A loose `crop` tolerance causes false `yes`; an exact `hash` fails on one changed pixel
  (`docs/posting/playbooks.md` §4). A popup or challenge is only a frame mismatch, not classified (`docs/posting/desk.md` §5). Dynamic live sites need a
  reviewed reference per screen (`docs/posting/playbooks.md` §4).
- **Closed questions it can and cannot answer.** Can answer `screen_matches`, `submit_ready`, and `preview_matches` only where the region is pixel-stable
  and has a reviewed reference (`docs/posting/playbooks.md` §4). Can answer `session_alive` for a stable signed-in landmark region, and `no_blocker` only
  as a match against a clean reference (any difference answers `no`, conservative). Cannot answer `locate_control`: no point is produced, and a missing crop
  with fallback `none` stops and asks a person (`docs/posting/playbooks.md` §3). Cannot answer `readback_outcome` reliably on live sites where confirmation
  text, link, or time varies; a fixed crop can match `present`, else `ambiguous`, not a semantic `absent` across arbitrary pages
  (`docs/posting/playbooks.md` §5). Cannot answer `choose_next_step`; v1 is recommended linear (`docs/posting/playbooks.md` §9.4). Cannot read text or
  compare approved post text to screen content; preview text matching needs a model or a fixed deterministic test site (`docs/posting/playbooks.md` §9.5).
- **What it means for `docs/posting/desk.md` "what cannot be hidden".** No new observer and no new off-host traffic; the signals in §6 are unchanged. Pixel
  matching adds no spoofing or evasion (`docs/posting/desk.md` §6).

### d. A person answers at the console

- **What it is.** The fallback that exists today: a person connects over SSH to the local VNC Unix socket, inspects the screen, and clears stops
  (`docs/posting/desk.md` §1, §8). The desk holds the console lock through the console wrapper and refuses input and capture while locked
  (`docs/posting/desk.md` §8; `apps/desk/README.md`). Prepare-only mode already pauses at the gate for a person (`docs/posting/playbooks.md` §6;
  `systems/desk/work/verify/README.md`).
- **What Simple must build.** Nothing new for the existing stop, clear, and prepare-only fallback: `desk_worker` has status and spool commands
  (`apps/desk/README.md`; `apps/desk/root/README.md`). For inline closed answers during a running playbook, a console prompt or answer path (for example a
  bounded local spool file) and a wait state that suspends the 5 s verifier timeout; not built today (`apps/desk/README.md`;
  `systems/desk/work/verify/README.md`). No verifier client or codec is needed; no listening control port is opened (`apps/desk/README.md`;
  `docs/posting/desk.md` §2).
- **What leaves the workstation.** No frame or question leaves the workstation for the verifier; the person sees the screen over the SSH tunnel to the local
  VNC Unix socket (`docs/posting/desk.md` §1, §8). No site credential is held by the desk (`apps/desk/README.md`); the person sees whatever the guest
  screen shows.
- **Secrets.** No verifier key is needed; only `DESK_CLUB_TOKEN` is used. The current two-secret check (`apps/desk/README.md`) must change or keep an unused
  local value (planned).
- **Cost and latency per question.** No service fee and no tokens (`T_in = T_out = 0`); cost per run is `N * t_person * hourly_cost` plus console setup time
  (no amount here). Latency estimate per question: 30 s–5 min including SSH connection, console lock, inspection, and stop clear; each question can cost a
  stop and clear (`docs/posting/desk.md` §8; estimate). Cost and delay dominate at volume; this is the fallback.
- **Failure modes.** Person unavailable or slow; the default 5 s timeout stops every unanswered question (`apps/desk/README.md`). Human error or fatigue on
  repeated closed answers; no scale; the console lock blocks input and capture while the person works (`docs/posting/desk.md` §8). Today's spool commands
  are clear, rest, enable, and disable only, with no closed-answer entry (`apps/desk/README.md`).
- **What it means for `docs/posting/desk.md` "what cannot be hidden".** This is the existing manual fallback in §8; it adds no observer and hides no §6
  signal. The desk still does not pretend to be a manual session; the site sees the same guest hardware, desk timing, account activity, and network origin
  (`docs/posting/desk.md` §6).

## 3. Comparison

Rows summarize section 2; file citations for each cell are in that section. `C_q` is one question's cost above; `N` is the number of questions in one
playbook run.

| Option | Build in Simple | Secrets held | Data leaving | Cost per run | Quality risk | Outside party |
|---|---|---|---|---|---|---|
| a. hosted tool | client, codec, settings, headers | verifier key | PNG, question, target | `N * C_q` | model error, injection, quota | high |
| a. hosted plain | client, codec, settings | verifier key | PNG, question, target | `N * C_q` | model error, injection, quota | high |
| b. local | client, codec, TLS/port, settings | none or local token | loopback only | power and hardware | model size, latency | low |
| c. deterministic | PNG decode, pixel checks, references | none | none | review time only | drift, no text or point | none |
| d. person | none for stop/clear; medium for inline | none | none | `N * person time` | human error, slow | low |

## 4. Work that does not depend on the choice

All items below are planned work, not merged. None chooses the service.

- Closed answer parser: accepts only the closed answer set for the question, rejects extra JSON keys, trailing text, out-of-range points, and tokens outside
  the set, and drops all free text (`docs/posting/playbooks.md` §5; `systems/desk/work/catalog/work_catalog.h`).
- Question object: carries `frame_hash`, `region`, closed `qid`, and bounded `target` (`docs/posting/playbooks.md` §5); `work.verify_asked` today carries
  `frame_hash`, `run_id`, `step_index`, `question_code` only, and `work.preview_asked` carries field hashes (`systems/desk/work/catalog/work_catalog.h`).
- Verifier client module with a codec slot: a pure module turning `work.verify_asked` and `work.preview_asked` into `outcall.want` and
  `outcall.request_blobs`, and `outcall.answered` into `work.verify_replied` and `work.verify_usage`; listed as not built (`apps/desk/README.md`;
  `systems/desk/README.md`).
- Refusal outcome: `docs/posting/playbooks.md` §6 defines `STOP_MODEL_BAD_REPLY` for timeout, malformed reply, or out-of-set answer; the current stop list
  has 7 reasons and maps bad reply and no answer to `WORK_STOP_VERIFIER_UNAVAILABLE` (6) (`systems/desk/work/run/README.md`;
  `systems/desk/work/catalog/README.md`). A distinct refusal outcome is planned.
- Usage accounting: `work.verify_usage` carries `tokens_in` and `tokens_out` (`uint32`) and `evidence` folds them into per-exchange and per-run `uint64`
  totals; `evidence_run_tokens` returns run totals (`systems/desk/work/catalog/work_catalog.h`; `systems/desk/work/evidence/README.md`;
  `systems/desk/work/evidence/evidence.h`; `systems/desk/work/evidence/src/evidence_fold.c`). No module emits it yet, and cost per run needs rates from
  outside.
- Verifier settings and secret binding: not built; `apps/desk/root/README.md` mentions the verifier endpoint as once built, and the current settings have
  `club_config` only (`docs/posting/operate.md`).

## 5. Questions for the owner

1. Which option: hosted, local, deterministic, or person?
2. If hosted, which interface: tool or plain?
3. May a frame leave the workstation: yes or no?
4. What timeout in seconds: 1..60 (driver call at most 15)?
5. What maximum frame bytes to send: up to 786432 minus body template?
6. What maximum cost per run, in minor currency units?
7. For a local model, how many GB of memory at minimum?
8. On a refusal, stop or wait for a person: stop or person?
9. Keep a distinct verifier secret name for local, deterministic, or person: yes or no?
10. May the verifier client add custom headers and a loopback port option: yes or no?
