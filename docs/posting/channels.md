# Posting channels: descriptors, limits, and outcome classes

*Design note for issue 324. Descriptor entry, API codecs, `chan_sync`, `chan_watch`, and `chan_setup` exist; see end for gaps.*

This note describes a posting channel as data, so generic modules never name a channel in code.
It follows [records.md](records.md) (vocabulary, states, routing), [content.md](content.md) (image addresses),
[desk.md](desk.md) (desk boundary and read-back), and [docs/architecture.md](../architecture.md).

## 1. The descriptor

A descriptor is an append-only catalog entry sketch, `editorial.channel_desc`, in subsystem `editorial`
(external, kinds from 4096). It extends the routing data of `records.md` without changing the existing
`editorial.channel_set` (8 B fixed) or `editorial.route_set` (16 B fixed) entries.

Layout rules follow `lib/rt/evcontract/evcontract.h` and `lib/rt/evdecl`: fixed-width little-endian scalars,
natural alignment, explicit zero padding, `fixed_bytes <= 256` and divisible by 8 when tailed.
The entry is **72 B fixed** plus an optional **1..32 B UTF-8 label tail** (**136 B max** with the 32 B `ev_head`).

| Offset | Size | Field | Type | Range / meaning |
|---:|---:|---|---|---|
| 0 | 4 | `text_max_chars` | `u32` | Max text chars (0 when `TEXT_UNLIMITED`) |
| 4 | 4 | `caption_max_chars` | `u32` | Max chars with media attached (0 when `TEXT_UNLIMITED`) |
| 8 | 4 | `image_max_bytes` | `u32` | Max bytes per image (0 = unspecified) |
| 12 | 4 | `sched_min_s` | `u32` | Min seconds ahead for far-side schedule (0 if none) |
| 16 | 4 | `sched_max_s` | `u32` | Max seconds ahead for far-side schedule (0 if none) |
| 20 | 4 | `rate_per_day` | `u32` | Max publishes per day (0 = none configured) |
| 24 | 4 | `rate_per_hour` | `u32` | Max publishes per hour (0 = none configured) |
| 28 | 4 | `min_gap_s` | `u32` | Min seconds between publishes (0 = none) |
| 32 | 2 | `flags` | `u16` | Capability bits 0..7; bits 8..15 zero |
| 34 | 2 | `media_formats` | `u16` | Format bits 0..3; bits 4..15 zero |
| 36 | 2 | `title_max_chars` | `u16` | Event title cap (0 = no title field) |
| 38 | 2 | `hashtag_max` | `u16` | Max hashtags allowed (0 = no explicit cap) |
| 40 | 2 | `image_min_width` | `u16` | Min pixel width (0 = unspecified) |
| 42 | 2 | `image_min_height` | `u16` | Min pixel height (0 = unspecified) |
| 44 | 2 | `aspect_min_x1000` | `u16` | Min width/height * 1000 (0 = unspecified) |
| 46 | 2 | `aspect_max_x1000` | `u16` | Max width/height * 1000 (0 = unspecified) |
| 48 | 2 | `aspect_pref_x1000` | `u16` | Preferred width/height * 1000 (0 = unspecified) |
| 50 | 1 | `channel` | `u8` | 1..16 (matches `records.md`) |
| 51 | 1 | `mode` | `u8` | 1 API, 2 manual, 3 desk worker |
| 52 | 1 | `outcome_class` | `u8` | 0 manual, 1 listing, 2 record_only, 3 neither, 4 desk |
| 53 | 1 | `service` | `u8` | 0 non-API; 1..8 `outcall.queue` service number |
| 54 | 1 | `enabled` | `u8` | 0 disabled, 1 enabled |
| 55 | 1 | `image_rule` | `u8` | 0 none, 1 public_https, 2 pack, 3 path |
| 56 | 1 | `image_min` | `u8` | 0..16 minimum images per post |
| 57 | 1 | `image_max` | `u8` | 0..16 max images (0 when `IMAGE_UNLIMITED`; v1 sends at most 4 per post) |
| 58 | 1 | `lang_count` | `u8` | 1..4 active ISO 639-1 codes in `langs` (matches `records.md`) |
| 59 | 1 | `name_bytes` | `u8` | Tail part: 1..32 bytes UTF-8 display label |
| 60 | 8 | `langs` | `char[8]` | Up to 4 two-byte lowercase codes; unused bytes zero |
| 68 | 4 | `reserved` | `u8[4]` | Zero (pads fixed part to 72 B) |

