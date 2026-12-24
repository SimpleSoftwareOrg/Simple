# Desk images: how a post's images reach the guest
*Owner note for the open image-path decision. This note lays out choices; it does not choose one.*
*The image facts design is in this tree as [image-facts.md](image-facts.md).*
## 1. The path today
1. `systems/posting/editorial/posts/README.md` hashes text, variant, address and language only; no bytes (`docs/posting/records.md` §2).
2. `systems/venue/calendar/catalog/calendar_catalog.h` stores order, variant and HTTPS address only; no hash, size or pixels (`docs/posting/content.md` §3).
3. `systems/posting/editorial/publications/src/publications_links.c` stops an image desk post at `pub_waits_person` reason `5`.
4. `systems/posting/assist/desk_ask/src/desk_ask_claim.c` refuses image jobs with `bad_content: image hash and byte size are not recorded`.
5. `systems/desk/work/club_calls/README.md` requires image `{hash, bytes}`; `apps/desk/README.md` says `desk_blob` has no image answer.
6. `apps/desk/app/desk_media.c` writes `image_1..image_4`; `systems/desk/work/run/src/run_step.c` types the path into the dialog; never reached.
## 2. Options
All four keep image bytes out of `events.raw` and the club event blob store; option b uses a separate club store and asks the owner to
accept that policy change (`docs/posting/content.md` §3).
### a. The desk fetches each image from its public address and stages it
**What it is.** The desk fetches each approved image from its public HTTPS address through its own HTTPS driver, checks hash and byte
length from the job, and stages it as `image_1..image_4`.
**What Simple must build.**
- `systems/posting/assist/desk_ask`: stop refusing images (`src/desk_ask_claim.c`); return hash, bytes and address per slot (`src/desk_ask_reply.c`).
- `systems/desk/work/catalog` and `systems/desk/work/club_calls`: append the address field and strict parser (`systems/desk/work/catalog_club/catalog_club.h`).
- `systems/desk/work/content_bind`: fetch via `lib/mod/outcall`/`lib/drv/https`, verify hash/length, emit `work.media_stage_wanted`
  (`systems/desk/work/content_bind/README.md`).
