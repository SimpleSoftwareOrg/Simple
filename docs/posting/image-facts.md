# Image facts for calendar images

*Design note for issues 334, 337 and 355. Today `calendar_image_row` holds only order, variant and public `https://` URL.*

## 1. What each consumer needs

| Field | Who needs it | What happens today without it |
|---|---|---|
| Alt text | Instagram | No field in `calendar_image_row`; Instagram sends only `image_url` and `caption`. |
| Byte size | Viber, desk, Google Business | Viber carries none in `posting.content`; desk refuses image jobs. |
| Media type | Viber, Google Business, others | Viber carries none; the row has no type; descriptor limits are unread. |
| SHA-256 | Desk | Claim needs `hash` and `bytes`; v2 approval hash covers `variant` and `url` only. |
| Pixel size | Google Business, Instagram, rules | The row has no width or height; `editorial_channel_image_rule` does not exist. |

- Alt: `calendar_image_row` has only order, variant and url (`systems/venue/calendar/catalog/calendar_catalog.h`).
  `build_send_form` writes only `image_url` and `caption` (`systems/posting/channels/instagram/src/instagram_request.c`;
  `systems/posting/channels/instagram/README.md` shows `image_url=<pct>&caption=<pct>`).
- Size and type: `systems/posting/channels/viber/README.md` says "Image format and raw image byte size are not carried by
  `posting.content`; they belong to media ingestion before publication." `docs/posting/channels.md` sets Viber Broadcast to
  `JPEG`, max `1` image and `1048576` bytes, with `media_formats` and size fields in the descriptor.
- Desk: `systems/posting/assist/desk_ask/README.md` says jobs with `image_count > 0` are refused with
  `bad_content: image hash and byte size are not recorded in calendar.event_images_set` (`src/desk_ask_claim.c`).
  `systems/desk/work/club_calls/README.md` requires `images` objects with `hash` and `bytes`.
- Hash: `systems/posting/assist/desk_ask/README.md` says "The v2 approval hash preimage covers `variant` and `url` only,
  not image bytes." `systems/posting/editorial/posts/README.md` lists text, resolved variant/URL rows and language.
- Pixels: `docs/posting/channels.md` sets Business profile `250x250` (preferred `1333`, max `5242880` bytes) and Photo
  network aspect `800..1910` ("aspect 4:5 to 1.91:1"). `systems/posting/channels/gbp/README.md` checks media as one URL
  only; `docs/posting/channels.md` built gaps says `editorial_channel_image_rule` does not exist yet.
- Boundary: `docs/posting/content.md` §3 says "Image bytes never enter an event, the raw event file, the selector state or
  the blob store." It also says "an outside driver fetches them directly from the public address without routing bytes
  through the event host." `systems/venue/shared/venue_calendar_content/README.md` says "No image bytes are stored; images
  hold only variant, order and public HTTPS address references."
- Source gap: `docs/posting/content.md` says `systems/outside/d1` does not mirror content, tickets or images; the Puts list
  in `systems/outside/d1/d1_parse/README.md` has no content entry. `systems/posting/assist/manual/README.md` uses addresses
  only.

## 2. Options

### a. The website connector pulls the facts with the content

- **What it is.** The website supplies alt text, byte size, media type, SHA-256 and pixel size per image; `d1` carries them
  with existing content sync.
- **What changes where.** Catalog: append a new `calendar.put_*` / `calendar.event_*_set` entry pair for per-image facts
  in `systems/venue/calendar/catalog`; entries 0..31 and `calendar_image_row` stay locked (`systems/venue/calendar/catalog/README.md`).
  Append matching foreign entries in `systems/outside/foreign/README.md` and `systems/posting/foreign/README.md`.
  Connector: add facts to the website schema/query and to `systems/outside/d1` (`src/d1_request_sql.c`, `d1_parse`, `d1_row`,
  `d1_seen`); `docs/posting/content.md` §6 recommends a separate `D1_OP_EVENT_CONTENT` operation. Modules: fold and select
  in `systems/venue/shared/venue_calendar_content`, show in `systems/venue/calendar/calendar_view`, carry in
  `systems/posting/shared/posting_content`, hash in `drafting` and `posts`, check in channel codecs and `editorial_rules`,
  supply in `assist/desk_ask`. Tools: `get_event_content`, posting `show`, and posting `approve` if alt is approved in posting.
