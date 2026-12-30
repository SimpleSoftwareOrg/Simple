# Posting operator guide

This guide covers three systems: `systems/posting`, `systems/desk` with `apps/desk`, and `systems/inbox`.
It describes only what the code in this repository does today.
Design background lives in [records.md](records.md), [content.md](content.md), [channels.md](channels.md),
[desk.md](desk.md), [playbooks.md](playbooks.md), [reading.md](reading.md), [publish.md](publish.md), and
[token-refresh.md](token-refresh.md).

The `posting` tool actions are reachable through the club endpoint: `apps/club` links and serves `systems/posting`.
The `inbox` tool actions are served there too. Every inbox source is off until an owner switches it on.

## 1. What exists and what does not

| Part | State today | Notes and exact limits |
|---|---|---|
| `systems/posting` (`editorial`, `channels`, `assist`) | works in tests with twins | Linked and served in `apps/club` |
| `posting` people tools (`posting_waiting`..`posting_where`, `alerts`, `waiting_all`, `clear`, `compose`) | works in tests | No `unschedule` |
| `posting` owner setup (`posting_setup`, `chan_setup`, `desk_setup`) | works in tests with twins | Seeded active owner email required |
| Key list (`posting_keys`) | works in tests | Owners only; filled by the key page (step 8); without the page every key reads `not set` |
| API channel `telegram` (`service` 1) | works in tests with twins | Text or one photo; edit/delete; no `parse_mode`; `CHECK`/refresh refused |
| API channel `viber` (`service` 2) | works in tests with twins | Sends `X-Viber-Auth-Token`; text and one JPEG picture; no edit/delete/check/refresh |
| API channel `gbp` (`service` 3) | works in tests with twins | Events, `CHECK`, `TOKEN_REFRESH`, edit/delete, 401 refresh; long names shorten if 36 B fit |
| API channel `facebook` (`service` 4) | works in tests with twins | Graph `v26.0`; send/edit/delete/check; max 1 image per send; no token refresh |
| API channel `instagram` (`service` 5) | works in tests with twins | Graph `v26.0` two-step; carousel/story/quota; image required; 20-mention cap |
| Token of `gbp` in `chan_sync` | works in tests with twins | Fetched before the first call, after a restart and before it runs out; needs `GBP_TAKEN_HOSTS` |
| Live edit or delete of `pub_live` posts | works in tests with twins | `pub_follow` uses `CAN_EDIT`/`CAN_DELETE` with `remote_id`; `unknown` is not repeated |
| Alerts (`posting_alerts`) | works in tests with twins | 512-entry list; desk stop per `(site, reason)`; `clear` closes; `notify.raise` not emitted |
| Manual channel (`assist.manual`, `manual_ask`) | works in tests with twins | `posting_manual_list`, `_pack`, `_posted`, `_skip` tools |
| Desk actions (`desk_claim`, `desk_report`, `desk_renew`, `desk_blob`) | works in tests with twins | Caller allow-list 16; image jobs refused `bad_content` |
| Desk application (`apps/desk`, `desk_worker`) | works in tests with twins | Separate app; not linked into `apps/club` |
| Desk post-content binding for typing | works in tests with twins | `content_bind` verifies fields; `work.run` uses blob typing; no image answer yet |
| Desk keys (`F1..F12`, `SUPER`, `HOME`/`END`, `PGUP`/`PGDN`) | not built / refused | `Shift+Tab` works; others unmapped or refused |
| Desk verifier client and landmark checker | works in tests with twins | `verify_client`, `landmark_check`; production codec empty, checks time out |
| Desk guest VM start/stop lifecycle | not built | Host manages VM outside `desk_worker`; `guest-args` only prints the command line |
| Desk per-site enable/disable and rest CLI | works in tests with twins | `desk_worker clear`, `rest`, `enable`, `disable`; hours/rest stay global |
| `systems/inbox` (`mail`, `sources`) | works in tests with twins | Not linked in `apps/club` |
| `inbox` people, owner setup, and `submit_ask` tools | works in tests with twins | `CALL_CALLER_PERSON` for people; `CALL_CALLER_READER` for submit worker |
| `inbox` webhook endpoint (`lib/drv/hookserve`, `sources.hooks_in`) | built; off unless `--hooks-port` is set | `lib/fmt/hooksig`, `lib/drv/hooks`, `lib/drv/hookserve`; no route |
| `inbox` sending an approved reply | works in tests with twins | `mail_actor` routes `reply_ready` to `telegram_send`, `reviews_send`, or `hooks_send` |
| `inbox` `erase_sender` and person linking | linking works; `erase_sender` not built | `inbox_link_thread_person` and `inbox_unlink_thread_person` exist |
| `inbox` per-text removable blob slicer | not built | `sources.text_span` points into the full answer blob |
| `lib/drv/blobs` deletion | not built | Blobs stay on disk until a removable blob store exists |
| `inbox` model reader and drafting model | not built | No automated model runs; `inbox_reply_draft_model` only records a hash |

Checked against: `apps/club/app/BUCK`, `systems/posting/system/README.md`, `systems/posting/editorial/posting_ask/README.md`,
`systems/posting/channels/viber/README.md`, `systems/posting/channels/chan_sync/README.md`,
`systems/posting/assist/desk_ask/README.md`, `systems/posting/assist/manual/README.md`, `apps/desk/README.md`,
`systems/desk/system/README.md`, `systems/inbox/system/README.md`, `systems/inbox/mail/inbox_setup/README.md`,
`systems/inbox/sources/hooks_in/README.md`, `systems/inbox/sources/telegram_in/README.md`.

## 2. Switching on an API channel

All setup actions below belong to tool family `posting` and require an active owner signed in as a person
(`caller == 1`, `person` in `1..128`, email matching `people.owners_seeded` ASCII case-insensitively).
Every call writes a metadata-only audit row (`editorial.setup_audited` or `channels.setup_audited`).
Do steps 1 through 10 in order.

1. **Create the channel (`posting_channel_set`).**
   Arguments: `channel` (`1..16`), `mode` (`1` API, `2` manual, `3` desk), `enabled` (`bool`), `lang_count` (`1..4`),
   `name` (`[a-z0-9_-]`, `1..32` B).
   Example: `{"channel":1,"mode":1,"enabled":true,"lang_count":2,"name":"bot_main"}`.
   Missing or bad field refusal: `Refused: channel name must be 1 to 32 bytes of a-z, 0-9, _ or -.` (or field range text).

2. **Set the channel descriptor (`posting_channel_desc_set`).**
   Required: `channel` (`1..16`), `mode` (`1..3`), `outcome_class` (`0` manual, `1` listing, `2` record_only,
   `3` neither, `4` desk), `service` (`1..8` for API, `0` for non-API), `enabled` (`bool`),
   `langs` (1..4 two-letter lowercase ISO codes), `name` (`1..32` B).
   Optional: `image_rule` (`0..3`), `image_min` / `image_max` (`0..16`), `flags` (`0..255`: 1 `CAN_EDIT`, 2 `CAN_DELETE`,
   4 `CAN_SCHEDULE`, 8 `TWO_STEP`, 16 `NEEDS_TIMES`, 32 `HAS_ALBUM`, 64 `TEXT_UNLIMITED`, 128 `IMAGE_UNLIMITED`),
   `media_formats` (`0..15`), `text_max_chars`, `caption_max_chars`, `image_max_bytes`, `sched_min_s`, `sched_max_s`,
   `rate_per_day`, `rate_per_hour`, `min_gap_s`, `title_max_chars`, `hashtag_max`, `image_min_width`,
   `image_min_height`, `aspect_min_x1000`, `aspect_max_x1000`, `aspect_pref_x1000`.
   Example: `{"channel":1,"mode":1,"outcome_class":2,"service":1,"enabled":true,"langs":["en","bg"],"name":"bot_main",`
   `"flags":35,"text_max_chars":4096,"caption_max_chars":1024,"image_rule":1,"image_max":4}`.
   Refusals: `Refused: API channel descriptor requires service 1 to 8.`,
   `Refused: non-API channel descriptor requires service 0.`,
   `Refused: TEXT_UNLIMITED requires text and caption limits to be 0.`,
   `Refused: IMAGE_UNLIMITED requires image_max to be 0.`,
   `Refused: image_min must not exceed image_max.`,
   `Refused: invalid channel descriptor field or range.`.

3. **Add a draft route (`posting_route_set`).**
   Required: `route_id` (`1..64`), `channel` (`1..16`), `brand` (`0..8`), `kind_mask` (`0..15`), `enabled` (`bool`),
   `lang` (2 lowercase letters). Optional: `lead_s` (`u32`), `flags` (`0..7`).
   Example: `{"route_id":1,"channel":1,"brand":1,"kind_mask":15,"enabled":true,"lang":"en","lead_s":86400,"flags":0}`.
   Refusal: `Refused: invalid route arguments; lang must be 2 lowercase ASCII letters.`.
   A route with `kind_mask` 0 matches no calendar event. Use it to switch a channel on for `compose` posts only: the
   switch needs an enabled route, and this one drafts nothing.
   **The first real channel is switched on this way:** every route of the channel has `kind_mask` 0, and only `compose` posts
   that name no event go out. Posts of events that move, change their name or are hidden still have open tasks, so no route of a
   real channel gets another `kind_mask` before these are done. `posting_setup_show` with `{"section":"all"}` must say `mask=0`
   for each route of the channel. Example: `{"route_id":1,"channel":1,"brand":0,"kind_mask":0,"enabled":true,"lang":"en"}`.
   Set the destination in step 4 with `route_id` 0: a route with `kind_mask` 0 matches no post, so ids set on it are never used.
   The answer says what follows: `23 new drafts are written in the next seconds.` The setting itself writes none, so
   `waiting` may still say `drafts_soon count=23`; ask again after a few seconds. A form, a time zone, a channel and the
   planning window answer in the same way, for example `23 drafts are written anew in the next seconds.`

4. **Set far-side destination ids (`posting_route_ids_set`).**
   Arguments: `route_id` (`0` for channel default, or `1..64`), `channel` (`1..16`),
   `destinations` (`0..4` objects of `kind` `1..8` and printable ASCII `value` `1..64` B).
   Kinds: `1` chat, `2` page, `3` account, `4` location, `5` member, `6` channel, `7` user, `8` other.
   Example: `{"route_id":0,"channel":1,"destinations":[{"kind":1,"value":"-1001234567890"}]}`. This is the channel's main place, and
   every `compose` post goes there, unless a route with the same brand and language, whose `kind_mask` contains the value 1, has its
   own ids. Give a route its own ids only when its events shall go to another place.
   **See that it worked:** the line `place:` in `posting_show` of the first post must say `goes to the channel's main place`. If it
   says `goes to nowhere yet`, set the ids with `route_id` 0. An approval given before that says it as its first sentence, and the
   post stands in `alerts` and `waiting` with `action=route_ids_set route_id=0 channel=<n>` until the ids are there. The approval then
   still holds, and the post goes out once at its time, unless the same call sets the address of the button (kind 8) and the post has an
   event: that approval did not cover the button, so call `edit` and `approve` again.
   **The first destination can send posts, so read the answer.** While the channel is on, it names every approved post that waited only for the place, with its time and
   the call that stops it; one whose time has come stands there with `at once` and goes out within seconds. On a channel that is switched off the same list
   says `once the channel is switched on with switch_set`. Another place than before sends nothing: the posts need a new approval. Ids on a route whose `kind_mask` is 0 count for no post. See "A post without a
   destination" for what happens when the time passes first.
   Give a Telegram channel as its number, never as `@name`: with a name, a live message cannot be edited or withdrawn.
   The number of a private channel starts with `-100`. Copy the link of one of its messages,
   `https://t.me/c/<number>/<message>`: the id is `-100` followed by `<number>`. No token is needed for this.
   A page (kind `2`) must be its number. An account, a location and a user (kinds `3`, `4`, `7`) may hold only letters, digits,
   `-` and `_`: give the bare number, without `accounts/` or `locations/` before it.
   Refusal: `Refused: destinations must hold 0..4 {kind:1..8, value:1..64 printable ASCII}.`.
   **Do not change or remove the destination while a post of the channel is online or its answer is open** (a `waiting` row that asks
   whether the message is there): Simple then cannot correct or delete the message, and it does not keep a number that you give with
   `posting_resolve`. If it has happened, set the old destination again and then call `posting_resolve`.
   **Write down the old destination before you change it.** Simple shows only the last four characters of its number. Messages that are online stay at the old place, and a
   person has to change or delete them there by hand. If it was not written down, look it up on the platform itself: its list of the
   channels, pages or locations that the account manages, or the link of an old message.

   **Google event button (`gbp`, kind `8`).** An approval covers the button's address and `show` prints it. After a change
   of this id every approved post of the channel needs a new approval, and a live post gets an alert with both addresses.
   Without the id there is no button. The value is the address the event pages stand under, ending in `/`, for
   example `https://www.example.test/events/`. The button is that value, the event's slug, `/`.
   No slug, or a value that is not such an address (no user part, `?` or `#`), refuses the post as content missing.

5. **Set the public HTTPS image base (`posting_image_base_set`).**
   Arguments: `base_url` (`""` to clear, or printable `https://` URL of `9..256` B).
   Example: `{"base_url":"https://media.example.test/events"}`.
   Refusal: `Refused: base_url must be empty or a printable https:// URL (9 to 256 bytes).`.