- `apps/desk/app/desk_media.c`: `lib/drv/blobs`/`lib/drv/https` cap `1048576` bytes (`lib/drv/blobs/blobs.h`; `lib/drv/https/https.h`); larger needs streaming.
- `apps/desk/root`: allow egress to playbook media hosts (`apps/desk/root/README.md`; `docs/posting/desk.md` §4); today only club and verifier are allowed.
**What leaves the club and the workstation.** Club: claim metadata only (ids, hash, bytes, address), no bytes, no fetch. Workstation: one
HTTPS GET per image to its public address, so that host and the operator address see it; bytes stay in desk storage/staging and never return
to the club. Guest: only the read-only share (`docs/posting/desk.md` §3).
**Sizes and limits.** 4 images per post; 256-byte address; 32-byte variant (`docs/posting/records.md` §7; `docs/posting/content.md` §3;
`systems/venue/calendar/catalog/calendar_catalog.h`). Claim allows `1..16777216` bytes (`systems/desk/work/catalog_club/catalog_club.h`;
`systems/desk/work/club_calls/README.md`), but desk blob and HTTPS cap at `1048576` (`lib/drv/blobs/blobs.h`; `lib/drv/https/https.h`;
`systems/desk/work/content_bind/README.md`). Budget `10000` ms default, `15000` max (`lib/drv/https/README.md`;
`lib/mod/outcall/catalog/outcall_catalog.h`); staging `image_1..image_4`, mode `0640` in `0750` (`apps/desk/root/README.md`;
`apps/desk/app/desk_media.c`); lease `15` min default, `120` max (`systems/posting/assist/desk_jobs/README.md`).
**How the approval hash still proves the right picture is posted.** v2 covers text, variant, address and language only
(`systems/posting/editorial/posts/README.md`; `docs/posting/records.md` §2). Fetched bytes match the job hash, so a new content-hash
version must cover hash and byte size (`docs/posting/image-facts.md` §3); otherwise it proves only address and variant, not bytes.
**Failure modes.** Missing address, hash or size refuses `bad_content` (`systems/posting/assist/desk_ask/src/desk_ask_claim.c`;
`systems/posting/shared/posting_content/README.md`). Fetch failure, redirect (not followed, `docs/posting/image-facts.md` citing
`lib/io/httpsx/README.md`), non-image bytes, hash/length mismatch, over `1048576` bytes, timeout, rate limit or lease expiry stops before
run; staging failure clears files (`apps/desk/app/desk_media.c`); full disk stops before a step (`docs/posting/desk.md` §9). A changed
address gives a hash mismatch with the old job hash; without an approved hash it can post another picture.
**How a test proves it.** Simulation tests with a scripted transport and `lib/sim/simfs` serve invented bytes from a fixture address
(`systems/desk/work/content_bind/tests`, `apps/desk/app/tests`, `apps/desk/root/tests`): staged `image_1..image_4` equal the fixture;
hash/length mismatch stops before `work.media_stage_wanted` and `work.run_wanted`; over-1 MiB fails; no bytes appear in `events.raw` or
the club blob store; `systems/posting/assist/desk_ask/tests` proves claim references and missing-hash refusal.
**Image-facts decisions.** Needs hash and byte size first: website supplies them or club measures them once (`docs/posting/image-facts.md`
§2-§3; owner questions 1, 2, 5). Does not need alt text (owner question 3).
### b. The club serves image bytes from a separate store
**What it is.** The club keeps image bytes in a store that is not `lib/drv/blobs`, the raw event file, selector state or an event, and serves
them to the leased desk over an authenticated route; the desk checks hash and byte size and stages them. The store is filled by a
club-side outside fetch from the public address or by an operator upload; that fill path is a separate owner answer.
**What Simple must build.**
- `systems/posting/assist/desk_ask`: `desk_blob` or new action checks caller, job, lease and hash, returns bytes (`src/desk_ask_blob.c`).
- Separate club media store/route: reuse `lib/drv/media` (content-addressed, parts, fate) and `lib/drv/mediaserve` (listener, token/origin), or new packages
  under `systems/posting/assist` and `apps/club`; no bytes in `lib/drv/blobs` (`lib/drv/media/README.md`; `lib/drv/mediaserve/README.md`).
- Fill path: outside fetch driver or operator upload; a club fetch uses `lib/drv/https` or an outside system driver and records hash, length, type only.
- `systems/desk/work/content_bind`: verify hash/length, emit `work.media_stage_wanted`; `club_calls` keeps `{hash, bytes}`
  (`systems/desk/work/club_calls/README.md`).