Byte sum: `8*4 (32) + 9*2 (18) + 10*1 (10) + 8 + 4 = 72` bytes. Every `u32` sits on a 4-byte offset (0..28).
Every `u16` sits on a 2-byte offset (32..48). No implicit padding exists.
No secret, token, account id, or endpoint hostname belongs in a descriptor.

Flag and format bit definitions:

| Field | Bit | Name | Meaning when set |
|---|---:|---|---|
| `flags` | 0 | `CAN_EDIT` | Far side supports editing a live post |
| `flags` | 1 | `CAN_DELETE` | Far side supports deleting a live post |
| `flags` | 2 | `CAN_SCHEDULE` | Far side accepts a future publish time |
| `flags` | 3 | `TWO_STEP` | Create a container first, then publish. `chan_sync` goes by the service: set for the photo network, clear for all others |
| `flags` | 4 | `NEEDS_TIMES` | Post requires event start and end times |
| `flags` | 5 | `HAS_ALBUM` | Multiple images post as one album or carousel |
| `flags` | 6 | `TEXT_UNLIMITED` | No text limit enforced (`text_max_chars` and `caption_max_chars` are 0) |
| `flags` | 7 | `IMAGE_UNLIMITED` | No image count limit enforced (`image_max` is 0) |
| `media_formats` | 0..3 | `JPEG`, `PNG`, `WebP`, `ANY` | Accepted image encodings (bits 4..15 zero) |

## 2. Media rule and channel descriptor table

**One rule for media on API channels:** images are passed by public `https://` address only, never as bytes
uploaded from the host. This matches [content.md](content.md) §3: image bytes never enter events, selector state,
or the event host's blob store. Only the manual channel prepares links (or files fetched outside the event host from
those addresses), and only the desk channel types local paths from its read-only shared media folder ([desk.md](desk.md) §3).

In the first version, `editorial.post_drafted` ([records.md](records.md) §2, §7) names at most **4 images** by variant
name (`4 × 32 B`), resolved against `venue.calendar_content`'s public `https://` addresses, and caps post text at
**8,192 bytes**. Channel caps above 8,192 bytes (or `TEXT_UNLIMITED`) are still bounded by 8,192 bytes in v1. Albums of
up to 10 images stay open in Open Question 2 for a later entry.

Descriptor rows for the first seven channel kinds (checked against §1 fields; `0` means unspecified or not known):

| Channel kind | `mode` | Text / caption / title / `#` | Image rule, max, fmt | Bytes, px, aspect*1000 |
|---|---|---|---|---|
| Messaging bot (Telegram Bot API) | 1 | 4096 / 1024 / 0 / 0 | `public_https`, 10, unspec | 0, 0x0, 0 |
| Broadcast (Viber Channels Post API) | 1 | 768 / 768 / 0 / 0 | `public_https`, 1, `JPEG` | 1048576, 0x0, 0 |
| Business profile (Google Business, EVENT) | 1 | 1500 / 1500 / 58 / 0 | `public_https`, 1, unspec | 5242880, 250x250, pref 1333 |
| Social page feed (Facebook Pages API) | 1 | 63206 / 63206 / 0 / 0 | `public_https`, unspec, unspec | 0, 0x0, 0 |
| Photo network (Instagram Graph API) | 1 | 2200 / 2200 / 0 / 30 | `public_https`, 10, `JPEG` | 0, 0x0, 800..1910 |
| Manual channel | 2 | unlimited (`TEXT_UNLIMITED`) | `pack`, unlimited, `ANY` | 0, 0x0, 0 |
| Desk channel (driven browser) | 3 | per site | `path`, per site, per site | per site |