6. **Set editorial limits (`posting_limits_set`) and rules (`posting_rule_set`).**
   `posting_limits_set` needs at least one of `missed_limit_s` (`60..604800`) or `planning_window_days` (`1..365`).
   Example: `{"missed_limit_s":3600,"planning_window_days":30}`.
   Refusal: `Refused: provide missed_limit_s (60..604800) or planning_window_days (1..365).`.
   `posting_rule_set` takes `kind` in `zone`, `cadence`, `quiet_date_add`, `quiet_date_remove`, `term_add`,
   `term_remove`, `slot_set`, `slot_remove`, `week_batch_add`, `week_batch_remove`, `route_story`, `route_form`, `image_form`,
   `test_account`, `notices`.
   For `term_add` and the channel's `forbid_prices` flag, text is read as a person reads it (`text_rules`): narrow and other
   Unicode spaces (such as U+00A0, U+2009, U+202F) and unseen signs (such as U+200B, U+200C, U+200D outside emoji, U+2060,
   U+FEFF, U+00AD) count as either nothing or one space, while runs of spaces, tabs, and a single line break count as one space.
   With `forbid_prices` on, amounts of up to 9 digits (including trailing `.-`, `,-`, `.–`, `,–`) beside `€`, `$`, `£`, `EUR`,
   `USD`, `GBP`, `euro`, `euros`, `евро`, `евра`, `dollar`, `dollars`, `долар`, `долара`, `BGN`, `lv`, `lv.`, `лв`, `лв.`,
   `лев`, or `лева` (including ranges and lists such as `20-30 лв`, `20/30 €`, `20 or 30 euro`, `lv.20`, `лв.20`, `US$ 20`,
   `€20pp`, `$20k`), lines starting with `Entry:` or `Вход:` that carry a number other than a clock time (`22:00`, `22:00 ч.`,
   `22.00 h`, `22.00 ч`, `22 h`, `22h`, `22 ч`, `22 ч.`, hours `0..24`), date (`3.12`, `3.12.2027`, `31 December`, `31 Dec`,
   `December 31`, `31 декември`, `1 януари 2027`), or age (`18+`), and the phrases `free entry`, `free entrance`,
   `вход свободен`, `свободен вход`, `безплатен вход`, `входът е свободен`, and `входът е безплатен` are refused; `€`, `$`,
   and `£` match regardless of what follows the number, word currencies (`euro`, `euros`, `евро`, `евра`, `dollar`, `dollars`,
   `долар`, `долара`, `лев`, `лева`) need a separator before a following number, `$` without a number stays allowed, and
   numbers above 9 digits are treated as phone numbers or identifiers. When `posting_compose`, `posting_approve`, or
   `posting_approve_period` refuses text for a term or price, the reply quotes what was found (via `text_rules_quote`) and
   names `posting_rule_set with kind term_remove` for terms; if there is no room, it falls back to the short sentence.
   Adding a restricted term (`term_add`) or turning `forbid_prices` on for a channel also holds already-approved and
   planned posts whose text today's rules refuse: `schedule` refuses to hand them over at send time (and marks them
   missed once their event begins), and `drafting` ends their approval as stale (reason 4, rule changed) on the next
   ticks (4 posts per tick) and after a restart. A correction of a live message ends the same way while the online
   message stays. Posts that are being sent are left alone until their answer arrives, online posts stay online, and
   deletions and withdrawals are never held. Removing the word does not release a stale post; a person approves again
   (or edits and approves). `waiting`, `alerts`, `show`, and pages quote the offending text fresh via
   `text_rules_quote` (and drop the quote if the rule no longer matches), naming `change the event name in the calendar`
   first when the event title holds the banned word. The reply to `term_add` and turning `forbid_prices` on adds
   `Held by it:` and `Online with it:` lines when any posts are affected.
   `route_form` sets how the drafts of one route look; the answer says it in words, and `setup_show` names it under the route
   (`as before` without one). `parts` take `title`, `date`, `short`, `full`, `lineup`, `dress`, `prices`; `date_style` is `short` or `long`; parts need `title` or `date`;
   `lang_two`, `text_max_chars` and `variants` are optional (a length is 0 or at least 80, with two languages 167). More pictures or a longer text than the channel takes are refused.
   Example form: `{"kind":"route_form","route_id":1,"channel":1,"parts":["title","date"],"date_style":"short","image_max":1,`
   `"variants":["square"]}`. `{"kind":"route_form","route_id":1,"channel":1,"enabled":false}` removes it.
   `image_form` sets the picture prefix of a channel: `{"kind":"image_form","channel":1,"prefix":"as=jpeg/"}`; `""` clears it.
   Viber looks at the ending of the address. `jpeg/*.jpeg` changes it: `*` is the path of the picture, so `poster/one.webp` goes out as
   `jpeg/poster/one.webp.jpeg`. First make sure that the picture host answers there with a JPEG; Simple does not look. Any other `*` is refused.
   Without a prefix, Telegram and Google take only `.jpg`, `.jpeg` and `.png`, Facebook also `.gif`, `.bmp` and `.tiff`, and Instagram only
   `.jpg` and `.jpeg`: a `.webp` is refused before the approval. An address without a known ending passes, and `show` says so.
   `test_account` says which bot a Telegram channel posts with: `{"kind":"test_account","channel":1,"enabled":true}` is the test bot
   (`TELEGRAM_BOT_TOKEN_TEST`), `false` the live bot (`TELEGRAM_BOT_TOKEN`). Without this setting it is the live bot. A missing key is never
   replaced by the other one: nothing goes out, and the channel stops as `not configured`. `setup_show` has `account=TEST`, `waiting` and
   `where` have `bot=TEST`, and `show` and the answer of `approve` end the place with `with the TEST bot`; the live bot is not named. A channel that is
   worked by hand names no bot there: a person puts the post up.
   Two channels, one for each bot, are the usual way: the test bot in a test chat, the live bot in the real one. To change the bot of one
   channel: switch the channel off, save the key of the new bot on the key page, add that bot to the chat as an administrator, set
   `test_account`, approve the posts again, switch the channel on. The setting is refused while posts of the channel wait for their time, are being
   sent, have a lost answer, or are online before their event: one bot cannot change or delete the messages of another. The answer names
   the first of these posts; withdraw it, or wait until the event has begun (a post without an event
   counts until it is withdrawn). A post approved for one bot needs a new approval for the other, and
   `approve` refuses a `content_hash` that was shown before the change: call `show` again. **Before the server goes back to a build from
   before this setting, switch every channel with `account=TEST` off:** that build does not know the mark and would post with the live bot. The live
   bot, the test bot and the staff bot must be three bots: the key page refuses the same bot twice, and of two equal ones in the
   credentials file only the first of live, test, staff gets its key.
   `notices` is about the messages that tell people of open alerts in a private Telegram group of the staff. **They are off until
   an owner switches them on.** First make a bot of its own, add it to the group and enter its key as `TELEGRAM_STAFF_BOT_TOKEN`;
   then `{"kind":"notices","chat":"-1001234567890","enabled":true}` with the number of the group. A group in which posts go out is
   refused, and every channel destination that is a chat must be given as its number. Simple cannot see who is in the group.
   Switching on, and every other chat, first sends one message without any content of the club. Only when it arrived in a private
   group do the messages about alerts begin. With any other answer, or none, they switch themselves off and `alerts` shows `staff_bot`;
   `{"kind":"notices"}` says why. A group that Telegram moved gets a new number, which is shown there and never followed by itself: set
   it with `chat` and switch on again. The key page refuses the token of the bot that posts. If the credentials file holds one token for
   both, the server starts and posts, but the staff bot gets no key: its next message, also the first one, stays unsent, the messages
   switch themselves off, and `alerts` says that the staff group needs a bot of its own.
   `{"kind":"notices","enabled":false}` stops it at once. A message whose answer is lost is not sent again; the next daily message
   says that one may be missing. `{"kind":"notices"}` shows how the last message ended, the times, what is missing and the text the next message would
   have. `{"kind":"notices","daily":"10:00","quiet_from":"23:00","quiet_to":"09:00"}` sets the times (local, each one alone is
   fine). In the quiet hours nothing goes out, urgent alerts wait too; the same time twice means no quiet hours, and `daily`
   must not lie in them.
   Example story: `{"kind":"route_story","route_id":1,"channel":1,"story":true}`; `route_id` belongs to this kind only.
   Set `zone` before `slot_set` (offsets `-64800..64800`; equal offsets with months `0/0` for a fixed zone).
   Example zone: `{"kind":"zone","std_offset_s":7200,"dst_offset_s":10800,"dst_start_month":3,"dst_start_hour_utc":1,`
   `"dst_end_month":10,"dst_end_hour_utc":1}`.
   Example cadence: `{"kind":"cadence","channel":1,"max_per_day":2,"pref_hour":10,"pref_minute":0,`
   `"quiet_weekdays":0,"order_rank":0,"lead_s":86400}`. Without `quiet_weekdays` (0 = none) or `order_rank` it is refused.
   Refusals: `Refused: invalid timezone rule (months 0/0 with equal offsets, or distinct 1..12).`,
   `Refused: set timezone rule before setting a rule slot.`, `Refused: rule slots table is full.`.

7. **Grant editor and approver rights (`posting_editors_set`, `posting_approvers_set`).**
   Empty lists deny everyone. `role`: `0` none, `1` reader, `2` editor (cap 128). Approver is a separate grant (cap 64).
   Examples: `{"person":2,"role":2}` and `{"person":2,"enabled":true}`.
   Approvals stay valid when a person loses the right to approve or gets a smaller role. The answer names the posts they approved that are
   still to go out: withdraw a post that should not.
   Refusals: `Refused: editors list is full (max 128).`, `Refused: approvers list is full (max 64).`.