- `apps/desk/app/desk_media.c`: stage bytes from the desk blob store to `image_1..image_4`; no new image-host egress rule (`apps/desk/root/README.md`).
**What leaves the club and the workstation.** Club: image bytes are stored on the club host and sent over HTTPS to the desk; if the club
fills the store it also contacts the public media host, exposing its address and timing. Workstation: the desk requests bytes from the
club with its existing credential, no direct request to the public image host; bytes stay in desk storage/staging and never enter the event
log. Guest: read-only share only (`docs/posting/desk.md` §3).
**Sizes and limits.** Same 4-image, 256-byte address, 32-byte variant bounds (`docs/posting/records.md` §7; `docs/posting/content.md` §3).
`lib/drv/media` parts are `1048576` bytes, at most `64` parts and `67108864` bytes per upload, `16` open uploads, store cap set by root
(`lib/drv/media/README.md`); `lib/drv/mediaserve` allows `4` connections and a 10-minute answer (`lib/drv/mediaserve/README.md`). Claim
allows `16777216` bytes (`systems/desk/work/club_calls/README.md`; `systems/desk/work/catalog_club/catalog_club.h`), while desk HTTPS/blob caps
at `1048576` (`lib/drv/https/https.h`; `systems/desk/work/content_bind/README.md`); larger needs desk streaming. The store needs
retention and removal; `lib/drv/blobs` removes nothing (`lib/drv/blobs/README.md`), and the event blob store stays free of image bytes
(`docs/posting/content.md` §3).
**How the approval hash still proves the right picture is posted.** v2 covers text, variant, address and language
(`systems/posting/editorial/posts/README.md`); served hash and size must be recorded and approved if they are the proof, else only the
address is bound (`docs/posting/image-facts.md` §3). A new content-hash version must cover hash and size; otherwise a changed store record
under the same approval cannot be detected.
**Failure modes.** Store miss, hash mismatch, expired or removed file, store full, failed public fetch, non-image answer, timeout, auth
refusal, wrong job or lease, desk request failure, over `1048576` bytes without streaming, or restart losing open uploads
(`lib/drv/mediaserve/README.md`; `lib/drv/media/README.md`). Club storage and serving add attack surface and retention duties; a policy
change is needed because `docs/posting/content.md` §3 forbids image bytes in the event host blob store and says an outside driver fetches
directly without routing bytes through the event host.
**How a test proves it.** Simulation tests with `lib/sim/simfs` and a fake transport in `apps/club/app/tests` and
`systems/desk/work/content_bind/tests`: a stored fixture is served only to matching job, lease and hash; wrong worker, lease or hash gets
the same `not_found`; bytes never appear in `events.raw` or `lib/drv/blobs`; part and whole bounds, restart cleanup and removal behave as
specified; the staged file equals the fixture.
**Image-facts decisions.** Needs hash and byte size first, from the website or club measurement into the separate store
(`docs/posting/image-facts.md` §2-§3; owner questions 1, 2, 5, 6). Does not need alt text (owner question 3).
### c. A person stages the images by hand for each job
**What it is.** A person obtains the approved images from their public addresses and puts copies into the desk staging handoff for the current
job as `image_1..image_4`; the desk runs the rest without fetching or receiving image bytes. `docs/posting/desk.md` §1 gives the person no
write access to the shared media folder, and `apps/desk` clears staging on claim, start and run end (`apps/desk/app/desk_bridge.c`;
`apps/desk/app/desk_media.c`), so the handoff point is part of the build.
**What Simple must build.**
- `systems/posting/assist/desk_ask`: stop refusing image jobs; make hash/bytes optional in claim; `systems/desk/work/club_calls` parser
  and `systems/desk/work/catalog_club/catalog_club.h` shape agree, appending if changed.
- `systems/posting/editorial/publications`: its check sends image posts to `pub_waits_person` reason `5` (`src/publications_links.c`); release to staging.
- `apps/desk/root`, `apps/desk/ctl`, `systems/desk/work/content_bind`, `apps/desk/app/desk_media.c`: add bounded local staging intake
  (command or spool) with owner/mode/symlink checks, `work.media_staged`, slot order checks, clear after run.