- **Image bytes stored.** None. Facts are text, numbers and a digest.
- **What a person must do.** Enter or curate the facts on the website, including alt text; approval stays as today.
- **Failure modes.** A website field may be absent or stale, or the digest may not match the bytes; an image changed at the
  same URL keeps the old facts; overlong rows are dropped and set `cut` (`docs/posting/content.md` §4), so approval refuses
  `CUT_FIELD` (`docs/posting/records.md` §3); connector page/answer size (`docs/posting/content.md` §6 note); schema
  migration and backfill; alt text is missing where the website has no field.

### b. The club measures each public image once through the outside-call chain

- **What it is.** One GET per public image address; the answer is hashed and counted and the bytes are dropped at once.
- **What changes where.** Catalog: append the calendar image-fact entry pair and foreign entries as in a; append an outcall
  or HTTPS catalog entry if measurement needs a new request shape, because existing entries are locked
  (`lib/mod/outcall/catalog/README.md`). Connector: none. Driver: `lib/drv/https` and `lib/io/httpsx` need a hash/count/discard
  path; today the driver keeps the body inline or calls `blobs_put` (`lib/drv/https/README.md`), `httpsx` reads the whole
  answer into `body` with a cap (`lib/io/httpsx/README.md`), and `OUTCALL_ANSWER_MAX` is 1,048,576
  (`lib/mod/outcall/catalog/outcall_catalog.h`). Modules: a pure requester/folder, `venue_calendar_content`, `calendar_view`,
  `posting_content`, `drafting`, `posts`, channel codecs, `editorial_rules`, `assist/desk_ask`. Tools: same views as a.
- **Image bytes stored.** Today's chain stores them: inline up to 65,400 bytes or as a blob up to 1 MiB, and
  `lib/drv/blobs` removes no blob (`lib/drv/blobs/README.md`). A new hash/count mode stores no image byte in an event or blob;
  bytes still pass through driver memory and TLS buffers briefly, and a small header prefix may be kept for media type and
  pixel size.
- **What a person must do.** Approve as today; alt text still needs c or website facts.
- **Failure modes.** Non-image answers, 404 or redirects (`lib/io/httpsx/README.md`: redirects are not followed); answers over
  1 MiB fail without streaming; timeout, budget and rate limits; a mutable URL makes measured facts stale; malformed image
  headers refuse media type and pixel size; every URL needs a call budget; alt text cannot be measured from bytes.

### c. A person enters alt text at approval, and the facts come from a or b

- **What it is.** Approval collects alt text per image variant; measured facts come from a or b.
- **What changes where.** Catalog: append an alt entry pair in `systems/venue/calendar/catalog` if alt belongs to the event
  image, or in `systems/posting/editorial/catalog` if it belongs to the post image; locked entries stay unchanged. Modules:
  `posting_request` edit/approve arguments (`systems/posting/editorial/posting_request/src/posting_request_edit.c`),
  `posts_approve`, `posts_edit` and hash (`systems/posting/editorial/posts/README.md`), `drafting` source hash,
  `posting_view`, and `instagram` request body. `editorial.channel_desc` has no alt field (`docs/posting/channels.md`), so
  an alt limit needs an appended field or a code bound. Tools: posting `approve`, `edit`, `show`, and `get_event_content`
  if stored in calendar. Connector: only what a or b needs.
- **Image bytes stored.** None; alt text is UTF-8 text.
- **What a person must do.** Enter alt text for each image that needs it, reviewing the picture and target language.
- **Failure modes.** Missing or overlong alt, wrong variant name or invalid UTF-8 is refused; approval waits for the person;
  a later alt edit needs a fresh approval and hash; a wrong description is accepted; no automatic translation.

### d. The desk fetches and measures at claim time