8. **Place credentials in the host secrets store (`lib/drv/secrets`).**
   Never pass tokens or keys in any tool argument.
   `posting_keys` (action `keys`, owners only, no arguments) lists each known key: test or live, its state, by which person and when, a
   short fingerprint and whether a previous value is kept, then the address of the page to enter keys, or that there is none for now.
   Open that address only. Never write a key in the chat: a key written in the chat must be replaced at the provider.
   `missing on this server` means that the key was set before and was not there at the last start; the key store may have been lost.
   `not set` can also mean that the key stands only in the server's credentials file.
   The page is served when the credentials file has these four lines, without `_HOSTS` lines (invented values):
   `KEYS_DIR=/srv/example-keys`, `KEYS_PORT=18100`, `KEYS_ORIGIN=https://keys.example.org`, `KEYS_AUDIENCE=0123456789abcdef`.
   `KEYS_DIR` is an existing directory of the server's user, mode exactly 0700, no link, outside `--dir`, and used by one server only.
   A systemd unit that makes it with `StateDirectory=` needs `StateDirectoryMode=0700`; 0750 is refused.
   `KEYS_AUDIENCE` is the audience of the page's own sign-in application, never `ACCESS_AUDIENCE`.
   The page listens on 127.0.0.1 only. A missing or bad line means no page: the journal has one line `no key page: ...` that names
   the line, and the server runs on (`lib/drv/rootkeys/README.md`). A key set there is used before the credentials file's.
   First start with the page: make the directory, put an empty file `keys.new` in it, add the four lines, start the server. It writes an
   empty `keys.book`, removes `keys.new` and says `a new key book was started`. It never starts a book in any other way.
   A `keys.new` beside any `keys.book`, also a damaged one, is removed without effect: make it after the old book is moved away.
   With any of the four lines but no usable `keys.book` (damaged, gone, directory refused, `KEYS_DIR` missing or bad) no key of the page's
   list has a value, **also not one in the credentials file**, so a removed key cannot come back. The posts and the messages that need such a
   key stop; everything else runs. The journal has a line that ends in `also not from the credentials file; ...` and says what to do.
   The page knows an owner from that owner's first connector call on. Before it, the page answers 403: ask for the key list once.
   To repair: stop the server and put the right `keys.book` back (the server's user, mode 0600), or start a new book: move the
   damaged file away, delete the old lines of these keys from the credentials file, make `keys.new`, start, and save each key again.
   A channel that had a post due while its key was missing stays stopped when a new key is saved, as the page says:
   an owner switches it on again (`posting_switch_set`).
   A `keys.book` from a backup brings back the keys of that day, also removed ones: go through the list and remove what does not belong.
   Emergency without the page: take all four lines out and restart; then the credentials file is used alone, also for a key removed on the page.
   Once a key is saved on the page, delete its lines from the credentials file. Removing a key here does not cancel it at the service.
   The codec READMEs do not list OAuth scope strings; each far-side credential must allow the endpoints its codec calls.

| Channel (`service`) | Secret names (`CRED_SECRET`) | Identity fallbacks (`CRED_IDENTITY`) | Permission note in README |
|---|---|---|---|
| `telegram` (1) | `TELEGRAM_BOT_TOKEN`; with the test bot `TELEGRAM_BOT_TOKEN_TEST` | none (uses route id kind `1`) | Not named; must call send/edit/delete |
| `viber` (2) | `VIBER_AUTH_TOKEN` | none (uses route id kind `5`) | Super-admin `member_id`; JPEG only; `.jpg`/`.jpeg` URL; image size not checked |
| `gbp` (3) | `GBP_CLIENT_ID`, `GBP_CLIENT_SECRET`, `GBP_REFRESH_TOKEN` | `GBP_ACCOUNT_ID`, `GBP_LOCATION_ID` | Not named; must call localPosts + refresh |
| `facebook` (4) | `FACEBOOK_PAGE_TOKEN` | `FACEBOOK_PAGE_ID` | Not named; Page token for feed/photos/delete |
| `instagram` (5) | `IG_ACCESS_TOKEN` | `IG_USER_ID` | Not named; must call media/media_publish |

Google (3) needs two more things. Each of its three keys has a host line `oauth2.googleapis.com`, and one line lets the fetched
token pass on: `GBP_TAKEN_HOSTS=oauth2.googleapis.com,mybusiness.googleapis.com`. Without that line the token is fetched and no
post leaves. An account or place number may stand in the credentials file as well as in the channel's addresses: a number is not taken
for a leaked key. Posts and reviews use the same `GBP_*` keys; they must come from a Google account that may do both.

The API demands a registered webhook. Simple serves none. The owner registers one once, by hand, at an HTTPS
address outside Simple that the owner controls and that answers 200; nothing Simple needs arrives there.

9. **Optional watch policy (`posting_watch_set`).**
   Arguments: `first_delay_s` (`60..86400`, default `600`), `repeat_s` (`300..604800`, default `21600`),
   `watch_days` (`1..90`, default `14`), or a single-publication override with `channel`, `pub_id` (32 hex), `until_utc`.
   Example: `{"first_delay_s":600,"repeat_s":21600,"watch_days":14}`.

10. **Stop the old publisher, confirm, then switch on (`posting_switch_set`).**
    Disable the old publisher for this channel first and verify no new post leaves from it.
    Before the channel is switched on, check on the platform that the bot or the account may edit and delete messages there. On
    Telegram these are two rights of the bot as an administrator of the channel. Without them the first post goes out all the same, and
    only a correction or a withdrawal shows that they are missing.
    Example: `{"channel":1,"enabled":true,"old_publisher_stopped":true}`.
    **When something would go out by itself then, the call switches nothing on.** It answers with the list of these posts, corrections and
    deletions, each with its time and what it still waits for, and with a code: `leaves="<code>"`. What goes out `at once` stands first; `as soon as
    it can` means that its time has passed, or that it has none yet, and it only waits for what the line names. Show the list to the person who
    asked. After their yes make the same call again with `leaves` and that code. A list of more than 16 lines has pages: `from=17` shows
    the next one, and the code stands on the last page only. When the list changed in between (another post,
    text, place or cause, or a time that has come), the code does not fit any more and the new list is the answer. The code of one owner serves
    the other. When nothing would go out, one call is enough. A channel that is on already answers `Channel 1 is on already`.
    Refusals if a prerequisite is missing:
    - No descriptor: `Refused: channel descriptor is not set.`
    - Not API or service outside `1..8`: `Refused: publish switch requires an API channel with service 1..8.`
    - Channel disabled: `Refused: channel must be enabled before turning the publish switch on.`
    - No enabled route: `Refused: channel needs an enabled route before turning the publish switch on.`
    - No far-side ids, or only on a route that no post uses (`kind_mask` 0, or switched off):
      `Refused: channel needs far-side ids before turning the publish switch on. Set them with route_ids_set, route_id 0.`
    - Old publisher not confirmed: `Refused: confirm old_publisher_stopped=true before turning the publish switch on.`
    Inspect state with `posting_setup_show` (`{"section":"all"}`) and `posting_chan_setup_show` (`{"channel":1}`).

**Switching off:** call `posting_switch_set` with `{"channel":1,"enabled":false}`.
Active owners may always switch off.
A channel that is disabled, set to be worked by hand or by the desk, or given another service (`posting_channel_set`,
`posting_channel_desc_set`) is switched off with it, and the answer says so. A new destination does not switch off, but every post that waits
needs a new approval then. So `posting_switch_set` is the only call after which a channel sends, and it shows the list first.
Sends stop on the next tick; due publications stay waiting with reason `switch_off`. They stand in `posting_waiting` and are
counted by `posting_status` (`held=N (waits, the channel is switched off)`). There is no alert at first, because a person did it.
Once a post has waited longer than `missed_limit_s` after its time, or its event has begun, it does not go out any more, and `posting_alerts`
has one line for the channel: `alert kind=posts_held channel=1 severity=info count=2 reason=2 approved posts are too late to go out by now,
because the channel is switched off action=waiting do=look at waiting and withdraw what is no longer wanted; ...`. What to do: call
`posting_withdraw` for each post that nobody wants any more. To send one after all, switch the channel on, wait a minute, then call
`posting_schedule` for it with a new time. The line goes when each of these posts is withdrawn or planned again; after switching on,
`kind=posts_not_sent` stands in its place until then. A disabled channel has the same line with `because the channel is disabled`; once it is
enabled again, each of its posts has a `post_missed` row.

**What the rows of `alerts` say while a channel is closed** (disabled, switched off, or its key missing): the step stands first, and
what is closed stands behind it: `do=<step>; at the end switch publishing on with switch_set, until then nothing goes out there`. Two
closed things are joined with ` and `. While a post of the channel would leave by itself once it is opened and has an open
`week_changed` row, no row names the switch. A row says `nothing goes out there yet, and post <id> has to be read before it does: see
its row`, and a row whose point is the switch (also a row of `waiting`) says `first read post <id> with show: ...; then <what is
closed>`. The `week_changed` row of an approved or planned post says `call withdraw, then edit, approve and schedule` if its text is now
wrong: `edit` refuses an approved post.
A call that has left finishes and settles normally (`live`, `failed`, or `unknown`). A new post whose call is started but still waits to leave does
not leave: Simple looks at the switch once more at the last moment and puts the post back to the others that wait. A correction or a deletion whose
call has started still goes, so a message that is online comes down.
The same last look holds a post that is later than `missed_limit_s` by then, or whose day was made quiet after it was due. Such a post is not put
back: it ends as not sent. When its day became quiet while the channel was held, the line in `posting_alerts` says so before the channel runs again
(`1 approved post does not go out, also when the channel runs again: today became a quiet day`), and its row in `posting_waiting` names the step.
Afterwards it has a row in `posting_alerts` and in `posting_waiting` that says why (`state=failed action=show reason=not sent: ...`). A disabled channel holds a
post like a switched off one.
The switch holds back everything whose call has not started: new posts, corrections and deletions. So a message that is withdrawn while the
channel is off stays online until the channel is on again. The answer to `posting_withdraw` says so, `posting_waiting` and `posting_alerts`
name it (`the message is still online, its deletion waits: the channel is switched off`), and `held=` counts it. If it must go at once,
delete it by hand and then call `posting_resolve` with the `pub_id` of the row and the outcome `not_online`: both rows go. Once the
channel is on again it is still asked one time. It answers that the message is gone, and nothing more follows (on Facebook an alert can come
once, see below); if the message was still there after all, it is deleted then. The same rows stand there when a channel is stopped, and while
a channel wants a pause after too many calls (`the channel asked for a pause`): then Simple deletes the message by itself after the pause.
A new post that is withdrawn while the channel is off is not sent later either; `held=` counts it until the channel is on again, and then it
ends as `failed`.
Use this switch to stop a channel for a while, `posting_switch_set` with `"enabled":false`: what waits goes on when the channel is on again.
**Changing a running channel to manual or desk is for good:** what waited then becomes work for a person, and Simple does not take it up again
when the channel is back at the API. See "A channel set to be worked by hand" below.
On `listing` channels (`outcome_class = 1`), read-only `CHECK` calls for `unknown` items still run while switched off.
Resolve every `in_flight` and `unknown` publication before re-enabling the old publisher.

**Switching on again** sends at once, within seconds, all that waited: new posts whose time came, corrections and deletions. The call
shows them first and asks for the code of the list, see step 10. Before it:
1. Call `posting_status`, and when it says `held=N`, call `posting_waiting` and read the rows of the channel on every page.
   A deletion that waits has a row too, with the words `its deletion waits`.
2. Withdraw each post that should no longer go out. What was approved before the switch needs no second approval.
3. Was a message deleted by hand in the meantime? A deletion that still waits asks the channel once, hears that the message is gone, and
   ends; on Facebook an alert comes once although nothing is online (see "A refused deletion"). A correction for a message that is
   gone is refused by the channel, and `posting_alerts` then says what to do. Simple never sends it as a second post by itself.
4. Call `posting_switch_set` with `{"channel":1,"enabled":true,"old_publisher_stopped":true}`, read the list, and call it again with the
   code. After a minute call `posting_waiting` and
   `posting_alerts` once more.
A new post that is later than `missed_limit_s` is not sent then, as described below.

**When a channel stopped itself:** a missing key, a refused key or five failures in a row stop a channel. `posting_alerts`
then shows `channel_halted` with the step in `do=...`, and `posting_status` shows `halted=yes`, the reason and how many
posts wait.
1. Remove the cause, as `do=...` says:

   | Reason | The platform's answer | What to do |
   |---|---|---|
   | `not configured` | none, no key is stored | Put the key in place |
   | `the key is wrong or has expired` | 401; on Telegram also 404 | Put the right key in place |
   | `no right to post there` | 403 | Give the bot or the account the right to post; on Telegram: administrator of the channel |
   | `the key, the channel's number or the right to post was refused` | 400 | Check all three; the right to post is, on Telegram, that the bot is an administrator of the channel |
   | `repeated failure` | five failures in a row | Look at the last failure in `posting_status` |

2. Withdraw the waiting posts that should no longer go out.
3. Call `posting_switch_set` with `enabled` `true` again, also when the switch already reads on. The answer says why the
   channel was stopped and that it runs again.
Posts that waited go out then, one at a time and with the channel's `min_gap_s` between two new posts. A new post whose time
passed longer ago than `missed_limit_s` (6 hours when unset) is not sent: `posting_show` gives `state=failed, not sent: its
time passed too long ago; to send it, schedule it again`. Edits and deletes always go out, however late.
If one post stops the channel each time (the alert names it with `post_id=...`), withdraw it, or change it. A post the full
queue could not take stays `due` and goes out when there is room. If the cause is still there, the channel stops
again with a new alert. Nothing else starts it: no restart and no waiting. A post with an unknown outcome is not repeated.
When the Google location holds more than 100 posts, Simple cannot tell whether a post with an unknown outcome is online: delete
the posts of ended events there until at most 100 are left, and look there yourself for the post in question.

Checked against: `systems/posting/editorial/posting_setup/README.md`, `posting_setup_chan.c`, `posting_setup_limits.c`,
`posting_setup_rules.c`, `posting_setup_table.c`, `systems/posting/channels/chan_setup/README.md`,
`chan_setup_actions.c`, `chan_setup_table.c`, `systems/posting/editorial/catalog/editorial_inputs.h`,
`systems/posting/channels/{telegram,viber,gbp,facebook,instagram}/README.md`, `systems/posting/channels/chan_sync/README.md`.

## 3. Daily work

All daily actions belong to family `posting` and require `CALL_CALLER_PERSON` (`1`) with `person != 0`.
Service callers (`2`) and log mode (`3`) are refused. Every call writes one metadata-only `editorial.posting_audited`.
Post text and event text are always treated as data and never parsed as commands.

| Action (tool) | Right | Arguments | What it does |
|---|---|---|---|
| `waiting` (`posting_waiting`) | reader (`1+`) | `offset?` (`0..6144`), `limit?` (`1..16`) | Drafts, stale, failed, unknown, waiting pubs; upcoming events first (see "Long lists") |
| `show` (`posting_show`) | reader (`1+`) | `post_id` (32 hex) | Metadata, `content_hash`, `button` address, `text_blob` ref, images, cuts, pubs, then the post text after a `text:` line |
| `edit` (`posting_edit`) | editor (`2`) | `post_id`, `text` or `text_blob: {hash, bytes}`, `images?` (0..4), `events?` (0..8, with `text` only) | Creates next revision from inline text or a blob. A tab becomes a space and CR LF a line break, and the answer then shows the text as stored; any other sign nobody can see is refused with its place |
| `approve` (`posting_approve`) | approver | `post_id`, `content_hash` (64 hex) | Approves the exact hash `show` prints; checks the event, cuts and rules |
| `approve_period` (`posting_approve_period`) | approver | `from_utc`, `to_utc`, `items` (<= 64) | Approves listed pairs; refuses blind approval |
| `reject` (`posting_reject`) | editor (`2`) | `post_id`, `reason_code?` (`1..4`), `note?` (<= 512 B) | Rejects draft with reason `1..4` |
| `withdraw` (`posting_withdraw`) | editor (`2`) | `post_id`, `reason_code?` (`1..4`), `note?` (<= 512 B) | Withdraws a post (`1..4`); a rejected one only while a message of it is online, may be online or is being sent |
| `resolve` (`posting_resolve`) | approver | `pub_id` (32 hex), `outcome?` (`online`, `send_again`, `not_online`), `message?`, `url?` | Settles a post whose answer from the channel was lost (see "When the channel's answer was lost"), or a refused correction made by hand |
| `schedule` (`posting_schedule`) | editor (`2`) | `post_id`, `at?` or `due_utc?` | Plans an approved post or moves a planned one (see "When a post goes out") |
| `where` (`posting_where`) | reader (`1+`) | `event_id` (32 hex) | Lists channels, post states, pub states, and live links for one event |
| `alerts` (`posting_alerts`) | reader (`1+`) | `offset?` (`0..6144`), `limit?` (`1..16`) | Open alerts with kind, subject, reason, times, action; upcoming events first (see "Long lists") |
| `waiting_all` (`posting_waiting_all`) | reader (`1+`) | none | Inline summary of waiting items by group and open desk stops |
| `clear` (`posting_clear`) | approver | `site_id` (alias `site`) `1..65535`, `stop_reason` (alias `reason`) `1..11` | Closes the open desk stop for that site and reason and answers `Cleared stop site_id=<n> reason=<n>` |
| `compose` (`posting_compose`) | editor (`2`) | `key`, `channel`, `lang`, `brand`, `start_utc`, `text`, optional `image_url` and `events`; or `post_id` and `image_url` | A draft tied to no event, or a new picture for it |

### A post a person writes (`compose`)

Use it for a message that no single calendar event makes, for example a weekly round-up, with or without one picture.

- `key`: 1 to 64 bytes of `a-z`, `0-9` and `-`, the name of this message, for example `week-2030-01-07`.
- `channel` `1..16`, `brand` `1..8`, `lang` two lowercase letters, `text` 1 to 8,192 bytes of UTF-8.
  A tab becomes a space and CR LF a line break; the answer then shows the text as stored. Any other sign that nobody can see
  (a zero-width space, a line break of another kind, ...) is refused, and the answer names its place.
- `start_utc`: the time the message is about in UTC seconds, `1..7258031999`; for a round-up, the first day of the week.
  The form of `schedule` without a time plans nothing after it, and `approve_period` and the weekly batch count the post by it.
- `events` (optional): up to 8 event ids (32 hex digits) of the calendar, for the nights that the text names OUTSIDE the seven days from
  `start_utc`. The nights inside these days are followed anyway. See "Which events hold a hand-written post".

Example: `{"key":"week-2030-01-07","channel":1,"lang":"en","brand":1,"start_utc":1893974400,"text":"This week: ..."}`.

**Which events hold a hand-written post.** The approval covers the public events of the seven days from `start_utc` and the events named in
`events`. When one of them moves, ends at another time, gets another name, is cancelled, hidden or removed after the approval, the post is
held until it is approved again. `show` names them in its `week:` line. A night that the text names and that is neither in these seven days
nor in the list is not followed: `compose`, `edit` and `show` ask for it when they find its day in the text. They check at most 8 different
days and say so when the text has more dates.
`edit` with `events` replaces the whole list, `[]` empties it, without `events` it stays. Only a public event that is not over can be
named, and only for a post without an event of its own. While a named event is hidden or was removed, the post cannot be approved: publish
the event, or call `edit` with a list without it. A cancelled event can be named: check that the text says so.
A named event that is over does not stop the approval, and a post whose named events are simply over goes out. When such an event is moved out
of the past, cancelled, hidden or removed after the approval, the post is held. A new name, or another time in the past, holds nothing then.
There are 32 places for lists. A post keeps its place while it is a draft with an event that is not over, and from its approval until it
is online, withdrawn or rejected, whatever happens to its events. At most 32 hand-written posts are watched too, with or without a list: each
one, also when it is online, until its seven days and its named events are over. While 32 are watched, or no place for a list is free, a list
for another post is refused. Then write the post without `events` (in an edit: `events` as `[]`) and look after its events yourself, or wait
until the week and the named events of a watched post are over. Withdraw only a post that is not out yet: withdrawing one that is online takes
its message down. A place that is free keeps its list until another post needs it. Then `show` no longer names the events, and `edit` and
`approve` of the post without a place ask for `events` again (a new list, or `[]`). They do not ask when all its events were over and nothing in
the past of the calendar changed since; when something there does change, an approved post of this kind is held, whichever event it was.
A list of a post that is online is given away too when the place is needed, after those of withdrawn and rejected posts: `alerts` then says nothing more about its named events.
Dates that are read: `31.12`, `31/12`, `31 December`, `December 31`, `31 декември`, `31. Dezember`, two joined ones (`28.12-31.12`, `28.12/31.12`)
and days before or after one month (`30-31.12`, `30./31.12.`, `30 and 31 December`, `January 9 and 10`). Not read: `2030-12-31`, days without
a month, week days, `30 and 31.12` (only the 31st), and a second day after the month when a word follows it (`January 9 and 10 at the bar`: only the 9th).

To get a draft text for a weekly round-up from the calendar without storing, planning or sending anything, call
`compose` with `week` (`YYYY-MM-DD`, the first of seven nights), `channel`, `lang` (`en` or `bg`), and optional
`brand`, `links` (default `true`) and `with_picture` (default `false`). It lists events of the week left out of the
text (up to 16), notes when the 128-event table could not keep all calendar records, checks the club's text rules and
prints the proposed text last under `text:`; edit it as needed and call `compose` with `key`, `channel`, `lang`,
`brand`, `start_utc` and `text` to save it.

The answer gives the post id. Then call `show`, `approve` with the `content_hash` shown, and `schedule`. The post has the
start its author gave; when the channel's rhythm finds no time before it, `schedule` asks for `at`.
One key makes one post for a brand, channel and language, for good. To change the text, use `edit`, not a new key:
a new key is a new post and is sent as well.

The post goes to the channel's default destination (`posting_route_ids_set` with `route_id` 0), unless a route with the
same brand and language, whose `kind_mask` contains the value 1 (kind 0), has its own ids. `show` (`place:`) and the answer of
`approve` say which of the two it is.

A composed draft stays as it is when calendar events arrive or a route is switched on. Switching off a route or a
channel makes an unapproved draft stale when no enabled route fits it. `waiting` shows it as `state=stale action=edit`
and `show` as `state: stale`. `approve` refuses it and names `edit`; `edit` with the text makes it a draft again. An approved or
scheduled post stays as it is, unless it would now go to another place (see "What an approval covers").

A second `edit` replaces the text a person wrote before it. Its answer gives that text back under `old text:`, with the person's
number and when they wrote it, so nobody's words are lost unseen; to keep them, call `edit` with them again. The time is left out
when the text was approved, rejected or withdrawn since. `show` prints `written: by person <n> on <date and time>` for a waiting text of a person.

### The weekly post with a picture

Put the finished poster in the picture folder (the `image_base` of `posting_setup`) under a new file name. A picture never changes
behind an address: another picture is always another address.
On a channel that asks the picture store, a new file under an old address holds the post: use `edit`, then approve and schedule it again.

1. "Make this week's post with this picture." Call `compose` with the arguments above and
   `"image_url":"https://media.example.test/poster/week-2030-01-07.jpg"`. Nothing fetches the picture, so open the address and look at it.
2. "Show it and approve it." Call `show`, then `approve` with the `content_hash` shown, then `schedule`.
3. "Use this other picture." Call `compose` with only `{"post_id":"...","image_url":"https://media.example.test/poster/week-2030-01-07b.jpg"}`.
   An approved or scheduled post is then not sent. Call `edit` with its text, `approve` and `schedule` again.

The answer to step 3 on an approved post:

```
The picture is replaced and the old approval no longer holds, so nothing will be sent.
post: 0123456789abcdef0123456789abcdef
picture: https://media.example.test/poster/week-2030-01-07b.jpg
next: open this address once and look at the picture; then use edit with the same text, approve it and schedule it again
```

Posts with one key (for example one for Telegram and one for Viber) share the picture. A new picture reaches all of them: the answer
names each post and what it needs, and each approved one needs a new approval. `compose` with a used key and a different picture is
refused; with the same picture it works.

A post that is live, being sent, waiting for a person to post it, rejected or withdrawn is not changed, and the answer says so.
The address is `https://`, at most 256 bytes, inside the folder, ends in `.jpg`, `.jpeg` or `.png` (any letter case) and has no
`?`, `#`, `%`, backslash or `..`. A channel that takes only JPEG refuses `.png`. With a picture the channel's `caption_max_chars`
limits the text, without one its `text_max_chars`. One post takes one picture.
`compose` and `edit` refuse a longer text and say how many characters are over; Telegram counts an emoji as 2, the other
channels as 1.

No post goes out without a text. A text that is missing, or holds only spaces, line breaks or characters nobody can see, is
refused by `compose` and `edit`. A draft without a text, for example one written from an event that gives no words, waits with
the step `edit` in `waiting`, `alerts` and `show`, and `approve` refuses it; one approved earlier is not sent. `edit` with the
whole text mends it. Like any draft nobody approved, it closes when its event begins.

One case goes out without a text, by the owner's choice: a channel that sends the event's title, date and button as its own
fields (Google event posts) whose route's form has an empty `parts` list. `show` says so. `route_form` takes an empty list only
for such a channel.

`reject` `reason_code`: `1` declined, `2` quiet day, `3` term, `4` cadence. `withdraw` `reason_code`: `1` person, `2` removed, `3` cancelled, `4` superseded.
After `withdraw` of a live Telegram post, `show` still says `state=live` on its publication line: look at the channel.
No `unschedule` action exists. Use `withdraw` to stop a scheduled post or `schedule` to move its time.
`waiting`, `where` and `alerts` rows of a post end with its channel, event date and event title.

### When a post goes out (`schedule`)

Approving a post plans nothing, except on a channel with the weekly batch (see below). A person calls `schedule`, in one
of these forms:

| Call | When the post goes out |
|---|---|
| `{"post_id":"..."}` | The time of the channel's rhythm: lead, preferred hour, quiet days and daily limit (`rule_set`, kind `cadence`) |
| `{"post_id":"...","at":"2030-01-07 18:00"}` | That time on the venue's clock |
| `{"post_id":"...","at":"now"}` | Right away; also the way to send a post that was approved after its time |
| `{"post_id":"...","due_utc":1893974400}` | That UTC second, also on a quiet or full day; refused after the event's start and when it passed longer ago than `missed_limit_s` |

The answer names the week day, the date and the time of the venue, the UTC second, and how to change or stop it. Example:
`This post goes out on channel 1: Monday, 7 January 2030 at 18:00 venue time (due_utc 1894032000).`
It says `goes out on` only when the post goes out as things stand. When the channel key is not known, it says
`is planned for ...; it is not known whether the key is there.` When the post stays (channel stopped, switched off,
disabled, quiet day, no place, too long, missing key, pause too late, or at the desk), it says
`is planned for ..., but as things stand it will not go out: <reason>` with the same reason as `show`, `where`,
`waiting`, and the row (`leaves` is then empty and `leaves_words` holds the reason).

The first three forms are refused, with the cause and the nearest time that works, when the time is over, is after the
event's start, is on a quiet day, or is on a day that already has the channel's daily limit of posts. Planned and sent posts
count; failed ones and ones that missed their time do not. An owner can change the limit in the channel's rhythm. On a day
when the clocks change, an hour that does not exist or comes twice is refused and the answer gives both choices as `due_utc`.
They also need the venue's time zone (`rule_set`, kind `zone`), and the form without a time needs a rhythm.
A day that becomes quiet after a post got its time holds that post: it does not go out on that day and has a row in `waiting`. Withdraw it,
schedule it for a day that is not quiet, or take the quiet day back. A time given with `due_utc` after the day became quiet is kept.
A post that is `due` already, such as one approved without a time or one that waits for a disabled channel, does not go out on that day either.
When its turn comes it ends as not sent, `its day was made a quiet day while it waited to leave`, with a row in `alerts` and in `waiting`: call
`withdraw`, `edit`, `approve` and `schedule` to send it another day. If the quiet day is taken back before that, it goes out. The answer to
the call that makes the day quiet names each such post.
A post written by hand without an event has no event's start: `at` and `due_utc` plan it for any later time, also after the time
it was written for, as a late notice. Quiet days and the daily limit still hold for `at`. The form without a time counts back
from that time and is refused after it.

**The weekly post without an event:** always plan it with `at`, day and hour. With `lead_s` 0 in the channel's rhythm, `schedule` without a
time takes the day of the call: planned on Friday, it goes out on Friday. Read the day and the hour in the answer.
To replace a wrong picture on the same day: `withdraw`, `edit` with the new picture, `approve`, `schedule` with `at`. The message taken
down still counts for the day it was planned for, so the rhythm needs `max_per_day` 2. With 1, `at` and `now` are refused that
day (`already has 1 post on ...`), and only `due_utc` works. A post that never left does not count.

**Approved too late:** when the rhythm's time is over, `schedule` with `post_id` alone plans nothing and says so. The post
goes out only when a person then calls `schedule` with `at`.

**Weekly batch:** with `rule_set`, kind `week_batch_add`, the approved posts of one channel and week wait for each other:

- They are planned together, by the channel's rhythm, when the last draft of that week is approved or withdrawn.
- A correction of a post that is live is not part of this: a waiting or stale correction holds up no other post, and an approved
  one changes the post at once. On a channel that cannot change a post, the new text holds up nothing while the
  old post is online; after `withdraw` it is a new post and waits like any other.
- The latest time is the start of the week's first event minus the channel's lead. A post approved before it goes out then,
  unless its event has started, the day is quiet or full, or the channel has no rhythm. Such a post stays approved and
  unplanned, and the alert `week_batch_incomplete` counts it.
- A post approved after the batch gets the next free time of the rhythm before its event. If there is none it stays
  approved and unplanned. It never goes out at once by itself.
- `approve` and `approve_period` say for each post which of these happens, with the day and the time.
- `schedule` without a time leaves a waiting post waiting and says how many are approved and the latest time. With `at` or
  `due_utc` that one post leaves the batch; the others still wait.
- A post that has a planned time keeps it when the rule is switched on or off. A waiting post stays approved when the rule
  is switched off: call `schedule` for it.

A post that was already handed over for sending cannot be planned again, except one that missed its time.
A post that is online cannot be planned again either, also when a person put it there and answered `online`: `schedule` says since when
it is online. Call `edit` to correct it, `withdraw` to take it down, or `compose` for another post. After it was taken down, `edit`,
`approve` and `schedule` send it again as a new message.

**A post that missed its time:** a post is not sent later than `missed_limit_s` after its time: neither when the server was
down or its clock was wrong at that time, nor when it waited too long in a stopped or switched off channel. Nothing of it left,
so it can go out later, once. Until a person acts:

- `alerts` has one `post_missed` row: the post, `planned=<date and time>`, the channel, and the reason, `it was more than 6 h
  late`. Before it stands what held at the last second the post could still go: `the channel was switched off; `, else
  `the channel had stopped after a failure; `, else `the server was not running; `. A later key, restart or switch-on does not
  change it. A channel that was never switched on counts as switched off.
- `show` says `state: missed, planned for ..., not sent: <reason>`, `where` says `post_state=missed`, `waiting` lists it with
  `action=schedule`, `waiting_all` counts it under `posts_missed`, and `posting_status` shows `missed=N` for its channel.

What to do: call `schedule` with `post_id` and `at` (`"now"` or a new time), or call `withdraw`. The approval stays valid. To
change the text first, call `withdraw`, `edit`, `approve` and `schedule`.

**A post without a destination:** `alerts` and `waiting` name it from its approval on, with `action=route_ids_set`, the `route_id` and the
channel; `waiting_all` counts it under `no_destination`, and `posting_status` and `posting_chan_setup_show` say `no default destination`.
At its time nothing is sent. Set the destination within the late limit (`missed_limit_s`, 6 hours if it is not set) and it goes out then,
once. After the limit, or when its event has begun, it is a missed post like any other (`it has no destination; ...`, as long as it has none),
and setting the destination sends nothing by itself. A post of the weekly batch is named the same way.
The first destination keeps the approval. Any change after that, also taking the destination away, ends it: a planned post gets an
`approval_lost` alert with `the place this post goes to was changed`, and it stands in `waiting` with `action=approve`. While the channel has
no destination at all, both name `route_ids_set` first: set it, then `show`, `approve` and `schedule`; no `edit` is needed. A post that had
no time yet gets the `no_destination` row in `alerts`.
No staff notice goes out about a missing destination; one goes out only when the post was missed.

**Approved posts of a switched off channel:** they are not sent, and that is what the switch is for. They get no `post_missed`
row each. `alerts` has one line for the channel: `alert kind=posts_not_sent channel=3 severity=info count=7 reason=7 approved
posts were not sent, because the channel was switched off at the planned time`. It stands for 7 days after the last of them.
While the channel is still off, the line is `kind=posts_held`, see "Switching off".
Switching the channel on sends none of them. `do=` says how many can still be scheduled again; `waiting` lists those.

**When the event has begun or is over:** a post cannot be scheduled after the start of its event, neither with `at` nor with
`due_utc`, and `approve` refuses a new post from then on: only `withdraw` is left. When the event is moved to a later start, `edit`
and `approve` open the way again. From the start on, the row of a missed or refused post says `action=none do=the event has begun,
nothing to do`, and its drafts, stale posts and posts without a time leave the lists. One row stays: a text that a person approved
last and that was never sent has `reason=not sent: the event has begun action=none do=nothing, this row ends with the event` in
`waiting`. It is there because the text may have waited for an old message to go. When the event is over, its posts that were not
sent leave `waiting`, `waiting_all`, `alerts` and `missed=N` by themselves. An event without a known end is over 24 hours after its
start. `show` and `where` still say what became of the post, with `the event is over, nothing to do`.

A post written by hand without an event has no such start. `show`, the lists, `approve` and `schedule` go on as before the time it was
written for, a planned one is late only after `missed_limit_s`, and one that nobody wants any more leaves the lists with `withdraw`.

When the event is moved to a later day, the rows come back. A post that may have left (`unknown`), waits for a person or is live
stays in the lists. A post that is online can still be corrected and taken down until its event is over, see "Correcting a post that is online".

**A planned post that lost its approval:** when the event moves, a picture or a setting changes, or an update of Simple no longer
accepts the approval, the planned post does not go out. `alerts` then has one `approval_lost` row at once: the post, the channel,
`planned=<date and time>`, the reason, and the next step. When the time passes, the same row says `, the time has passed`. `show`
has the line `plan lost, it was planned for ...: <reason>`, and `waiting_all` counts it under `plans_lost`. The row ends when the
post has a new time (`show`, `approve`, `schedule`; a post that is `stale` needs `edit` first, except after a changed setting of its
channel), or when it is withdrawn or rejected. The row names the step. A post that was approved without a time gets no alert; `waiting` lists it.

When this happens while the post is being sent, `alerts` says nothing yet, and `waiting` has one row with `action=show`: `it is being sent
right now; wait a minute and look here again`. `approve` and `schedule` refuse too and say to wait; `edit` keeps the new text and says to wait. After
the answer the usual rows come. `withdraw` is possible at once: if the message arrives, Simple deletes it, or `alerts` asks a person
to delete it where the channel cannot. While the channel has asked its bot to pause, the post has not left yet, and the usual rows stay.

**A planned post that was refused:** when the platform refuses a post for good, or a desk run ends without posting it, nothing is
on the channel and nothing is tried again. `alerts` then has one `post_failed` row: the post, the channel, `planned=<date and
time>`, the reason in words (the platform's own when it gave one), and the next step. `show` says `state: failed, <reason>` and
has the lines `not sent, it was planned for ...: <reason>` and `do: <next step>`; `waiting_all` counts it under `posts_failed`,
and `posting_status` shows the channel's last refusal as `fail_class`, `fail_reason` and `fail_status`. What to do: call
`withdraw`, `edit`, `approve` and `schedule`, or only `withdraw`. A new time alone is refused, because the same text would be
refused again.

Simple looks at live posts again and again. When no look at a channel gets an answer for about a day, `alerts` has one `look_failed`
row for that channel: look yourself whether its posts are online, and check its key. The row goes when a look finds a post again, or
when a person switches the channel on.

Some channels check a post before they show it. When no look has seen a post online, `alerts` has one `not_seen` row for it: on the
day before its event, or two days after it was sent. Look at the channel: if the post is online, there is nothing to do; if it is
not, withdraw it and post it by hand. The row goes when a look finds the post.

For such a channel `show` and `where` say whether a look has seen the post: `confirmed=1`, or `confirmed=0` with
`note=in review by Google, not yet seen online` or `note=not yet seen online, look there`. Channels that Simple cannot ask, such as
a Telegram channel, have no `confirmed` in these answers: `state=live` there means that the channel took the message.
`waiting` and `waiting_all` count such posts in the line `not_seen_online`; it asks nothing of you.
When a look did not find a post and you said with `resolve` that it is online, `show`, `where` and `waiting` say so with your number and the
time, until a later look does not find it either. If you withdraw such a post and the channel answers that it does not have it, that does not
count as gone, because a person saw it: look at the channel, then call `resolve` with outcome `not_online`. Until then no new text goes out.
While the message is being deleted, `resolve` takes no word about it.

**A post withdrawn while it is being sent:** when the message still goes live, Simple deletes it where the channel can delete.
Else `alerts` has a `pub_attention` row with the message's address, and a person deletes it. The same holds when the event is
cancelled or removed while the post is being sent. A new text can be written and approved meanwhile, but `schedule` refuses it until the first
message was not sent after all, or is deleted.

**A post that Simple has corrected** is deleted like any other when it is withdrawn or its event is cancelled. While a correction
is being sent, the deletion waits for its end and then follows by itself. That stays so when somebody writes a new text in between:
`show` says that the message is being taken down, it is deleted once, and the new text goes out as a new post after its approval.

### When the channel's answer was lost

A call can end without an answer. Then nobody knows whether the message is online, and Simple never sends it a second time on
its own. The same holds when Facebook refuses a post as a duplicate: the same text is there already, from an earlier send or posted by hand.
Google, Facebook and Instagram are looked at first; when that does not settle it, and at once on Telegram, `alerts`,
`waiting`, `waiting_all` and `show` name the action `resolve`, the first three with the `pub_id`. An approver does this:

1. Call `resolve` with the `pub_id` alone. It changes nothing and says which channel to open, near which time to look, and how the
   post begins. If the channel has another destination by now, it says to look at the destination the channel had when the message went
   out, not at the one it has now, and when it was changed.
   When Simple has looked itself, the row in `alerts` says how often and when last: `Simple looked 5 times, last at ..., and could not settle it`.
2. **Look at the channel itself before you answer. Simple believes your answer.** A wrong answer about a post whose send was lost:
   - `online`, and it is not there: it never goes out.
   - `not_online`, and it is there: it stays online, nothing names it, and a new text goes out beside it as a second post.
   - `send_again`, and it is there: two posts are online, and Simple does not notice.

   After a lost correction, a wrong `online` leaves the old text online, and a wrong `not_online` makes `show` name the old text although
   the new one is there. Do not count on a later look: on Telegram there is none. Google, Facebook and Instagram are looked at again after
   `online`, but not after `not_online`. Only a deletion that was still waiting, on a channel that was off, stopped or in a pause, is sent
   once more.

   Then call `resolve` with one `outcome`:

| `outcome` | When | What happens |
|---|---|---|
| `online` | The message is there, also when the same text was posted there earlier or by hand | The post is live. Give `message` (its number; Telegram: digits only) or `url`. Simple never changes or deletes a message whose number was typed by hand, because it does not look whether that number is right (see "A message whose number was typed by hand"). Without a number it can do neither either, and the answer says so. The same holds when the channel has another destination by now: change or delete the message by hand |
| `send_again` | It is not there and shall go out | It goes out once more, at once, or at its time when that is still ahead. The approval, the pictures, the missed limit and the event's start are checked anew, with the same sentences as `schedule` |
| `not_online` | It is not there and nothing shall be sent | The publication is closed. To post it later: `withdraw`, `edit`, `approve`, `schedule`. Once the event has begun there is nothing more to do, and the answer says so |

- **A live post without a known number, whose new text waits,** is settled the same way. `not_online` counts on your word: Simple has not
  looked, and the answer says so. The new text then goes out as a new post. If the old one is still there, two posts are online, and
  Simple does not notice it by itself, because a look at the channel knows only the newest version of a post.
- **When the system reports the old post as online after all,** there is one alert with its number. As long as the new text has not
  gone out, it is stopped: approve the new text (after `edit`, when the alert says so) and it replaces the old one, or call `withdraw`.
  When the new one is out or on its way, the alert says that two posts are online: delete the old one by hand, then call `resolve` with
  its `pub_id` and `not_online`.
  The same alert can come although you have already deleted the old one by hand, as the alert before it asked. It sends nothing.
  Look at the channel once more; if the old message is gone, answer it with `not_online` too.
- The first answer counts. A second one, by the same or another person, is refused and changes nothing.
- While a post waits for this, `edit`, `approve` and `schedule` refuse it, because a new text would be a second message.
  `withdraw` works, and says that the message may still be online; when it is found, delete it by hand and
  do what `alerts` says.
- If the first message appears after `send_again`, delete one of the two by hand. Simple does not find this by itself.
- **While Simple still looks,** `resolve` refuses, and no alert asks for it: the row of the post says `Simple is still looking whether the post
  is online, until about ...`. After that, a post that also lost its approval has two alerts. The one of kind `approval_lost` names no
  call of its own: it names the `pub_id` of the other one, which is settled first.
  Meanwhile `edit`, `schedule` and `withdraw` say that Simple is still looking, and name `resolve` only when a person is needed.
- **While a post is being sent,** `edit` says so and names no step but to wait a minute and then call `show`.
- **A correction whose answer was lost** is settled the same way: `online` when the new text is there, `not_online` when the old one
  is. `alerts`, `show`, and `waiting` say `the channel's answer was lost; the old text is online, the new one may be`. Here `not_online` means only that the change did not arrive, not that the post is gone: it still counts as online, with its old text.
  `send_again` is refused. After `not_online`, `edit` and `approve` send the new text once more, until the event is over. Until then `show`
  and `where` say `the old version, the change did not arrive`, and which start the message names if it is another one than now.
  Once the message itself is gone (deleted by Simple after `withdraw`, or by a person who said so), the question is settled: the
  alert closes, and `resolve` answers that nothing changed.
- **A deletion whose answer was lost** has an alert with `action=resolve pub_id=...`: look at the channel. If the old message is still
  there, delete it by hand, then call `resolve` with that `pub_id` and outcome `not_online`. That closes the alert on your word; nothing is
  sent. Until then the message counts as online: `edit` refuses a new text, and one that was written or approved meanwhile does not go out.
  An approved text stays approved: after `resolve` call `schedule`; the answer of `resolve` says so when nothing else holds it back. Do not call `withdraw`, because that takes down the new text.
- **When the channel does not find a message that a person saw online**, `resolve`, `alerts`, `show`, `waiting`, and `waiting_all` say
  `the channel does not find this message, but a person saw it: look there` and ask you to delete it by hand if it is still there, then call
  `resolve` with outcome `not_online`.
- **`withdraw` is a wish, not proof.** Calling it again does not close such a message. It is refused, says that the message may still be
  online, and names the `resolve` call.
- **`resolve` on a message that was to be deleted** says why it stays and what to do. `online` changes nothing there, and the alert stays.
  `not_online` closes it on your word. When the channel itself proves that the message is gone, the alert closes without you.

### When the channel refuses to change or delete a message

The message stays online as it is, the channel goes on with the other posts, and Simple does not try again by itself. `alerts` and
the line `refused:` of `show` name the step.

- **`old post remains live; remove it by hand`** for a post you still want: do not delete it. Call `show` first. If `show` does not say that
  the post was withdrawn, change the text there by hand instead.
- **A refused deletion** has an alert `still online, to be deleted there by hand` with `action=resolve pub_id=...`. Delete it there, then
  call `resolve` with outcome `not_online`. If the missing right was given meanwhile, `withdraw` asks the channel once more instead. If the
  channel refuses again, the alert comes back. Facebook answers the same whether it refuses or the message is already gone: look there
  before you answer.
- **A deletion that still runs** is never closed: `withdraw` then says to wait, and `schedule` refuses a new text of this post until then.
- **A deletion that waits on a channel that can no longer delete** (it became manual, or lost the right): `withdraw` says that Simple has
  deleted nothing and names the link or the number of the message, `alerts` says the same, and `show` goes on saying that the message is
  still on the channel. Delete it there by hand and call `resolve` as the answer says.
- **A withdrawn post whose message Simple cannot delete** keeps its alert until the message is gone or the post is wanted again. A new text that is only
  written changes nothing: `show` says `this post was withdrawn and its message is still online`. When nobody called `withdraw` and the event was cancelled or
  removed, `show` names that instead. When you approve a text whose `place:` line says
  `changes the post that is live`, the post is wanted again: the alert ends, and `show` says since when.
  When the withdrawn message comes online only after a new text was approved as a new post, that text does not go out: `waiting` names `approve`,
  and `show` says that the text now changes the message.
- **A message whose number is not known** cannot be deleted by Simple on any channel. `withdraw` says so, and `edit` does not promise that
  `withdraw` takes the message down. Delete it there by hand and call `resolve` as the answer says.
- **Another destination** since the message went out: Simple changes and deletes nothing there, because the number of the message belongs
  to the old place. The alert says so. Delete the message there by hand and call `resolve` as it says, or set the old destination again first:
  then Simple can change and delete it as before. To find the old place, see step 4 of the setup, `posting_route_ids_set`.
  Looks at the new place prove nothing about the old message: Simple does not say that it is gone, and takes no post there for its own.
- **You removed the old message by hand while a new text waits**, and Simple can neither change nor delete that message (Viber, Instagram, or
  another destination since then): `withdraw`, `resolve` with outcome `not_online`, then `edit`, `approve` and `schedule`, as the alert says.
  Or shorter: `resolve` with outcome `not_online` at once. The new text then stays, and `waiting` names what it still needs. Simple has not
  looked: the log keeps your word with your name and the time. The short way does not hold for a number that was typed by hand (Simple would
  have to say what to look for first), nor once a correction of that message was handed over: then `withdraw` comes first.
- **A refused correction** has an alert with `action=resolve pub_id=...`. Either correct the text there by hand and call `resolve`
  with outcome `online`: the approved text then counts as the one online, and nothing is sent. Or call `withdraw` to take the
  post down, then `edit`, `approve` and `schedule` it: it goes out as a new post.
- **A message that Simple did not find on the channel** (`post_gone`) is refused for `edit` and `approve` until a person
  checks it. If the message is still there, call `resolve` with its `pub_id` and outcome `online`: Simple changes
  nothing on the channel, keeps the old time of going online, clears the `post_gone` alert, and watches the message
  again. A waiting new text can then be approved again, or edited and approved when the post is stale. If the message
  is really gone, call `withdraw`, then `edit`, `approve` and `schedule` to send a new post (after the event starts,
  only `withdraw`). When the service itself answered three times that it has no such post and Simple closed it,
  `resolve` stays refused: if you see the message all the same, delete it there by hand before a new post goes out.
- **A message whose number was typed by hand** (`resolve` with `message` or `url`) is neither changed nor deleted by Simple, on any channel:
  it may be a message of somebody else.
  - New text: approve it. The answer and the alert say `Simple has changed nothing`. Look first
    whether that number really is this post: if it is not, leave that message alone and find this post on the channel. Change it there by hand,
    then call `resolve` with
    the `pub_id` of the alert and outcome `online`. If the post has another number than the one typed first, give it as `message`: Simple
    notes that one from then on, and still neither changes nor deletes the message. A number that belongs to another post is refused,
    and the answer names that post.
  - Take it down: call `withdraw`. The answer says `Simple has deleted nothing`. A deleted message cannot be brought back, so look first
    whether that number really is this post: if it is not, leave that message alone and find this post on the channel. Delete it there by
    hand, then call `resolve` with outcome `not_online`: that closes the alert on your word. The answer, the alert and `show` say the same steps with the
    number. Until then `edit` refuses a new text, because it would go out as a second post beside the old one.
  - A look that does not find that number says nothing about the post, because the number may be wrong. `show` then says
    `live, but a look did not find message ...` instead of `gone`, and `where` says `not_found=1` instead of `gone=1`. Look on the channel;
    call `withdraw` only if the post is not there.
  - A newer message that Simple sent itself can be online beside it. Then `approve` and `show` name both: Simple changes its own message,
    and leaves the typed one alone. If the typed one is an old copy of the post, delete it there by hand; if not, leave it. Then call
    `resolve` as `alerts` says.
- **A channel set to be worked by hand** (`posting_channel_set` or `posting_channel_desc_set` with mode 2, by hand, or 3, desk) gets nothing from
  Simple any more, also not what was approved, planned or waiting before. One of the two calls is enough. To bring the channel back to the API,
  both must say mode 1; the order does not matter. The answer of both calls says `Mode that counts: ...`. While only one side still says by hand,
  the answer and every row in `alerts` and `waiting` about a post that was due name the one call that ends it. That call does not send those posts. A call that is already on its way ends, and its answer is noted. The rest is told in `alerts`:
  - A post that was due: post it there by hand, then call `resolve` with outcome `online`, or `withdraw` if nobody shall post it.
    If an older message of the same post is online or could be, the row does not ask for that: settle the older message first, as `alerts` says.
  - A post planned for later becomes a `manual_pack` when its time comes: `manual_posted` or `manual_skip` ends it. If the channel is back at
    mode 1 before that time, Simple sends the post at its time. The answer of the call that ends by hand names each such post with its title,
    its time and the `withdraw` call that stops it, and then the posts that do not go out, because their time came before, each with its next step.
    A post without a destination is named apart, with the same `withdraw` call: it goes out as soon as one is set in time.
    `held while its day is quiet` behind a time means: the day became quiet after the post got its time, so it goes out only if the quiet day is
    taken back in time. When the answer has no room for every post, it says how many are missing. No call lists planned posts by title: use
    `where` with the `event_id` of the event, or `show` with the `post_id`.
    Did somebody post such a post by hand already, from the text in `show`? Simple cannot know that, and the answer asks it: call `withdraw` for it now.
  - A post whose time came just before the switch back, so that nobody got it as a pack: it is not sent. `alerts` names it as missed;
    schedule it again or withdraw it.
  - A correction: correct the text there by hand, then call `resolve` with outcome `online`.
  - A deletion: delete the message there by hand, then call `resolve` with outcome `not_online`.
  - A lost answer: Simple does not look any more. Look there, then call `resolve` as `alerts` says.
  Setting the channel back to mode 1 sends nothing of this by itself. Do what `alerts` says; a post that never went out can be scheduled again.
- **A wrong or expired key** (401) stops the channel, also when the call was a deletion. The alert then says that the message is still
  online; its deletion runs by itself once the channel is switched on with the right key.

`approve`, `approve_period` and `schedule` refuse a post with fewer pictures than its channel needs and name both numbers.
They also refuse a post with more pictures than its channel sends in one post (Instagram 10, a story 1, the others 1), and a
post with a picture that has no address under the picture base. For Viber they refuse a picture whose address does not end in
`.jpg` or `.jpeg` (with the form `jpeg/*.jpeg` it does); for Telegram, Google,
Facebook and Instagram a format the service does not document, such as `.webp`, unless the channel has a picture prefix (`image_form`). `show` and `waiting` name it before the approval. A post never goes out with fewer pictures than approved.

### What a post needs from you

`waiting`, `where`, `show`, `waiting_all` and `alerts` answer this the same way, from the day the draft is made.

| What you see | What to do |
|---|---|
| `action=approve` | Look at the draft with `show`, then `approve` or `reject` it |
| `a picture is missing` | Put the picture into the event's page in the calendar. The draft follows by itself; then approve it. A post without an event gets its picture with `edit` |
| `this channel takes only pictures ...` | The channel cannot take this picture: `show` names the step |
| `state=stale` | `show` says what changed; call `edit`, then approve the new revision |
| `action=schedule` | The post is approved and has no time, or it missed its time: call `schedule` |
| `the channel has rejected it and does not say whether an older version is online` | Open the channel and look whether the post is still online. Then `withdraw`, `edit`, `approve` and `schedule`. After the start of the event only `withdraw` |
| the post is gone from its channel | Open the channel and look first. Only if the post is really gone: `withdraw`, `edit`, `approve` and `schedule`. After the start of the event only `withdraw`: it is not sent a second time |
| `action=manual_posted` | A post that a person puts up by hand: `manual_pack` shows it, then `manual_posted`, or `manual_skip` if it will not be posted. After the event the pack stays until one of the two is called |

An approved or planned post cannot be edited. Call `withdraw` first, then `edit`, `approve` and `schedule`.
`settle first` and `look first` in `show` and `waiting` report something about an older message of the same post (an earlier change whose answer is still missing, or a message that the channel rejected or a later look did not find).
Where `approve` would refuse a draft now, the row of `waiting` or `alerts` says `action=show` instead of `action=approve`, and `show` says why.

**When a draft would go out:** `show` has a line `proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled`,
and the draft's row in `waiting` and `alerts` has `proposed=<date and time>`. It is the time that `schedule` without a time gives. On a channel with the
weekly batch it is the time that `approve` gives, or `with the week's batch, at the latest on ...`. The time is a proposal: another
post can take the day first. Without a rhythm there is no proposal. A correction of a live post has none either: it goes out on the approval,
or not at all while the old post is online on a channel that cannot change it.

**A post held for the week's batch:** its row in `waiting` names the post it still waits for, `state=held action=approve post_id=<the other post> do=this post is
approved already and waits for post ...`. Approve that one, or withdraw it, and the batch gets its times.
When the other post needs something else first, such as a text, `action` names that step and `do` leads to its own row. To send the approved post on its own, call `schedule`.

**What `approve` does by itself:** `show` says it in the line `after approve:`, and `approve` does just that.

| Line | What happens |
|---|---|
| `it still has to be scheduled` | nothing goes out until somebody calls `schedule` |
| `it goes out by itself on ...` or `... with the week's batch, at the latest on ...` | the weekly batch plans and sends it, no other step is needed |
| `it is planned by itself on ...; this channel is not posted through its API, so somebody has to put it up there` | the plan is made, a person posts it |
| `the change goes out by itself at once` | the post is live and the approval changes it, also with the week's batch |
| `the change goes out by itself when the pause that this channel asked for is over, at the earliest on ...` | the same, but the channel has just answered that it gets too many requests; nobody has to do anything. When a pause begins or ends after the look, `approve` asks for a new `show` |
| `Simple changes nothing online, a person has to change the post there: ...` | the post is live, but the channel cannot change a post, the number was typed by hand, or it is not certain where the message is |
| `nothing goes out while publishing is switched off; when it is switched on in time, ...` | the approval counts, and the post leaves later without another question; the same for a channel that is stopped or switched off in its settings. Several reasons are all named, joined by `, and while` |
| ``nothing goes out while the old message of this post may still be online, `alerts` says what to do; when it is gone in time, ...`` | the post was withdrawn and has a new text; the new text waits until it is certain that the old message is gone |
| ``nothing goes out while no place is set for this post, `route_ids_set` sets one; when that is done in time, ...`` | the approval counts, but the post has no chat, page or location to go to |
| ``nothing, `approve` refuses this post now: ...`` | `approve` would refuse, for this reason |

A sheet without this line says elsewhere why it cannot be approved, such as `cannot go out:` or `needs: a picture is missing`.

**Groups of `waiting_all`:** each row of `waiting` is in one group, so the counts of these groups add up to the number that `waiting` names:
`pictures_missing`, `drafts`, `edited_texts_kept` (a text by a person that needs a choice), `stale`, `held_batches`, `publications_wait`, `unknown`, `manual_packs`, `posts_stopped`, `channels_disabled` (posts, corrections and deletions of a channel that is disabled: `channel_set`), `changes_paused` (a deletion, correction or planned post
that goes out by itself after a pause the channel asked for), `no_time` (approved, without a
time), `posts_missed`, `plans_lost`, `posts_failed`, `posts_not_sent` (a post whose send failed without an open `post_failed` alert, for example after a person settled a lost answer as not posted, or after a refused correction: open it with `show`, then follow the step it names), `no_destination` (approved, but the channel does not know where to send it) and `event_begun` (missed, refused or never planned, and the event has begun: nothing to do).
`desk_runs` and `channels_halted` are not posts and are counted apart.

**Drafts in `alerts`:** all waiting drafts of a channel are one row, `alert kind=drafts_wait channel=3 severity=person count=23 reason=23 drafts wait for
approval, a picture is missing for 1 of them action=waiting`, with the date and title of the first event. A draft has a row of its own when it is
the only one, or when it should go out within the late limit (`missed_limit_s`, 6 hours if it is not set) or has no free time left.

### Long lists

`waiting` and `alerts` answer with the rows from `offset` that fit (at most `limit`, 16 rows and 4,096 B). When rows are
left, the answer ends with `more=<n> offset=<next>` and has a `list_blob: <sha256> bytes=<len>` line; ask again with that
offset. Order, also for posts held for the week's batch: events that have not ended, nearest first; then rows without an event date; then ended events, latest
first (a post without an event never ends: it keeps its place by the time it was written for); within one date `waiting` is oldest first and `alerts` newest first.

`where` and `approve_period` take no offset: above 16 rows or 4,096 B they answer with the `list_blob` line alone.

`waiting_all` stays inline. An open desk stop keeps one alert per `(site, reason)`; `alerts`
shows `site=`, `event=` and `action=clear site_id=... reason=...`, and `waiting_all` adds up to 16 `needs_person` lines
with site, plain reason, `since_utc`, event id, the clear action and one plain sentence per reason.
`waiting_all` shows a `messages` group only to an active owner (`CALL_CALLER_PERSON`, person `1..128`, active in
`people`, email matching `people.owners_seeded` case-insensitively, the same rule as posting setup actions). Its count
and `oldest_age_s` come from the last `mail.waiting_for_posting`, and its action is `inbox_waiting` (inbox family, action
`waiting`). For any other caller the `messages` line is absent, not zero, so the answer is byte-identical to one
written without any summary.

**What an approval covers.** A post goes out only as the person saw it, and only while its event is published and starts at the
time the post was written for. This is checked when a post is approved, planned, and again right before the call. A moved,
cancelled, hidden or removed event, or another address behind the button, stops the post, and `show` says which it was. Then call
`edit`, `approve` and `schedule`. A post written by hand without an event has no event to check.
A live post is never changed by itself for this: a moved event or a new address gives an alert. A new revision of a
live post can be approved also when its event was cancelled, moved or hidden, on a channel that can edit; that approval changes the
live post and never sends a new one. While the event is hidden and the post online, `show` and the answer of `approve` say so, and that
`withdraw` takes the post down. A new post of a hidden event is refused: publish the event first. Approvals from before this check (version 2) ask for a new approval once.

**An approval is for the channel as it was set up.** Until a post is sent, each of these changes takes its approval away, also when the
old value is set again: the place it goes to (destination ids of the channel or of its rule, a rule that is switched off or put
before it, the event's brand, extra brands or kind), feed post or story, the time zone, the picture folder (posts with
pictures) and the channel's picture prefix (posts with pictures of the calendar). `show` says what changed and when the place
changed, never the id. Call `approve` with the hash `show` prints, then `schedule`; no `edit` is needed (`approve_period`
refuses such a post and names what changed: approve it on its own). A new key for the same
destination, or the publish switch off and on, needs no new approval. Setting the same value again changes nothing.
- A post of an event that no rule sends to the channel any more is refused by `approve` and `schedule`. To post it all the same, write
  it with `compose`.
- `approve` refuses a post when the channel has places for other brands and none for the post's brand. Set one with
  `posting_route_ids_set`, or choose another channel.
- An event that posting does not hold: it was removed, or there was no room for it (it holds 128). The post waits; do not withdraw it
  only for that. Saving the event again without a change does not bring it back.

**Correcting a post that is online.** Call `edit`, look at the draft with `show`, and `approve` it: Simple changes the message in place.
This works before and after the start, until the event is over; it never sends a new message, and `schedule` is not needed. Until the
approval the old text stays online. `reject` keeps the old text; no alert stays, unless the event changed too: then the text online is still
wrong, and one alert stays until the event is over. When two people write, the later text counts, and an approval of the earlier one
is refused with the way to the new one.
- When the event is over, a correction that was not approved, or was approved and could not go out, is not sent any more, also not when the
  channel is switched on again. `show` and `where` say so, and its rows leave the lists. `withdraw` still takes the post down.
- Simple changes only a message whose number it noted itself. When the number was typed by hand, when a later look did not find the post, or when
  the channel cannot change a message (Instagram, Viber), nothing is sent: correct it by hand in the channel. Before the start such a
  post can also be replaced: `withdraw`, `edit`, `approve`, `schedule`. After the start no new post goes out.
  Until the old post is withdrawn, `schedule` is refused and no plan sends the new text beside it.
- When the event changed while a person's text waited, that text is kept, and `show` says so; read it again before you approve.

**A live post and its picture.** `show` says `online: ...`: what is online stays as it is, and nothing has to be done unless the text
online is wrong. Then correct it as above. Telegram, Google and Facebook change the text of a live post, not its picture, so a new picture in the
calendar alone gives no alert and no draft, and a new text for a live post never waits for a picture:
`edit` with `images` is refused, and `show` says that the pictures named are not sent. To replace the picture, withdraw the post and
send it as a new one. On a channel that can edit but not delete, a withdrawn post stays online; its next approval changes it,
and `schedule` says so.

**What "stale" means:** an approved, scheduled, or draft post loses its approval when the source event changes,
when the address behind its button changes, when an image URL changes under the same variant name, when a setting above
changes, or when its route or channel is disabled.
The hash stored with an approval (version 3) covers text, every image variant name and resolved URL, language, the button's address or
that there is none, whether the post has an event, the event's start, and on Google also the event's title and end.
The `content_hash` that `show` prints covers more. Its first half is what a person reads: all of that, title and end of the event on every
channel, the channel's name, the time zone, the picture addresses with the channel's prefix, what still holds the post up (such as
`cannot go out`, `hidden` or `not settled`), and what the approval does: the line `after approve:` above, with every reason it waits for.
So publishing switched on or off, a stopped channel, a channel now posted by hand, the weekly batch, a missing picture, or one reason more or
less ends an older sheet. For a post that is still to go out it also covers the rules that a person set for it (hour, days, posts per day,
quiet days, weekly batch, a time of its own, planning window, limit for late posts) and the day on which it leaves.

| Changed since `show` | `approve` | `approve_period` |
|---|---|---|
| A rule | refused: `the rule for this channel has changed since you looked` | the same |
| The post leaves on another day | refused, and the refusal names the new day and the old one | a later day: approved, and named first in the answer. An earlier day, or no time left: refused, and the posts of its week wait for it |
| The post leaves at another hour of the same day | approved; the answer names the time | approved; the answer names the time |

What may move under the same hash is this list and nothing else: the hour in `proposed:` and `after approve:`; the time at which a pause of the
channel ends; whether a new post waits for the batch or leaves alone; the rows about earlier publications; since when a withdrawn post is wanted
again; the value of a number typed by hand; and, while the event of a live post is hidden, whether a person has to delete the post there before
`withdraw`.
Its second half is where the post goes: service, bot, chat, page, place or account, feed post or story, and the brand. Any change to one of
them makes `approve` and `approve_period` refuse the old hash. When the destination changed, the refusal says so, and also whether something
else on the sheet changed; when it can no longer tell for which place the sheet was shown, it only asks for a new `show`.
**Two posts of one `approve_period` that want the same free time:** the one with the earlier time comes first, and with equal times the one
listed first. The other gets the time that the rules give it next. On the same or a later day it is approved; on an earlier day, or when no time is left, it is
refused. The refused post is still a draft, so the others of its week wait with the week's batch until it is approved or rejected;
the answer says so above its list. Do it before the latest time of that week, or the others leave late or not at all. A post whose
sheet named no day at all is not refused for that: it is approved without a time and holds up no other. The answer lists the posts that leave at another time than on their sheet first, as
`approved, at another time than on its sheet; planned for ..., and its sheet said ...`. `from_utc` and `to_utc` are the starts of the events, not the
times when the posts go out. Posts that leave together
with the week's batch do not compete: their sheets already count the whole week.
`show` and that refusal name the place by its kind and the last four characters of its number, such as `chat ending in 1234`, and the test
bot as `TEST bot`. The whole number is never shown; a number of fewer than eight characters is only called short. The refusal names the
place that the sheet was shown for, too, when it is the current one with the other bot or the one before the last change. After more
changes it names only the new place.
No hash sees a new token behind the same secret name. If you replace a token there, the new bot must be the same account or an
administrator of the same chats, and every approved post goes out with it: look at `waiting` first.
For a hand-written post it also covers what the `week:` line says: that an event that it follows moved, got another end or name, was
cancelled, removed, hidden or added since the text was written, or that the week is not watched. So `approve` and `approve_period` with a
hash from before such a change are refused with `content hash does not match`: call `show` again. Without the line the hash is the same as
before. An event that begins between `show` and `approve` leaves the line by the clock, so one refusal can come although nobody did
anything. A post that is approved already loses its yes by such a change and waits for a new one ("Which events hold a hand-written
post"); an event that came into the week after the approval only stands as a row in `alerts`.
It also covers the revision of a post that was edited: when somebody edits a text away and back again, a hash from before that is refused, because it was read for
an older text. Call `show` again.
An approval that is already given is judged as before; when it is lost because the place or the time zone changed, call `show` before the
new `approve`. A `content_hash` shown by a build from before this rule is refused once: call `show` again.
Cut bits (`0..8`: `djs`, `description_en`, `description_bg`, `short_description_en`, `short_description_bg`, `dress_code`,
`dress_code_bg`, `tickets`, `images`) block approval only for fields used by that draft; unknown bits (`9..15`) fail closed.

**The state in `show` and `where`:** until something is sent it is the post's own (`draft`, `approved`, `scheduled`, `stale`,
`rejected`, `withdrawn`). After that it says what became of the message, in the words of the table below: `live`, `failed, ...`,
`waiting, the channel is stopped: ...`. `gone, the message is no longer on the channel` means that somebody removed it there.
A withdrawn post whose message was not deleted yet says `withdrawn, the message is still on the channel`; when its number was typed
by hand, it says `withdrawn, as far as Simple knows the message is still on the channel`, whether the last look did not find it, and the
steps: look first whether that message is this post, then delete it there by hand and call `resolve` as `alerts` says. Its publication line
says how far the deletion is (`follow=delete_pending`, `delete_failed`, `manual_remove`), and `state=withdrawn` when it is done.
When the answer to the deletion was lost, it says `withdrawn, it is not known whether the message is still on the channel`.

**Publication states and resolving actions:**

| State | Meaning for a person | Resolving action in `waiting` |
|---|---|---|
| `due` | Waiting for slot, hold, or worker claim | Not in `waiting`; check watch/desk status |
| `in_flight` | Call or desk lease is currently running | While `show` says `in_flight`, do not approve again; wait for the answer (or for the end of the lease) |
| `waiting, the channel is stopped: <reason>` | `due` or `in_flight`, and the channel stopped itself | `switch_set` after the cause is removed |
| `waits, the channel is disabled` | `due`, and the channel is disabled in `channel_set` or in its descriptor | `channel_set`; past the missed limit `withdraw` |
| `waits, the channel asked for a pause` | A planned post or a correction during a pause | None; it goes out by itself, a planned post only within the missed limit |
| `waits, the bot takes no call for this channel now` | `in_flight`, but the call has not left: another channel of the same bot asked for a pause | None; it goes out by itself, within the missed limit and while the channel is on; a correction goes in any case |
| `live` | Published (`confirmed` is 0 after the send, 1 after a look has seen the post or a desk live report with evidence) | None; terminal state |
| `failed`, then the refusal in words when one is stored | Did not publish; a planned post also has a `post_failed` alert | `show`, which says the next step |
| `unknown` | May have published; never sent again without a person | `resolve`; while Simple still looks at the channel it answers that you should wait |
| `waits_person` | Stopped for a person | `manual_posted` (1), `resolve` (2), `complete_challenge` (3), `refresh_auth` (4), `review` |

Checked against: `systems/posting/editorial/posting_ask/README.md`, `systems/posting/editorial/posting_view/README.md`,
`systems/posting/editorial/posting_view/src/posting_view_text.c`, `systems/posting/editorial/catalog/editorial_posting_table.c`,
`systems/posting/editorial/posts/README.md`, `systems/posting/editorial/drafting/README.md`,
`systems/posting/editorial/publications/README.md`.

## 4. The manual channel

Manual channels use `mode = 2` and `outcome_class = 0`.
No credential leaves Simple and no wire call is made.
When a manual publication becomes due, `assist.manual` emits `assist.manual_opened`, `assist.manual_alerted`,
and `editorial.pub_waits_person` (`reason = 1`, `manual_posted`).
Open packs never expire by time alone (cap `64` open packs; history cap `4,096`).

`manual_pack` shows the approved text after a `text:` line, the channel's character limits, ordered public `https://`
image addresses under the configured `image_base`, and closed checklist codes:
1. `MANUAL_CHECK_TEXT_PASTED` — paste every field without changing meaning.
2. `MANUAL_CHECK_IMAGES_IN_ORDER` — attach the listed images in order (when at least one image is picked).
3. `MANUAL_CHECK_DATE_TIME_SET` — set event date and time to match.
4. `MANUAL_CHECK_LINK_CHECKED` — open the published post and check the `https://` link before recording it.

After posting by hand, the operator records either:
- **Posted:** an `https://` URL (`1..512` B, printable non-space ASCII with host). A repeat returns the first recorded link.
- **Not posted:** a close reason (`1` `manual_cancelled`, `2` `manual_skipped`, `3` `manual_wrong_channel`,
  `4` `manual_duplicate`, `5` `manual_other`), emitting non-retryable `editorial.pub_failed`.

Today `assist.manual` works as a module inside `posting_system`, but no MCP tool action wraps `manual_pack`,
link recording, or closing unposted yet.

Checked against: `systems/posting/assist/manual/README.md`, `systems/posting/system/README.md`.

## 5. The desk

The desk (`apps/desk`, binary `desk_worker`) is a separate application on the workstation that drives a guest browser
over a QMP Unix socket.
It opens no listening control port, runs no shell or agent inside the guest, and never holds any site credential.
Its credentials file (mode `0400`) holds exactly two distinct secret names: `DESK_CLUB_TOKEN` and `DESK_VERIFIER_KEY`
by default.

### Club-side setup (`posting` owner actions)

- `posting_desk_caller_set`: `{"person":10,"enabled":true}` (cap `16` active; only `CALL_CALLER_READER` may call desk actions).
- `posting_desk_site_set`: `{"channel":6,"site_id":1,"flags":0}` (`site_id` `1..65535`, `flags` `0..3`; defaults to `channel` and `0`).
- `posting_desk_lease_set`: `{"lease_minutes":15}` (`1..120`, default `15`).
- `posting_playbook_set`: `{"channel":6,"name":"site_a","playbook_hash":"<64 lowercase hex>"}` (name `[a-z][a-z0-9_]*`, `1..32` B).
- `posting_desk_setup_show`: optional `channel` (`1..16`).

The desk itself calls only `posting_desk_claim` (`{}`), `posting_desk_renew` (`job_id`, `lease_seq`), and
`posting_desk_report` (`job_id`, `pub_id`, `lease_seq`, `result`, `stop_reason`, `submitted`, `evidence_hashes`,
optional `reason` <= 64 B and `url` <= 512 B).
Lease expiry moves the publication to `unknown` (`reason = 5`) and refuses the old lease with `lease_lost`.
Every desk call asks the same check as a send. `desk_renew` of a post that may no longer go out is refused with
`bad_content: ` and the reason (withdrawn, not approved, changed, event cancelled, moved, over or gone, channel off); the
desk then stops if it has not yet clicked submit. It asks at each lease renewal (`lease_renew_s`; `0` switches this off),
not right before the click. If the desk had already submitted, its `live` report is kept, the publication
counts as live, and `alerts` shows a `pub_attention` row with `address=<url>`: remove or edit that post by hand.
A `stopped` report opens one desk-stop alert per mapped `(site_id, stop_reason)` until an approver calls
`posting_clear`; `where` and `waiting_all` show the site, reason and clear action while it is open.

### Settings file (`--settings PATH`)

Run `desk_worker` as `desk-app` (groups `desk-qmp`, `desk-lock`).
Settings and playbook files live in a `0700` directory, mode `0600`, owned by `--owner-uid`, not symlinks, LF only,
max `32,768` B (`160` B per line). Read-back scripts are max `4,096` B (`readback` line then `1..16` `step` lines).

| Key | Format | Bounds / notes |
|---|---|---|
| `site` | `site ID NAME` | `ID` `1..65535`, `NAME` `[a-z][a-z0-9_]{2,31}`, max `32` |
| `playbook` | `playbook FILE SHA256HEX` | Reviewed canonical playbook; lowercase hash must match |
| `readback` | `readback FILE SHA256HEX` | Optional read-back script; lowercase hash must match |
| `page_plan` | `page_plan FILE SHA256HEX` | Optional format 2 plan; only with `page_site` and `--reader-socket`. A run also needs `--guest-folder` |
| `page_site` | `page_site FILE SHA256HEX` | Reviewed description of the plan's site; a change stops a run that is going on |
| `site_hours` | `site_hours EN START END` | Global UTC minutes: `EN` `0|1`, `START`/`END` `0..1439` (`start == end`: 24 h) |
| `site_rest` | `site_rest WARN OTHER GAP` | Global seconds: `WARN` `3600..2592000`, `OTHER` `0..2592000`, `GAP` `0..86400` |
| `step_classes` | `step_classes SHA256HEX CSV` | `1..64` items of `keep` or `short`; max `16` entries |
| `retention` | `retention SHORT_S KEEP_S` | `SHORT` `3600..2592000`, `KEEP` `604800..63072000`, `SHORT <= KEEP` |
| `verify_timeout` | `verify_timeout TICKS` | `1..60` (default `5`) |
| `readback_wait` | `readback_wait TICKS` | `1..86400` (default `600`) |
| `club_config` | `club_config HOST PATH SECRET RENEW BASE MAX BUDGET` | `RENEW<=7200`, `BASE<=600`, `MAX<=3600`, `BUDGET<=15000` ms; distinct secret |
| `console_settings` | `console_settings PROBE REST` | `PROBE` `2..600` (default `10`), `REST` `0..3600` (default `30`) |
| `console_landmark` | `console_landmark SITE SHA256HEX CODE` | Max `32`; `SHA256HEX` of the `playbook` line; without landmarks console stays locked (`no_landmark`) |
| `input_caps` | `input_caps ACTIONS RUNS SUBMITS` | Per run / per UTC day / per site per UTC day |
| `input_frame` | `input_frame W H` | `1..16384` |
| `input_seed` | `input_seed SEED` | Read and ignored: the input pace is fixed (old settings files still load) |
| `screen_size` | `screen_size W H` | `1..16384` |

Made-up example (use real reviewed SHA-256 digests from your canonical files):

```text
site 1 site_a
playbook site_a.pb 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
site_hours 1 480 1200
site_rest 86400 0 1800
retention 86400 7776000
verify_timeout 5
readback_wait 600
club_config club.example.test /mcp DESK_CLUB_TOKEN 300 5 300 10000
console_settings 10 30
console_landmark 1 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef 1
input_caps 64 10 5
input_frame 1280 800
input_seed 42
screen_size 1280 800
```

Only values differing from current state emit events. A bad settings file changes nothing and sets `settings_errors`,
`settings_error_line`, and `settings_error_reason` in status. One exception: refused at the start of the worker, it takes
back the landmarks that an earlier start left in the log, and the console stays locked until settings load. Correct the
file, or restart the worker when only a file that the settings name was wrong. Playbooks using `Shift+Tab` are refused.

### Reading status (`desk_worker status --status PATH [--max-age SEC] [--net-counter PATH]`)

Prints `worker=running` or `worker=not_running` (with `reason=missing`, `bad_file`, or `stale` past `--max-age`,
default `10` s). Status carries no post text, secret, or club host.
`--net-counter` defaults to `/run/desk-net/refused` and is read with a bounded read of at most `64` bytes.
Exit codes: `0` ok, `1` not running / stale / failure, `2` bad CLI usage.

- `updated_utc`: wall time when the status file was written (heartbeat every `2000` ms, min interval `1000` ms).
- `refused_connections` / `refused_counter_age_s`: guest packets refused by the `inet desk_guest` counter and
  seconds since the counter file changed. A missing, unreadable, or malformed file prints
  `refused_connections=unknown`, `refused_counter_age_s=unknown`, and `refused_counter_reason=missing` or `bad`;
  the status command still succeeds for a running worker.
- `console_locked` / `console_lock_reason` / `console_lock_since_utc`: lockout state (`none`, `start`, `held`,
  `unknown`, `probe_timeout`, `rest`, `no_landmark`, `landmark_pending`, `signin`).
- `landmark_check`: how the screen of a locked console is judged, by the landmarks bound now: `picture` (compared with the
  stored one); `none` (no landmark is bound: the settings were refused at the start or name none; the console stays locked,
  see `settings_error_reason`); `only a model can answer, without one the console stays locked`: give the landmark screen a
  `hash` or `crop` check; or `no loaded playbook checks it, the console stays locked`: the `console_landmark` line names
  another playbook than the `playbook` line.
- `monitor`: `up` or `down`.
- `input_events_since_lock`, `capture_events_since_lock`: must both be `0` while locked.
- `half_typed`: shown only when the desk left a half-typed character open; do not click into the guest; press Escape once.
- `job`, `job_step`, `job_phase`: active job hex id or `none`, step index, and phase (`idle`, `act`, `capture`,
  `check`, `waiting_readback`, `at_gate`, `waiting_person`, `done`, `stopped`, `unknown`).
- `last_claim_utc` / `last_claim_outcome` (`none`, `job`, `empty`, `bad_job`, `refused`, `failed`),
  `last_report_utc` / `last_report_outcome` (`none`, `acked`, `lease_lost`, `job_unknown`, `not_allowed`).
- `last_club_stop_utc` / `last_club_stop`: when and why the club last told the desk to stop a running post (`none`, `other`,
  `withdrawn`, `cancelled`, `moved`, `event_gone`, `event_over`, `not_public`, `not_approved`, `changed`, `channel_off`,
  `closed`, `not_known`). It stays until the next one or a restart of the worker.
- `settings_errors`, `settings_error_line`, `settings_error_reason`: last settings error (or `none`).
- `spool_ignored`, `last_clear_site`, `last_clear_outcome` (`cleared`, `refused`), `last_clear_reason`.
- Per-site lines `site.<name>.*`: `enabled`, `in_hours`, `resting_until_utc`, `stopped`, `stop_reason`,
  `stop_since_utc`, `evidence_hash`.

### Installing the guest firewall and refused-connection counter

Generate the three sections with `b2 run //tools/deskimage:deskimage -- --resolver ADDRESS PLAYBOOK...`
(the C tool `tools/deskimage`) and split the output on `# deskimage: nftables`, `# deskimage: dnsmasq`,
and `# deskimage: counter`.

1. Write the `# deskimage: nftables` section to a file, check it with `nft -c -f <file>`, and load it.
2. Write the `# deskimage: dnsmasq` section to a file, check it with `dnsmasq --test --conf-file=<file>`, and reload dnsmasq.
3. In the `# deskimage: counter` section, the `# desk-net-counter` line starts the shell script to install
   as `/usr/local/libexec/desk-net-counter` with mode `0755`. The `# desk-net-counter.service` line starts the
   service unit and the `# desk-net-counter.timer` line starts the timer unit. Install the script, install both
   units under `/etc/systemd/system/`, then run `systemctl daemon-reload` and
   `systemctl enable --now desk-net-counter.timer`.

The service runs as root every `60` seconds and executes the installed script with no shell quoting.
The script runs `nft list counter inet desk_guest refused_count`, takes the two numbers from its
`packets <packets> bytes <bytes>` line, creates `/run/desk-net` with mode `0755`, and atomically replaces
`/run/desk-net/refused` (mode `0644`) with one line `refused_count <packets> <bytes>`.
If the line is missing the script writes nothing and exits non-zero.
A rising `refused_connections` means a playbook or a site tries to reach a host it may not; look at the console.

### Stops, console, clear, hours, rest, and crashes

A **stop** halts a site without touching the screen and opens a `work.person_needed` item:
`landmark_failed` (1), `unexpected_screen` (2, applies `warning_rest_s`), `preview_differs` (3), `cap_reached` (4),
`person_at_console` (5), `verifier_unavailable` (6), `submit_gate_closed` (7), `monitor_down` (8), `vm_gone` (9),
`key_stuck` (12), `focus_moved` (13), `word_not_shown` (14); these three rest the site like `unexpected_screen`.
1. Take the console via the `desk-console` SSH lock wrapper.
2. Confirm `console_locked=true`, `input_events_since_lock=0`, and `capture_events_since_lock=0` in `status`.
3. Inspect and fix the guest screen manually, then close the console.
4. Confirm `console_locked=false`, wait for `resting_until_utc` to expire if set (clearing never shortens rest),
   and run `desk_worker clear SITE --spool DIR` as `--owner-uid`.
   The spool dir must be `0700` and request files mode `0600` (`clear 1 SITE TIME_US NONCE_HEX`, max `160` B).
   Each clear runs at most once across crashes; it refuses with `console_locked` or `run_active`,
   the second also while a page run goes on.

**After a crash:** restart `desk_worker serve`.
It replays `events.raw` in fold-only mode before starting any driver, resets `console_lock` to `start` (locked),
sets `monitor` to `down`, marks any in-flight run `unknown` with `next_action = readback`, and defers unfinished
read-backs until unlock and landmark checks pass. It never resubmits automatically.

Checked against: `apps/desk/README.md`, `apps/desk/root/README.md`, `apps/desk/ctl/desk_ctl_status.c`,
`apps/desk/ctl/desk_ctl_spool.c`, `apps/desk/ctl/desk_ctl_settings_apply.c`, `apps/desk/ctl_cfg/desk_ctl_settings_parse.c`,
`apps/desk/ctl_cfg/desk_ctl_settings_guest.c`, `systems/desk/system/README.md`, `systems/desk/work/site_rest/README.md`,
`systems/desk/work/run/README.md`, `systems/desk/guest/console_lock/README.md`, `systems/posting/assist/desk_setup/README.md`,
`systems/posting/assist/desk_ask/README.md`, `systems/desk/work/catalog_club/catalog_club.h`,
`systems/desk/guest/catalog/guest_catalog.h`.

### Making reference crops

A person needs a reference crop when a playbook adds or changes a `crop` check line or a control `crop_ref`
(`docs/posting/playbooks.md` sections 1, 3, and 4); both name the reference crop blob by its SHA-256 digest.
`tools/deskcrop` reads a `1280x800` screenshot PNG and prints the `hash` check line, the `crop` check line, or
the `crop_ref` field; with `--out DIR` it also writes the reference crop blob (`tools/deskcrop/README.md`).
`--delta N` sets the per-channel colour tolerance (`0..255`, default `0`); the printed `crop` check line or
`crop_ref` field carries it only when it is nonzero (`tools/deskcrop/README.md`).

```text
b2 run //tools/deskcrop:deskcrop -- --png capture.png --rect 240,120,400,64 --screen home_ready --tol 3 --out blobs --delta 2
```

The values above are invented: `capture.png` is the screenshot PNG and `blobs` is an existing directory.
Use `--delta 0` for exact software rendering; raise it only after a measured miss (`tools/deskcrop/README.md`,
`lib/fmt/pixcheck`).
The blob file holds `W * H * 3` RGB bytes in row-major order, named by the 64 lowercase hex digits of their
SHA-256, mode `0600` (`tools/deskcrop/README.md`); the desk's blob directory (`--blobs`) is `desk-app:desk-app`
mode `0700` with immutable SHA-256 files mode `0600` (`apps/desk/root/README.md`), so place the blob there with
owner `desk-app` and mode `0600`. Changing a check line changes the canonical playbook bytes (`lib/fmt/playbook`
README) and its reviewed `playbook_hash = SHA-256(canonical bytes)` (`docs/posting/playbooks.md` section 7);
update the hash in the settings file (`apps/desk/root/README.md`) and get the new playbook reviewed.

## 6. The inbox

All `inbox` setup actions require an active owner (`CALL_CALLER_PERSON`, email matching `people.owners_seeded`).
All text stays out of events; events store SHA-256 hashes, byte lengths, and metadata only.

### Sources and caller lists

Configure sources with `inbox_source_set`, `inbox_caller_add`, `inbox_caller_remove`, and inspect with `inbox_source_settings`.
`source` values and bounds:
- `telegram` (channel `1`): `enabled`, `period_s` (`10..86400`, default `60`), `timeout_s` (`0..60`, default `0`),
  `limit` (`1..64`, default `20`). Allowed chats: up to `64` 64-hex `chat_hash` digests.
  Host secret: `TELEGRAM_BOT_TOKEN`.
- `reviews` (channel `2`): `enabled`, `period_s` (`60..86400`, default `3600`), `cold_start_days` (`0..90`, default `7`).
  `account_id` and `location_id` are the two numbers of the business profile, digits only, set together the first time. The
  same two numbers stand in the route of the posts. Without them no review is read and no reply is sent.
  `inbox_source_settings` shows `numbers_set` 1 when both are set. Host secrets: the `GBP_*` keys of the posts.
  After a refused key, switch the source off and on again.
- `hooks` (channels `3` page DM, `4` page comment, `5` IG DM, `6` IG comment): `enabled`, `dm_window_s` (`1..31536000`,
  default `86400`), `comment_window_s` (`1..31536000`, default `604800`).
  Own accounts: up to `8` `(product: 1|2, account_hash: 64-hex)` pairs. No public webhook endpoint exists yet.
- `submit` (channel `7`): `enabled`, `rate_per_hour` (`1..256`, default `120`), `max_text_bytes` (`1..1048576`, default `1048576`).
  Up to `4` worker `person` ids (stored as `SHA-256("inbox:worker:" || u32_le(person))`) and `16` site marks (`[a-z0-9_-]`, `1..32` B).
  Disabling `submit` clears the active worker list while keeping it in `sources.setup_config` to restore on re-enable.

The ingest worker calls only `inbox_submit` (`site`, `message_id`, `time_utc`, `sender`, `thread`, `text_blob`) and
`inbox_known` (`site`, up to `32` `message_ids`).
Only `CALL_CALLER_READER` (`2`) with `person != 0` in the worker list is admitted.
`message_id`, `sender`, and `thread` must be non-zero 64-char lowercase hex digests; inline `text` is refused.

### Access, reading, drafting, and approving

- **Who may read:** active owners see all non-erased active threads. Granted responders (off by default, cap `64` grants)
  see only granted threads (`inbox_access_grant` with `person`, optional `thread_id`, optional `end_utc` `0` for no expiry
  or at most `31536000` s ahead; revoke with `inbox_access_revoke`).
- Staff without a grant receive `Not found: no such thread.` on every action (zero existence oracle).
  Removed/unknown persons and service callers receive `Refused: caller not permitted.`.
- **People actions:** `inbox_waiting`, `inbox_get` (blob ref + fate, never inline text; removed shows `fate=removed | blob=none`),
  `inbox_seen`, `inbox_dismiss`, `inbox_reply_draft`, `inbox_reply_draft_model` (sets `disclosure = 1`, `author_kind = 2`).
- **Owner-only reply actions:** `inbox_reply_rewrite` (changed hash clears `disclosure`), `inbox_reply_approve`
  (`reply_id`, `expected_hash`, `revision`), `inbox_reply_withdraw`, `inbox_reply_resolve` (`sent` or `not_sent`).
- **Sending:** approving emits `mail.reply_approved` and `mail.reply_ready`; `mail_actor` gates the ready reply and
  routes it to `sources.telegram_send`, `reviews_send`, or `hooks_send`. A second reply on the same thread waits
  until the in-flight reply ends or is withdrawn.

### Retention, windows, erasure, and audit

- **Retention (`inbox_retention_set`):** per channel `1..16`, `open_days` `1..30` (default `30`), `closed_days` `1..7` (default `7`).
  Sweeps emit at most `32` `mail.message_removed` per tick.
- **Answer window (`inbox_window_set`):** per channel `1..16`, `window_s` `0..31536000` (`0` disables, default `0`).
  Webhook items also carry per-record `window_closes_utc`; approval is refused if either limit has passed.
- **Erasing a thread (`inbox_erase_thread`):**
  1. Verify the target `thread_id` (32 lowercase hex).
  2. Call `inbox_erase_thread` with `{"thread_id":"<32-hex>","confirm":"erase thread <32-hex>"}`.
  3. Immediately emits `mail.thread_erased` (thread answers `Not found: no such thread.` to everyone) and up to `64`
     `mail.message_removed` facts (`reason = 2`). If `remaining > 0`, call again until `0`.
  4. **What remains:** the erased tombstone in `mail.inbox_access`, metadata-only event/audit rows, and the removed hash
     in the `1,024`-entry removed ring (turning blob fate to `2`). `text_hash`, `sender_hash`, and `text_bytes` are zeroed.
     Because `lib/drv/blobs` does not delete yet, underlying blob bytes are not removed from disk automatically.
     `erase_sender` is not built.
- **Audit (`inbox_audit`, owner only):** separate `2,048`-row allowed and refused rings; max `64` individual refused rows
  per `(person, caller, utc_day)` before folding into one `rest = 1` overflow row.
  Metadata only: never text, sender mark, or far-side id. Setup calls write `mail.setup_viewed` and `sources.setup_viewed`.

Checked against: `systems/inbox/mail/inbox_ask/README.md`, `systems/inbox/mail/inbox_view/README.md`,
`systems/inbox/mail/inbox_setup/README.md`, `systems/inbox/mail/messages/README.md`, `systems/inbox/mail/replies/README.md`,
`systems/inbox/sources/sources_setup/README.md`, `systems/inbox/sources/submit_ask/README.md`,
`systems/inbox/sources/telegram_in/README.md`, `systems/inbox/sources/reviews_in/README.md`,
`systems/inbox/sources/hooks_in/README.md`.

### The webhook endpoint

Production use is the owner's decision; this section says how to switch it on, not that it is on.
`lib/drv/hookserve` listens on a loopback port and serves the public webhook edge of `docs/posting/reading.md` §9a.

- Accepts signed `POST /hooks/page` (product `1`) and `POST /hooks/instagram` (product `2`) with bodies `1..1048576` bytes
  (`lib/drv/hooks/README.md`, `lib/drv/rootserve/src/rootserve_hooks.c`).
- Stores the raw body as one SHA-256-named blob, pushes one `hooks.received` entry, then answers `200`
  (`lib/drv/hookserve/README.md`, `lib/mod/hooks/catalog/README.md`).
- Other method or path answers `404`; malformed `400`, body over `1,048,576` `413`, bad signature `403`, storage failure
  `503` (`lib/drv/hooks/README.md`, `lib/drv/hookserve/README.md`).
- `GET` on either path is the handshake: `hub.mode=subscribe`, a matching token and `hub.challenge` up to `256` printable
  bytes give `200` echoing the challenge, else `403` (`lib/fmt/hooksig/README.md`, `lib/drv/hooks/README.md`).
- The record goes to the bound system's `hooks.received` input; `systems/inbox/sources/catalog` lists it at index `49`
  and `hooks_in` consumes it (`systems/inbox/sources/catalog/README.md`, `systems/inbox/sources/hooks_in/README.md`).

**Switching it on.** Add `--hooks-port P` to `clubd serve`, for example `--hooks-port 18443`; `P` is `1..65535`, differs
from `--port` and `--media-port`, and may appear once (`lib/drv/rootsetup/src/rootsetup_args.c`,
`lib/drv/rootsetup/README.md`). When the flag is absent the port is `0` and no listener opens
(`lib/drv/root/tests/root_hooks_args_test.c`, `lib/drv/rootserve/src/rootserve_hooks.c`).
The root also needs a `ROOT_DRIVER_HOOKS` binding to the system's `hooks.received` input; the club's direct binding to
inbox belongs in `apps/club/app/club_inbox_bindings.h` with no route in `apps/club/app/club_inbox_routes.h`
(`lib/drv/root/README.md`). This work tree has no such row, so `--hooks-port` alone opens no listener
(`lib/drv/root/src/root_start.c`).

The listener reads four names with `secrets_local` from the credentials file loaded at start by `--credentials PATH`:
`PAGE_SECRET` and `PAGE_TOKEN` for Page, `INSTAGRAM_SECRET` and `INSTAGRAM_TOKEN` for Instagram
(`lib/drv/root/README.md`, `lib/drv/rootserve/src/rootserve_hooks.c`, `lib/drv/hookserve/src/hookserve_secret.c`).
`secrets_local` returns only keys without a host line, so give each name a value and no `_HOSTS` line
(`lib/drv/secrets/README.md`); the listener never writes a secret into a blob, event, answer or counter and wipes its copy
after each use (`lib/drv/hookserve/README.md`).

It listens on loopback only and prints `serving hooks on http://127.0.0.1:<P>/hooks/page and /hooks/instagram`
(`lib/drv/rootserve/src/rootserve_hooks.c`); if the port is taken it prints
`cannot listen for hooks on 127.0.0.1; going on without it` and the server continues (`lib/drv/rootserve/README.md`).
The public side is the machine's existing tunnel or route, as `reading.md` §9a says: "Reached from outside only through
the operator's existing tunnel or route, configured outside this repository."

On the far side enter the callback path `/hooks/page` for Page or `/hooks/instagram` for Instagram on that public route,
and the verify token value of `PAGE_TOKEN` or `INSTAGRAM_TOKEN` by name only, never its value here
(`lib/drv/rootserve/src/rootserve_hooks.c`). Sign deliveries with HMAC-SHA-256 of the raw body using `PAGE_SECRET` or
`INSTAGRAM_SECRET`, sent as `X-Hub-Signature-256: sha256=<64 hex>` (`lib/fmt/hooksig/README.md`, `lib/drv/hooks/README.md`).

**Checking it.** The listener keeps saturating counters in memory in `hookserve.counters`
(`lib/drv/hookserve/hookserve.h`, `lib/drv/hookserve/README.md`): `counters.hooks` has `bad_request`, `not_found`,
`too_large`, `forbidden`, `internal`, `accepted` and `handshake`; `counters.product[0]` (Page) and `product[1]`
(Instagram) each add `limited` and `timeout`; `timeout_unrouted` counts a timeout before the product is known
(`lib/drv/hooks/README.md`, `lib/drv/hookserve/README.md`). The counters are readable by the caller in memory only; this
tree's root prints no counter line, so `clubd` shows no operator counter today (`lib/drv/hookserve/README.md`,
`lib/drv/rootserve/src/rootserve_hooks.c`). A refused call stores no blob and emits no event; it counts one result
(`lib/drv/hookserve/README.md`). A wrong or missing signature or verify token answers `403 Forbidden`; any other method or
path answers `404 Not Found`, told apart by status and the `forbidden` versus `not_found` counter
(`lib/drv/hooks/src/hooks_answer.c`, `lib/drv/hooks/README.md`). The rate limit is `60` stored bodies per product in any
`60` s window (`HOOKSERVE_LIMIT_BODIES = 60`, `HOOKSERVE_LIMIT_WINDOW_MS = 60000` in `lib/drv/hookserve/hookserve.h`);
the next answers `429 Too Many Requests` with `Retry-After: 2`, stores nothing and counts `limited`
(`lib/drv/hookserve/README.md`, `lib/drv/hookserve/src/hookserve_answer.c`). Other limits: `4` connections at once, one
request each, a fifth waits up to `30` s then closes with a timeout counter; head at most `8,192` bytes, body at most
`1,048,576` bytes, head and body reads `10` s each, whole request `30` s (`lib/drv/hookserve/README.md`,
`lib/drv/hookserve/hookserve.h`).

**Turning it off.** Remove `--hooks-port` and restart: without the flag the root opens no listener and the port stays
closed (`lib/drv/root/README.md`, `lib/drv/root/tests/root_hooks_test.c`). Calls to the old loopback port then get no
HTTP answer and nothing is stored.

## 7. When something goes wrong

| Message or stop reason | Meaning | What to do |
|---|---|---|
| `Refused: the event or a setting changed after this draft was written; ...` | `approve` came before the new draft | Wait a few seconds, `show`, approve the new text |
| `Refused: only an active owner signed in as a person may change channel settings.` | Non-owner/service on `chan_setup` | Sign in as seeded owner |
| `Refused: channel descriptor is not set.` | Switch ON without descriptor | Call `posting_channel_desc_set` first |
| `Refused: publish switch requires an API channel with service 1..8.` | Switch ON for manual/desk or bad service | Use API descriptor with `service` `1..8` |
| `Refused: channel must be enabled before turning the publish switch on.` | Channel disabled | Enable via `posting_channel_set` / descriptor |
| `Refused: channel needs an enabled route before turning the publish switch on.` | No enabled route for channel | Add enabled route via `posting_route_set` |
| `Refused: channel needs far-side ids before turning the publish switch on. Set them with route_ids_set, route_id 0.` | No ids that a post would use | Call `posting_route_ids_set` with `route_id` 0 |
| `Refused: the page (kind 2) must be its number, digits only.` | A name or a link was given | `posting_route_ids_set` with the number |
| `Refused: the account (kind 3) may hold only letters, digits, - and _.` | Also for `location (kind 4)` and `user (kind 7)` | `posting_route_ids_set` with the bare id |
| `Refused: confirm old_publisher_stopped=true before turning the publish switch on.` | Cutover not confirmed | Stop old publisher, verify, pass `true` |
| `Refused: this draft is stale; use edit to make a new revision, then approve that one.` | The event, a route or a channel changed | Call `posting_edit`, then `posting_show` and `posting_approve` |
| `Refused: content hash does not match the current text, somebody may have changed it. Call show, read it, and approve with the hash it gives.` | Text, picture, button, event, channel name or time zone changed since you looked, the approval would now do something else than the line `after approve:` said (section "What `approve` does by itself"), or the hash is mistyped or from an older build | Call `posting_show`, read it, approve with its hash |
| `Refused: the rule for this channel has changed since you looked. Call show, read it, and approve with the new content_hash.` | Somebody changed the hour, the days, the quiet days, the weekly batch, the planning window or another rule of this post | Call `posting_show`, read the new day and time, then `posting_approve` |
| `Refused: this post would now go out on <day and time>, and the sheet you looked at said <day>. Call show, read it, and approve with the new content_hash.` | Another post took the free time, or the day is over | Call `posting_show`, then `posting_approve` |
| `Refused: no free time for this post after the day you saw.` | `approve_period`: other posts took every time that is left before its event | Move another post, or change the rules of the channel; then `posting_show` |
| `Refused: this post would now go out on an earlier day than its sheet said. Call show, read it, and approve with the new content_hash.` | `approve_period`: another post took the time of this one, and the rules now give it an earlier day | Call `posting_show`, then `posting_approve` |
| `Refused: the destination changed since this post was shown. Ask an owner if you did not expect it. Then call show and approve with the new content_hash.` | Chat, page, place, account, bot, service, story or brand changed since `show` | Ask an owner whether the change was meant, call `posting_show`, then `posting_approve` |
| `Refused: every post in the period must be listed with its current content hash.` | Unlisted post in period | List all posts in `[from_utc, to_utc]` |
| `source event has a cut field and cannot be approved` | Draft uses a cut source field (or unknown bit) | Fix source event or shorten draft |
| `Refused: a post with this key exists; edit it instead.` | `compose` with a used key | Use `edit` with the post id in the answer |
| `Refused: event <id> ...` | `events` names an event that is unknown, removed, hidden, over, or one of more than 128 coming ones | Take it out of the list, or publish it first |
| `Not approved: the post names ... event ...` | A named event was hidden or removed after the text was written | Publish it, or call `posting_edit` with the whole text and `events`, the list without it |
| `Refused: the text has <n> characters; the channel allows <m>.` | `compose` text too long; on Telegram an emoji counts as 2 | Shorten the text |
| `Refused: the channel is not set up or is disabled.` | `compose` to a channel without a descriptor, or off | Set it up (section 2) |
| `Refused: no picture folder is set; ...` | `compose` with `image_url` before `image_base` is set | The owner sets it with `posting_setup` |
| `Refused: this address is not inside the picture folder; ...` | `image_url` elsewhere | Put the picture in the folder |
| `Refused: image_url must ...` | Wrong scheme, length, ending or character | Give the plain address of the file |
| `Not approved: this channel takes only pictures whose address ends in .jpg or .jpeg, ...` | Viber, and the calendar picture is another kind | The owner sets `image_form` to `jpeg/*.jpeg` when the picture host answers there; or give the event a `.jpg` or `.jpeg` picture, or name another picture with `edit`; then approve |
| `Not approved: Google does not take WebP pictures, ...` (also Telegram, Facebook, Instagram, and other formats) | The calendar picture has a format the service does not document, and the channel has no picture prefix | The owner sets `image_form` for the channel with a prefix that makes the picture host answer in JPEG |
| `picture: the format of a picture could not be judged, ...` in `show` | The address ends in no known picture format; nothing is refused | Open the address and look, then approve |
| `Not approved: this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out.` | Viber with `media_formats` 2, 4 or 6 | The owner sets `media_formats` to 1 |
| `Refused: this channel takes only .jpg or .jpeg pictures; ...` | `.png` for a JPEG-only channel | Save it as JPEG |
| `Refused: the text has <n> characters; with a picture ...` | Caption too long | Shorten the text or leave out the picture |
| `Nothing was changed: ...` | New picture for a post that is live, going out, closed, or already has it | Read the sentence |
| `Refused: the text is missing or empty. Call edit again with text set to the whole text of the post.` | `posting_edit` got no text, or one that says nothing | Call `posting_edit` again with the whole text |
| `Refused: the text is missing or empty. Call compose again with text set to the words of the post.` | `compose` got no text, or one that says nothing | Call `compose` again with the words |
| `Not approved: the text of this post is empty. ...` | A draft without a text | Call `posting_edit` with the whole text, then `posting_approve` |
| `an unknown publication moves only by read-back, escalation, or a person` | Tried to requeue `unknown` directly | Check far side; never blind-resend |
| `bad_content: image hash and byte size are not recorded in calendar.event_images_set` | Desk job has images | Drop images or wait for hashes |
| `lease_lost` (`desk_report` / `desk_renew`) | Lease expired or held by another worker | Do not resubmit; resolve `unknown` |
| `worker=not_running` (`reason=stale` / `missing` / `bad_file`) | Desk status old, absent, or unreadable | Check `desk_worker` process and `--status` path |
| `landmark_failed` / `signin` | Landmark check failed or session expired | Take console, sign in, close, `clear` |
| `unexpected_screen` | Blocker, popup, or warning seen | Take console, resolve, wait rest, `clear` |
| `key_stuck` / `focus_moved` / `word_not_shown` | The desk stopped typing: a key would not come up, the focus left the field, or the word did not appear | Take console, look at the field, clear it, `clear` |
| `preview_differs` | Preview check failed before submit | Inspect evidence hash, fix content/playbook |
| `control_missing` | Crop missed, model missed, or no fallback | Console: evidence frame, `deskcrop` crop, new hash |
| `verifier_unavailable` | Verifier unanswered past `verify_timeout` | Check verifier service (not built yet) |
| `submit_gate_closed` | Submit step reached with gate closed | Inspect run/playbook; do not force submit |
| `settings_symlink` / `settings_bad_owner` / `settings_writable_by_others` | Unsafe settings metadata | Fix owner, mode `0600`, no symlink |
| `playbook_hash_mismatch` / `unsupported_playbook_key` | Bad hash or unsupported key | Recompute SHA-256; use listed keys (`Shift+Tab` via mods) |
| `Not found: no such thread.` | Missing, expired, erased, or unpermitted thread | Check grant/audit as owner (no oracle) |
| `Refused: owner access is required.` | Non-owner on `inbox_setup` / `sources_setup` | Use seeded active owner account |
| `Refused: end_utc is already in the past.` | Grant expiry `< now_utc` | Pass `0` or future UTC within 365 d |
| `Refused: confirm must match 'erase thread <thread_id>'.` | Wrong confirmation string | Match exact 45-char string |
| `refused: send a 64-character lowercase hex digest.` | Raw id or bad digest in `inbox_submit` | Hash id/sender/thread to 64 lowercase hex |
| `refused: slow down.` | Worker over `rate_per_hour` (sliding 3600 s) | Wait for window or raise setting (<= 256) |
| `The channel answer window for this thread has already closed` | Past channel `window_s` (`reason = 12`) | Cannot approve; withdraw or handle outside |
| `The far-side answer window for this record has already closed` | Past webhook close (`reason = 17`) | Cannot approve; withdraw or answer outside |

On `control_missing`, take the console, look at the evidence frame, make a new crop with `tools/deskcrop` for a
changed layout, and load the playbook under its new hash.

Checked against: `systems/posting/editorial/posting_ask/README.md`, `posting_setup/src/posting_setup_chan.c`,
`systems/posting/channels/chan_setup/src/chan_setup_actions.c`, `systems/posting/assist/desk_ask/src/desk_ask_claim.c`,
`apps/desk/ctl/desk_ctl_status.c`, `apps/desk/ctl/desk_ctl_settings_apply.c`, `apps/desk/ctl_cfg/desk_ctl_playbook.c`,
`systems/inbox/mail/inbox_ask/README.md`, `systems/inbox/mail/inbox_setup/src/inbox_setup_actions.c`,
`systems/inbox/sources/submit_ask/README.md`.

## 8. Disagreements between design notes and code

| Note claim | What the code does |
|---|---|
| `records.md` §6, `publish.md` §5: `posting.venue`; 4 subsystems with `watch` | `posting.content`; 3 subsystems with `chan_watch` in `channels` |
| `records.md` §2/§6, `publish.md` §2/§5: emits `notify.raise` `0x0B01` | Emits `channels.alert` or `pub_waits_person`; no `notify.raise` |
| `publish.md` §7: person-only `channels.switch_set` event | `posting_switch_set` needs an active seeded owner |
| `channels.md` §2: Viber cap 768; no mention cap | Viber falls back to 7,000 without descriptor; Instagram caps 20 mentions |
| `channels.md` §2: Viber JPEG 1 MB cap | Checks `.jpg`/`.jpeg` suffix and URL bytes only; no image byte size |
| `publish.md` §1: `pub_live` `confirmed = 0`, read-back sets 1 | `desk_jobs` sets `confirmed = 1` on live with evidence and `UNKNOWN_LOST` (2) on unknown |
| `playbooks.md` §1: guest types post text up to 8,192 B | `guest.input_type_wanted` caps text at 2,048 B (`GUEST_TEXT_MAX`) |
| `reading.md` §8: approved reply swept 90 d after send | Code sweeps 90 d after `approved_utc` (earlier safe anchor) |
| `reading.md` §3: `thread.linked`; `link_thread_person` | `mail.thread_linked`; `inbox_link_thread_person`/`inbox_unlink_thread_person` |
| `reading.md` §9a: `hooksig`, hooks, listener planned | `lib/fmt/hooksig`, `lib/drv/hooks`, `lib/drv/hookserve` exist; not wired |
Checked against: `docs/posting/README.md`, `docs/posting/channels.md`, `docs/posting/desk.md`, `docs/posting/publish.md`,
`docs/posting/reading.md`, `systems/posting/system/README.md`, `systems/posting/assist/desk_jobs/README.md`,
`systems/posting/assist/desk_setup/README.md`, `systems/desk/work/site_rest/README.md`, `systems/inbox/mail/replies/README.md`,
`systems/inbox/mail/messages/README.md`, `systems/inbox/mail/inbox_setup/README.md`.