| Channel kind | Edit | Delete | Schedule (s) | Two-step | Times | Album | Rate | Outcome class |
|---|---|---|---|---|---|---|---|---|
| Messaging bot (Telegram Bot API) | 1 | 1 | 0 | 0 | 0 | 1 | 0 | 2 (`record_only`) |
| Broadcast (Viber Channels Post API) | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 (`record_only`) |
| Business profile (Google Business, EVENT) | 1 | 1 | 0 | 0 | 1 | 0 | 0 | 1 (`listing`) |
| Social page feed (Facebook Pages API) | 1 | 1 | 600..2592000 | 0 | 0 | 0 | 0 | 1 (`listing`) |
| Photo network (Instagram Graph API) | 0 | 0 | 0 | 1 | 0 | 1 | per-day (cfg) | 1 (`listing`) |
| Manual channel | unk (0) | unk (0) | unk (0) | 0 | 0 | 0 | 0 | 0 (manual) |
| Desk channel (driven browser) | unk (0) | unk (0) | unk (0) | 0 | 0 | 0 | per site | 4 (`desk`) |

Notes:
- For Messaging bot, 1 photo works standalone and up to 10 go as an album (`HAS_ALBUM`); v1 sends at most 4 images.
- For Business profile, `1333` represents the preferred 4:3 aspect ratio; post payload carries start and end times.
- For Social page feed, the schedule window is 10 minutes (`600` s) to 30 days (`2,592,000` s) ahead; v1 text cap is 8,192 B.
- For Photo network, `800..1910` represents aspect 4:5 to 1.91:1; `rate_per_day` is set in operator config; v1 sends at most 4 images.
  A per-route story setting (`editorial.route_story_set`, 1 = story) makes that route's Instagram posts single-image
  story containers (`media_type=STORIES`, no caption); zero or more than one image is refused before the container
  call with codes 5/6 and raises a publication-attention alert. Changed story posts never emit edits; a person is
  alerted instead.
- For Manual and Desk, capabilities not known to Simple are encoded as `0` so generic modules never assume support.
- `unspec` means the given channel facts do not pin a tighter bound; operator config or the codec may tighten it.

The API demands a registered webhook. Simple serves none. The owner registers one once, by hand, at an HTTPS
address outside Simple that the owner controls and that answers 200; nothing Simple needs arrives there.

## 3. Outcome classes

When an outside call may have left the host (`exchanged == 1`, `OUTCALL_OUTCOME_UNKNOWN = 9`, or
`OUTCALL_OUTCOME_LOST = 10` in `lib/mod/outcall`), the queue never repeats it.
The channel's `outcome_class` tells `watch` and `publications` what "unknown" means and what may happen next.
Exact retry, backoff, and read-back flows belong to a later note; this table names the rule only.

| Class | Code | Channel kinds |
|---|---:|---|
| (a) Asked by listing | 1 | Business profile, Social page feed, Photo network |
| (b) Known only from Simple's record | 2 | Messaging bot channel, Broadcast channel |
| (c) Neither and not undoable | 3 | None of the first seven (reserved for one-way APIs) |
| (d) Desk | 4 | Desk channel |
| Manual | 0 | Manual channel |

- **(a) Asked by listing (`1`):** "unknown" means the send answer was lost or timed out, so the post may exist.
  Rule: never resend; move to `pub_unknown` and list the far side to confirm present (`pub_live`) or absent (`pub_failed`).
- **(b) Known only from Simple's record (`2`):** a normal answer carries an id or token, but no listing call exists.
  Rule: never resend automatically; move to `pub_unknown`, then `pub_waits_person` for a person to resolve.