- `apps/desk/root/README.md` and the `docs/posting/desk.md` §1 boundary table: record the person handoff path and ownership.
**What leaves the club and the workstation.** Club: claim metadata only (text, variant, address; hash and bytes only if the owner keeps them);
no image bytes and no fetch. Workstation: the person downloads or copies files locally and puts them in the staging handoff; no new
automated desk egress to image hosts; guest sees only the read-only share.
**Sizes and limits.** 4 slots `image_1..image_4` (`docs/posting/playbooks.md` §1; `systems/desk/work/catalog_club/catalog_club.h`); names are
literal with no extension (`apps/desk/app/desk_media.c`; `apps/desk/README.md`). Staging dir is `0750` owned by the desk accounts, files
`0640` (`apps/desk/root/README.md`; `apps/desk/app/desk_media.c`); guest path is at most 128 bytes plus `/image_N`
(`systems/desk/work/catalog/work_content.h`; `systems/desk/work/content_bind/src/cbind_keys.c`). Lease default `15` min, max `120`
(`systems/posting/assist/desk_jobs/README.md`); stage within the lease or use a waits-person pause; run wait budget is `180000` ms
(`docs/posting/playbooks.md` §1). Without recorded hash or size, the desk needs a new file-size cap; `16777216` is the current image cap
(`systems/desk/work/catalog_club/catalog_club.h`).
**How the approval hash still proves the right picture is posted.** The approval hash binds text, variant, address and language
(`systems/posting/editorial/posts/README.md`); it does not bind the hand-placed bytes. A person is the check that the file matches the
approved picture; for automatic proof, hash and size must be recorded, approved in a new content-hash version and checked at staging
(`docs/posting/image-facts.md` §3).
**Failure modes.** Person slow, absent or picks wrong image, order or slot; stale file from an earlier job if clearing changes; wrong
owner, mode or symlink; lease expiry before staging; disk full; wrong format or size; address changed or unreachable; path has
non-typeable characters (`systems/desk/guest/input/README.md`; `systems/desk/work/content_bind/src/cbind_keys.c`). No automatic hash
mismatch stops a wrong picture; the guest file dialog may reject extensionless names (`apps/desk/README.md`).
**How a test proves it.** Tests in `apps/desk/root/tests`, `apps/desk/app/tests` and `systems/desk/system/tests` use a simulated file
system and fake monitor: staged fixture bytes appear as `work.media_staged` and `work.run` types the exact path `/media/image_1`; a missing
slot or wrong order fails before step 1; wrong owner, mode or symlink is refused; clearing runs only after run end; no network is opened.
**Image-facts decisions.** No decision first if the person stages by eye: hash, byte size and alt text are not needed. If the owner wants a
staged-file hash check, hash and byte size must be settled first (`docs/posting/image-facts.md` §2-§3; owner questions 1, 2, 5); alt text
still is not needed.
### d. No images through the desk: such posts go to the manual channel
**What it is.** Desk posts stay text-only; a post with images is not run through the desk. It goes to the manual channel, where a person posts
by hand from a manual pack listing approved public image addresses in order (`docs/posting/channels.md` §4;
`systems/posting/assist/manual/README.md`). This makes today's desk image stop (`systems/posting/editorial/publications/src/publications_links.c`,
`pub_waits_person` reason `5`) an explicit rule.
**What Simple must build.**
- Policy in `systems/posting/editorial/editorial_rules`/`schedule` or desk descriptor `image_max=0` (`docs/posting/channels.md` §1) to refuse or redirect;
  redirect needs a new draft because `post_id` has channel (`docs/posting/records.md` §5).
- `systems/posting/assist/desk_jobs` and `desk_ask`: never open image jobs; keep claim refusal (`systems/posting/assist/desk_ask/src/desk_ask_claim.c`).
- `systems/posting/editorial/publications`: replace reason-5 wait with manual-pack transition or keep refusal
  (`systems/posting/editorial/publications/README.md`; `src/publications_links.c`).
- `systems/posting/editorial/posting_ask`, `posting_view`, catalog: wrap pack/link/close in the `posting` tool; `docs/posting/operate.md` §4 says none exists.
- `systems/posting/assist/manual` builds packs; no image byte path is added (`systems/posting/assist/manual/README.md`).
**What leaves the club and the workstation.** Club: the manual pack carries approved text and ordered public HTTPS addresses only; no image
bytes and no fetch through the event host; outcome class `0` (`docs/posting/channels.md` §3-§4; `systems/posting/assist/manual/README.md`).
Workstation: the desk does not fetch or stage images; the person opens addresses in their own browser, posts by hand, then records the live
link or a close reason (`docs/posting/operate.md` §4; `systems/posting/assist/manual/README.md`).
**Sizes and limits.** v1 posts cap at 4 images and 8192 bytes text (`docs/posting/records.md` §7; `systems/posting/editorial/posts/README.md`);
each address is at most 256 bytes (`docs/posting/content.md` §3). Manual descriptor is mode `2`, outcome class `0`, image rule pack, any
format and unlimited count (`docs/posting/channels.md` §2); the post cap remains 4. Manual open packs cap `64`, history `4096`
(`systems/posting/assist/manual/README.md`); pack image addresses require a set `image_base` and matching prefix
(`systems/posting/assist/manual/README.md`); a recorded link is at most 512 bytes (`docs/posting/operate.md` §4).
**How the approval hash still proves the right picture is posted.** The approval hash covers text, variant, address and language
(`systems/posting/editorial/posts/README.md`); the pack lists those exact resolved addresses, so the person attaches from the approved
address. It proves the approved address and variant, not the bytes a person copies; no hash, byte size or alt text is needed.
**Failure modes.** No manual channel or route configured; `image_base` missing or prefix mismatch; pack cap `64` full
(`systems/posting/assist/manual/README.md`); person skips or uses wrong image or order; address unreachable or changed; wrong recorded link;
no tool wrapper yet (`docs/posting/operate.md` §4). A desk job already opened still hits the desk refusal; a desk publication currently stops
at `pub_waits_person` reason `5` without opening a manual pack (`systems/posting/editorial/publications/src/publications_links.c`).
**How a test proves it.** Tests in `systems/posting/assist/manual/tests` prove ordered addresses, checklist code `2` and no bytes;
`systems/posting/editorial/publications/tests`, `systems/posting/editorial/editorial_rules/tests` and
`systems/posting/assist/desk_jobs/tests` prove an image post takes the manual path and opens no desk job; `apps/club/app/tests` proves pack
and link recording; `apps/desk/root/tests` proves the desk never sees the image job.
**Image-facts decisions.** Needs none of hash, byte size or alt text first; the manual pack uses public addresses and the person attaches
files (`systems/posting/assist/manual/README.md`; `docs/posting/channels.md` §4). Alt text would be needed only if a chosen manual
destination requires it, a separate owner decision not in `docs/posting/image-facts.md`.
## 3. Image-facts decisions at a glance
| Option | Needs first | Does not need first |
|---|---|---|
| a | hash, byte size | alt text |
| b | hash, byte size | alt text |
| c | none, or hash and byte size if verified | alt text |
| d | none | hash, byte size, alt text |
The open decisions in `docs/posting/image-facts.md` §4 are questions 1..6: website facts, club measurement, person alt text, desk
measurement at claim, a new approval content-hash version, and refusing missing required facts.
## 4. How the staged file reaches the guest
- Share: `systems/desk/guest/guest_launch/src/guest_launch.c` emits `-virtfs local,path=<shared_folder_path>,mount_tag=media,security_model=none,readonly=on`;
  `systems/desk/guest/guest_launch/README.md` says in-process 9p, read-only; `docs/posting/desk.md` §3 says mounted read-only.