- **What it is.** `apps/desk` fetches each approved image URL at claim time, hashes and measures it, and stages it. The club
  records no image facts for this option.
- **What changes where.** Catalog: no calendar image-fact entries; append desk/work entries if claim or job image references
  change shape, because `work_club_image_ref` carries `blob_hash` and `byte_len` (`systems/desk/work/catalog_club/catalog_club.h`)
  and `club_calls` requires `images` objects with `hash` and `bytes` (`systems/desk/work/club_calls/README.md`). Modules:
  `assist/desk_ask` stops refusing images (`src/desk_ask_claim.c`) and returns variant/URL refs; `assist/desk_jobs`;
  `apps/desk` `content_bind`, `club_calls`, `desk_media.c`; raise or bypass the 1 MiB `lib/drv/blobs` cap
  (`apps/desk/README.md`, `systems/desk/work/content_bind/README.md`). Connector: none. Tools: desk claim reply only;
  Viber and Instagram gain nothing.
- **Image bytes stored.** Yes, on the desk: bytes are stored in its blob store and copied to its shared media folder
  (`apps/desk/README.md`). The club stores none (`docs/posting/content.md`).
- **What a person must do.** Approve as today; no person is needed for measurement, and no alt text reaches Instagram.
- **Failure modes.** No digest exists at approval, so the desk proves only the bytes served from the approved URL at claim
  time, not bytes approved earlier; a mutable URL changes the image; claim reply and strict `club_calls` parser must change
  together; images over 1 MiB fail with `blob too large` unless the cap rises; the desk needs network access to image hosts;
  Viber and Instagram still lack facts; staging cleanup runs on run end, start and claim (`apps/desk/README.md`).

## 3. Approval content hash

| Option | Does the content hash change meaning? | Must approval cover the new facts? |
|---|---|---|
| a | Yes if facts enter the preimage; today it covers variant and URL only. | Yes: alt text and every fact read by rules or desk proof. |
| b | Yes if measured facts enter the preimage; it binds the measurement time. | Yes: hash, size, type and pixels; a re-measure marks stale. |
| c | Yes: alt is posted content, so a new version adds alt per image. | Yes: alt; facts from a or b as above. |
| d | No: it still covers text, variant, URL and language only. | No: the desk measures after approval; only the URL is covered. |

- `systems/posting/editorial/posts/README.md` defines v2 over text, resolved variant/URL rows and language; legacy v1 is
  accepted on stored approvals. `systems/posting/editorial/drafting/README.md` says `source_hash` covers ordered image rows
  including public URLs.
- For a, b and c, add the new facts to `source_hash` and a new content-hash version; keep v1/v2 fold (`posts/README.md`).
  Approval must cover alt text and every fact used by channel rules or desk proof, or facts change under the same hash.
- For d, `docs/posting/records.md` §5 says approval binds text, resolved images (`variant` and `url`) and language; there is no
  recorded digest or size to cover.

## 4. Comparison and owner questions

| Option | Alt text | Measured facts | Image bytes in club | Website change | Person work | Helps desk | Helps Viber / Instagram | Hash |
|---|---|---|---|---|---|---|---|---|
| a | Website | Website | None | Schema, query, sync | Curate facts | Yes | Yes if website has them | New version |
| b | Needs c | Club measures once | None if hash/count exists; today stored | None | None extra | Yes | Yes | New version |
| c | Person at approval | Needs a or b | None | Only if a | Enter alt text | Via a or b | Instagram; Viber via a or b | New version |
| d | None | Desk at claim | None in club; on desk | None | None extra | Yes | No | Unchanged |

Owner questions (each answerable in one word):

1. Should the website be the source of the measured image facts? yes/no
2. May the club fetch each public image once to hash and count it, storing no image byte? yes/no
3. Should a person enter alt text at approval? yes/no
4. Should the desk fetch and measure images at claim time instead of the club? yes/no
5. Must every newly recorded image fact be covered by a new approval content hash version? yes/no
6. Should an image whose required facts are missing be refused before posting? yes/no