- **(c) Neither and not undoable (`3`):** no listing exists and no delete or undo call can remove a duplicate.
  Rule: never resend; move to `pub_unknown` and escalate directly to `pub_waits_person` for an outside check.
- **(d) Desk (`4`):** the submit may have landed, and no API call can list or undo it.
  Rule: never re-submit; move to `pub_unknown`, run the `apps/desk` read-back view, or stop for a person via `desk_jobs` ([desk.md](desk.md) §9).
- **Manual (`0`):** no automated wire call leaves Simple, so nothing can be lost in flight.
  Rule: start in `pub_waits_person` (not `pub_unknown`); become `pub_live` only when a person records the link.

For Photo network (`TWO_STEP`), creating a container does not publish yet; an unknown outcome on the publish step
still follows class (a) by listing the account's media. Broadcast channel has no edit or delete either, but sits
in class (b) because a normal answer carries a message token.
In all automated classes, the `records.md` transition rule holds: `unknown -> due` and `unknown -> in_flight` are refused.

## 4. The manual channel

The manual channel (`mode = 2`) serves destinations where a person posts directly.
When an approved post reaches `pub_due` with `mode = 2`, the `manual` module moves it to `pub_waits_person`
and builds a **pack** event for the person to open and download:

| Pack part | Contents |
|---|---|
| Text per language | Approved post text for each language routed to the channel (plain UTF-8, ready to copy) |
| Image files | Approved image references (`https://` addresses; files fetched outside the event host) in post order |
| Checklist | Short operator steps: confirm text and language, attach listed images, verify event date and time, publish, copy the post link |

No channel credential leaves Simple for the manual channel.
After posting, the person records the outcome through the MCP tool `posting`:
- **Posted:** records `pub_live` with `actor = 2` (person), the post link in `url` (up to 512 B in `pub_live` tail),
  and an optional `remote_id` (up to 128 B).
- **Not posted:** records `pub_failed` with `actor = 2` and a short sanitized note, so it can be requeued or closed.

## 5. Where descriptors live and adding a channel

Descriptors are state set at start by events, matching how `lib/mod/declare` announces endpoints and how
`systems/outside/system` posts venue settings at startup:

- Each channel descriptor is a constant data row in the posting channel declarations.
- At startup, a declaration handler emits `editorial.channel_desc` when the `editorial.channels` selector does
  not already hold the same descriptor (so restarts do not grow the raw event file).
- `editorial.channels` folds `editorial.channel_desc` and `editorial.channel_set` into a bounded table of 16 slots
  (channels 1..16).
- Because API calls follow `systems/outside` (`viva` pattern), each API channel maps to one `outcall.queue`
  `service` number (1..8), lists its catalog entries, and injects credentials only in the HTTPS driver via
  `lib/fmt/cred` and `lib/drv/secrets`. No credential appears in a descriptor or event.

### What must be added for a new channel

| Channel mode | What must be added |
|---|---|
| API (`mode = 1`) | Descriptor row (`editorial.channel_desc`), pure formatter, `<chan>_request` codec, and `<chan>_parse` module. |
| Manual (`mode = 2`) | One descriptor row and one pure formatter (for the pack text). |
| Desk (`mode = 3`) | One descriptor row, one pure formatter, and the site playbook outside this public repository ([desk.md](desk.md)). |

For an API channel (`mode = 1`), the four pieces are:
1. A descriptor row (`editorial.channel_desc`).
2. A pure formatter (event content to channel text).
3. A request codec (`<chan>_request`: `outcall.go` to `outcall.request`).
4. A parse module (`<chan>_parse`: `outcall.answered` to `outcall.result`).

### Generic modules that stay untouched

When a new channel is added, none of these modules change:
`drafting`, `editorial_rules`, `schedule`, `posts`, `publications`, `chan_sync`, `outcall.queue`, `chan_watch`,
`manual`, `desk_jobs`, `posting_ask`, `posting_view`, `declare.rows`, and `call.unwrap_7`.

## 6. How formatters and rules read a descriptor