- Host: `--media-dir` (`apps/desk/root/desk_root.c`) stages `image_1..image_4` (`apps/desk/app/desk_media.c`), `0640` in `0750` (`apps/desk/root/README.md`).
- Guest path: `guest_media_dir` is absolute, 1..128 bytes, default `/media`, key-typeable ASCII (`apps/desk/root/README.md`; `apps/desk/root/desk_root.c`;
  `systems/desk/work/content_bind/src/cbind_keys.c`); `work.run` types `<dir>/image_N` (`systems/desk/work/run/src/run_step.c`;
  `systems/desk/work/run_rules/src/run_rules.c`).
- Dialog: `docs/posting/playbooks.md`: open `file_dialog_open`, `upload image_1` types it, `key Enter` to `image_attached` (`systems/desk/work/run/README.md`).
- Decided: read-only share, no path in a playbook (`docs/posting/playbooks.md` §1), slot names, host staging dir, typed path.
- Not decided: `docs/posting/playbooks.md` §9 question 6 recommends ordinary click/key steps before `upload` over composite `upload_dialog`;
  the guest mount of tag `media` at `guest_media_dir` has no script (`guest_launch.c` only adds `-virtfs`; `apps/desk/root/README.md` says guest not started).
  `apps/desk/README.md` lists mount path, 9p/virtio-fs, extensions open; `guest-args` misses share equals `--media-dir`
  (`apps/desk/root/desk_root_guest_args.c`).
## 5. Questions for the owner
1. Which option: a, b, c, or d?
2. May the club store image bytes in a separate non-event store: yes or no?
3. May the desk fetch public image addresses directly: yes or no?
4. Who records image hash and byte size before claim: website, club, or none?
5. Must a new approval content-hash version cover hash and byte size: yes or no?
6. Should an image with missing required facts be refused before posting: yes or no?
7. Should a person enter alt text at approval: yes or no?
8. Which fill path for the option b store: club or person?
9. How many seconds keep image bytes in the option b store?
10. Maximum image bytes accepted: number?
11. For option c, how may the person stage: direct or command?
12. For option d, which manual channel id: 1..16?
13. For option d, refuse or redirect at draft: refuse or redirect?
14. Dialog steps: ordinary or composite?
15. Keep the default `/media` as guest mount path: yes or no?
16. Append a file extension to `image_1..image_4`: yes or no?