Pure selector functions read `editorial.channels` and return `NULL` or `0` for missing, disabled, or out-of-range
channel ids (1..16). Neither formatters nor `rules` compare channel numbers or channel names directly.

| Selector | Returns | Used by |
|---|---|---|
| `editorial_channel_of(state, channel)` | Descriptor pointer, or `NULL` if absent or disabled | `drafting`, `rules`, `schedule`, `chan_sync`, `watch` |
| `editorial_channel_text_limit(state, channel, has_media)` | `caption_max_chars` with media, else `text_max_chars` (`0` = unlimited) | Formatter, `rules` |
| `editorial_channel_image_rule(state, channel)` | `image_rule`, min/max count, formats, size, px, and aspect bounds | Formatter, `rules` |
| `editorial_channel_can(state, channel, flag)` | `true` if `flag` bit is set (`CAN_EDIT` .. `IMAGE_UNLIMITED`) | `schedule`, `chan_sync`, `watch` |
| `editorial_channel_outcome_class(state, channel)` | `outcome_class` (0..4) for unknown-outcome dispatch | `publications`, `watch`, `chan_sync` |
| `editorial_channel_langs(state, channel, out, cap)` | Count of active ISO 639-1 codes copied from `langs` | `drafting`, `rules` |

How each consumer uses the selectors:
- **Formatter (`drafting`):** reads text limits, title limit, hashtag limit, `NEEDS_TIMES`, and `langs` to shape
  event content for the channel. If the event lacks required times or exceeds a bound, the formatter reports it
  instead of guessing or silently cutting a URL.
- **Rules (`editorial_rules`):** checks drafted text length against `editorial_channel_text_limit`, image count/format/size
  and aspect bounds against `editorial_channel_image_rule`, `hashtag_max`, and `rate_per_day` / `rate_per_hour` /
  `min_gap_s` before approval or scheduling.
- **Schedule and sync (`schedule`, `chan_sync`, `watch`):** read `CAN_SCHEDULE` and `sched_min_s..sched_max_s`
  for far-side scheduling, `TWO_STEP` for two-step publish, and `outcome_class` for unknown-outcome handling.

## 7. Open questions

1. **Keep `editorial.channel_set` separate or supersede it with `editorial.channel_desc`.**
   - Options: (a) keep `channel_set` for runtime enable/disable and `channel_desc` for static limits;
     (b) use `channel_desc` for both and drop `channel_set` from the pre-code sketch.
   - Recommendation: **(b)** before the catalog locks; after lock, use **(a)** so enable/disable stays small.
2. **Post image references and 10-image albums.**
   - Settled for v1 with [records.md](records.md) §2 and [content.md](content.md) §3: `post_drafted` names up to **4**
     images by variant name (`4 × 32 B`), resolved to `calendar.event_images_set`'s public `https://` rows (no blobs).
   - Open for a later entry: a companion `editorial.post_media_set` allowing albums of up to 10 images on Messaging bot
     and Photo network (up to 16 to match `content.md`).
3. **Outcome class code for the manual channel.**
   - Options: (a) `0` (not an automated call, `pub_waits_person`); (b) `2` (`record_only`).
   - Recommendation: **(a)**, because manual never enters `pub_unknown` and keeping `0` avoids confusing it with lost API replies.
4. **How `text_max_chars` counts characters.**
   - Options: (a) UTF-8 bytes; (b) Unicode code points; (c) per-channel flag (e.g. UTF-16 units where an API requires it).
   - Recommendation: **(b)** as default (safe across Cyrillic and ASCII) and revisit **(c)** only if a channel codec requires UTF-16.
5. **Rate-limit window semantics.**
   - Options: (a) rolling 24-hour window from logged `pub_live` / `pub_in_flight` times; (b) fixed UTC day reset.
   - Recommendation: **(a)**, which is strictly safer against burst publishing across midnight UTC.
6. **Effect of changing a descriptor on already-approved posts.**
   - Options: (a) re-run `rules` at `schedule` time and emit `post_stale` (reason `rule_changed`) on failure;
     (b) apply new limits only to newly drafted posts.
   - Recommendation: **(a)**, so a tightened limit blocks an old approval from failing mid-publish.
7. **Service slot cap (`OUTCALL_QUEUE_SERVICES = 8`).**
   - Options: (a) one `outcall.queue` for the 5 API channels in `systems/posting/channels`;
     (b) separate system if more than 8 API channels are added later.
   - Recommendation: **(a)** now; split only when active API channels exceed 8 or need isolated queues.

## Built so far and open gaps


- §2: per-route ids (`chat_id`, `member_id`) live in `editorial.route_ids_set` instead of `editorial.route_set`;
  `channels_call_arg` (56 B) still lacks post text, and all five API codecs send (`systems/posting/editorial/catalog`,
  `systems/posting/channels/catalog`).
- §2: Viber sends `X-Viber-Auth-Token` through the appended `outcall.request_headers` pair and an empty auth part
  (`systems/posting/channels/viber`, `systems/posting/channels/catalog`).
- §2: `channels_done_arg` (48 B) lacks fields for `PROCESSING`, error text, 128-byte GBP `name`,
  401-vs-403 split, and 404 absence (`systems/posting/channels/catalog`); `searchUrl` and `permalink` travel in the
  appended `channels.address` entry (24 B fixed + 512 B tail) to `editorial.publications` (`systems/posting/channels/catalog`).
- §2: `instagram` enforces a 20-mention limit not present in `editorial_channel_desc` (`systems/posting/channels/instagram`).
- §2: `instagram` carousels send 2..4 images as item containers then a carousel container; each finished item is
  appended as `channels.carousel_item_ready` (24 B fixed + 1..31 B container id tail), alt text is not sent because
  the calendar holds none, and stories send one image as `media_type=STORIES` without caption; zero/many images
  refuse locally with `channels.story_refused` and alert reasons 7/8, and a per-route `editorial.route_story_set`
  selects story routes (`systems/posting/channels/catalog`, `chan_sync`, `instagram`, `drafting`).
- §2: `instagram` reads the publishing limit (`GET /content_publishing_limit?fields=quota_usage,config`) before a
  two-step publication when the cached reading is over an hour old or full, and waits up to an hour for the 24-hour
  window instead of repeating calls; readings and failed checks are appended as `channels.quota_read` (24 B fixed)
  and `channels.quota_failed` (16 B fixed), never in a `channels.ended` tail (`systems/posting/channels/catalog`).
- §2: `viber` falls back to 7,000 text chars without a descriptor (descriptor sets 768) (`systems/posting/channels/viber`).
- §4: `manual_pack` requires `image_base` when images are picked and uses `lib/fmt/post`; `assist.manual_ask` exposes
  `manual_list`, `manual_pack`, `manual_posted`, and `manual_skip`, including link recording
  (`systems/posting/assist/manual`, `systems/posting/assist/manual_ask`).
- §5: no startup handler emits `editorial.channel_desc` rows yet; `posting_setup` and `chan_setup` set them on owner
  calls (`systems/posting/editorial/posting_setup`, `systems/posting/channels/chan_setup`).
- §6: `editorial_channel_of`, `editorial_channel_text_limit`, `editorial_channel_image_rule`, `editorial_channel_can`,
  `editorial_channel_outcome_class`, and `editorial_channel_langs` do not exist under those names; descriptor lookup
  lives in `posting_content` and rules live in `editorial_rules` (`systems/posting/shared/posting_content`,
  `systems/posting/editorial/editorial_rules`).
- §6: live edit and delete calls use `CAN_EDIT`/`CAN_DELETE` with the stored `remote_id` through `chan_sync` and
  `outcall.queue`; unsupported channels or missing remote ids alert a person, delete 404 is success, and unknown
  outcomes are not repeated (`systems/posting/channels/chan_sync`, `systems/posting/editorial/pub_follow`).
