# editorial.publications

Pure state and transition-check module for `systems/posting` subsystem `editorial` (scope 1).
It owns the `editorial.publications` selector, computes and checks publication idempotency keys,
checks every transition and actor against the Publication state table in `docs/posting/records.md`,
and fills checked `editorial.pub_*` or `editorial.rejected` events into a caller-provided
`publications_emitted` buffer.

| Part | Content |
|---|---|
| module name | `editorial.publications`; descriptor `publications_module` |
| selector | `editorial.publications` (`publications_book`, 9,213,736 bytes) |
| folds | `editorial.pub_due`, `pub_in_flight`, `pub_live`, `pub_failed`, `pub_unknown`, `pub_waits_person`,
  `rejected`, `channel_set`, `channel_desc`, `channels.address`, `clock.tick`, `clock.wake`, and 11 foreign slots |
| handlers | `editorial.pub_due_checked`, `editorial.pub_due`, 5 `pub_*_report` handlers, `channels.confirmed`,
  `clock.tick`, and 9 cross-subsystem wake handlers |
| slots | 11 (`channels.started`, `ended`, `alert`, `refusal_text`; `assist.job_opened`, `claimed`,
  `lease_expired`, `reported`; `assist.manual_opened`, `link_recorded`, `closed`) |
| reads | `editorial.publications`, `editorial.posts`, `editorial.drafting`, `editorial.rules` |
| emits | `clock.tick` also up to 16 `editorial.pub_due` (see "Posts the queue had no place for"); checked `editorial.pub_*` facts or `editorial.rejected` (duplicate system `pub_due` emits nothing) |
| state | `publications_state` (the book alone); no allocation, no writable globals, no I/O |

## Identity and idempotency

`publications_key` computes `SHA-256(post_id || revision_le32 || channel)` with `lib/fmt/sha256`
and takes the first 16 bytes as `pub_id`.
In `publications_apply_due`, an all-zero `pub_id` is filled with the computed key; any non-zero
`pub_id` that does not match is refused with `PUB_REASON_BAD_KEY`.
When `pub_id` already exists in state `due` and the actor is `system`, `publications_apply_due`
emits the first publication's `editorial.pub_due` again and returns `PUB_REASON_DUPLICATE`.
The fold ignores that duplicate so nothing is overwritten or stored twice.

## Transitions and actors

Every transition matches the Publication state table in `docs/posting/records.md` section 3:

| From | To | Allowed actors | Condition |
|---|---|---|---|
| empty | `due` | `system` | valid key, non-zero `post_id`, `revision >= 1`, `channel` 1..16, `mode` 1..3, `attempt` 0..100, count < 4,096 |
| `due` | `in_flight` | `system`, `worker` | `mode` is API or desk (never manual) |
| `due` | `waits_person` | `system` | `mode` is manual, or `mode` is desk with `reason == EDITORIAL_WAIT_DESK_CONTENT` (5) |
| `due` | `failed` | `system`, `person` | never sent |
| `in_flight` | `live`, `failed`, `unknown` | `system`, `worker` | matching channel |
| `in_flight` | `waits_person` | `system` | `mode` is desk (`stopped` after submit) |
| `live` | `live` | `system` (`confirmed == 1`), `person` | `worker` refused |
| `failed` | `due` | `system` (`retryable == 1`), `person` | `worker` refused |
| `failed` | `waits_person` | `person` | `system` and `worker` refused |
| `failed` | `live` | `person` | `mode` is API and the publication is a change (`due_utc` 0): a refused edit corrected by hand. A failed first post never |
| `unknown` | `live`, `failed` | `system`, `person` | read-back or person |
| `unknown` | `waits_person` | `system` | escalate by outcome class |
| `waits_person` | `live`, `failed`, `due` | `person` | `system` and `worker` refused |

A worker can never move any publication to `due` or `waits_person` (`PUB_REASON_WORKER_FORBIDDEN`).
`channels.ended` with `AUTH_REFUSED` (key missing or refused) changes nothing here: the publication stays `in_flight`,
because `chan_sync` keeps it queued and sends it after a person switches the channel on. A later `LIVE` or
`CONTENT_REFUSED` also settles an `unknown` publication.
Any refused or ignored `pub_*` fold event clears its matching pending slot so no request is re-emitted without bound.
Nothing leaves `live` for any other state (`PUB_REASON_LIVE_TERMINAL`).
Nothing moves `unknown` to `due`, `in_flight`, or `unknown` (`PUB_REASON_UNKNOWN_LOCKED`).
`publications_reason_text` maps each `publications_reason` value to one plain sentence.
`publications_catalog_reason` maps it to an `editorial.rejected` reason code.
`editorial.pub_in_flight.actor` uses `EDITORIAL_FLIGHT_ACTOR_WORKER` (2); it is mapped to
`EDITORIAL_PUB_ACTOR_WORKER` (3) internally.

## Limits and failure cases

| What | Limit | Past the limit |
|---|---|---|
| Publications | 4,096 | `PUB_REASON_FULL` (`EDITORIAL_REJECTED_FULL`); no partial state |
| Index slots | 8,192 | power of two, linear probing with fallback scan |
| Channels | 16 | `PUB_REASON_BAD_CHANNEL` |
| `remote_id` tail | 128 bytes | `PUB_REASON_TOO_LONG` |
| `url` tail | 512 bytes | `PUB_REASON_TOO_LONG` |
| `pub_live` combined tail | 640 bytes | `PUB_REASON_TOO_LONG` |
| Pending live tail | 640 bytes (`remote_id` then `url`) | `PUB_REASON_TOO_LONG` |
| Address cache | 32 slots by `(pub_id, channel)` | oldest slot evicted |
| `error` / `note` tail | 512 bytes | `PUB_REASON_TOO_LONG` |
| `attempt` | 0..100 (`due`), 1..100 (`in_flight`) | `PUB_REASON_BAD_ATTEMPT` |
| `http_status` | 0..599 | `PUB_REASON_BAD_FIELD` |
| `outcome` | 0..10 | `PUB_REASON_BAD_FIELD` |
| `checks_done` | 0..16 | `PUB_REASON_BAD_FIELD` |

No eviction is performed because `docs/posting/records.md` specifies no eviction rule for
publications.
Event timestamps (`created_us`, `changed_us`) are copied directly from `head->time_us`, keeping
`INT64_MIN` when the time is unknown.
All selectors clamp stored counts to 4,096 and stored text lengths to catalog caps.

## Selectors

- `publications_count`, `publications_free`: used and remaining capacity.
- `publications_by_id`, `publications_at`: lookup by `pub_id` or slot index.
- `publications_remote_id`, `publications_url`, `publications_text`: bounded slices of stored text.
- `publications_by_post`: every publication for one `post_id` sorted by `(channel, revision)`.
  Because `editorial.pub_due` does not carry `event_id`, this selector is keyed by `post_id`.
- `publications_waiting_person`: every publication in `waits_person`.
- `publications_typed_by`: whether a number from this actor would count as given by a person.
- `publications_unclear`: whether the answer to this publication's call was lost, before or after a person was asked.
- `publications_unknown_list`: every publication in `unknown` sorted by `next_check_utc` ascending.
- `publications_channel_of`, `publications_outcome_class`: folded channel descriptor lookup.

## Catalog notes

- `editorial.pub_due`, `editorial.pub_unknown`, and `editorial.pub_waits_person` carry no `actor`
  field in `editorial_catalog.h`. Their folds accept any transition permitted to at least one valid
  actor; `publications_apply_*` enforce the exact actor passed in `publications_move`.
- `editorial.pub_due` carries `post_id`, not `event_id`.
- `live -> live` from `system` with empty `remote_id` and `url` keeps the stored address; an empty `url` keeps the
  stored address, and an empty `remote_id` keeps the stored remote id.
- `channels.address` stores a validated URL for a `(pub_id, channel)`; `channels.ended` live combines the stored
  address with its `remote_id` into one `pub_live`, and `channels.confirmed` emits `live -> live` with `confirmed = 1`
  and the stored address, filling an address on a later read-back.
- `editorial.pub_live`, `editorial.pub_failed`, and `editorial.pub_waits_person` reject non-zero
  `reserved` bytes and tail lengths that disagree with fixed-part length fields.

### Who gave the number

Only a number that the service gave as the answer to Simple's own call is Simple's own; only such a message is ever changed or deleted. A
number that a look found is a **possible match**: it is shown to a person, stops a second send, and is used for nothing else.

`publications_record.is_number_typed` says that the stored `remote_id` is not Simple's own: a person gave it, or a look found it. `is_number_found`
says which of the two: it is set for a look. Both are written in one place, where the number is
stored: `publications_note_number`, called by the fold of `editorial.pub_live`. `publications_typed_by` holds the rule and stores nothing;
`pub_follow` asks it about a number that the book does not hold yet. The rows are read from the top, the first that fits decides:

| The number comes from | Mark |
|---|---|
| nobody: the event has none, or it is the one stored already | stays as it is |
| the service's own answer to a send of Simple's (`is_number_answered`) | own |
| the system, for a record whose number a person gave or a look found | as before: a look says that a post with this number exists, not that it is ours |
| a person, for a send | typed |
| an earlier publication of the same post and channel, the newest with this number | the mark of that publication |
| a person, for a change | typed |
| a look, for a send | found |
| the system, for a change whose number is new in its form | the mark of the newest earlier publication with a number |

So a number that a person gave stays typed in every later change that takes it over, and Simple's own number stays its own when a person
only confirms it. `is_number_answered` is set by `channels.ended` of a `SEND` or a `PUBLISH_STEP` in flight, and that call only. A check, a look, a person, a restart and the
answer to an edit never set it, another number from a person clears it. `actor` says who spoke last, so it cannot answer this question.
The marks are in no event: they follow from the events, also in an old log, where a number of a look counts as found too.

A look never replaces a number that is stored already (`publications_keeps_number`), except by its other spelling.
`publications_first_found` answers whether a `pub_live` brings a possible match for the first time: `pub_follow` then tells a person. A person's
`resolve` with the number makes it typed.

Not used yet: a service that names the program that made a post in its list could prove that a found post is Simple's own.

## Desk content check design

The after-approval desk check runs inside `editorial.publications` because it already lives in subsystem `editorial`
and may read `editorial.posts`, `editorial.drafting`, and `editorial.rules` with no new cross-subsystem route.
When `editorial.pub_due` enters `due` with `mode == 3`, the fold queues `PUBLICATIONS_OP_DESK_CHECK` once and the
`editorial.pub_due` handler emits `editorial.clock.wake` (creating no emit cycle back to `editorial.pub_due`).
On the next `clock.tick`, the handler runs `publications_check_desk_post` (`posting_desk_json_build`); if the post has
images, untypeable characters, or exceeds 8,192 bytes, it emits `editorial.pub_waits_person` with reason `5` and a
metadata-only note (counts and field name only, never text), and the `clock.tick` fold pops the pending check once.

## Shared packages

The reason texts, the reason-to-catalog mapping, and the transition rules live in
`systems/posting/shared/posting_pub_rules`. `publications.h` includes its header and re-exports
`publications_reason`, `publications_transition`, and their functions.

### Posts the queue had no place for

A due API publication that the full queue of `channels.sync` did not take stays `due`: it is not failed and not forgotten.
`channels.ended(QUEUE_BUSY)` with a zero `pub_id`, no call and operation `SEND` says that its channel has room again. Every
`due` API publication of that channel which was never started is then marked `PUBLICATIONS_OFFER_AGAIN`, and each `clock.tick`
emits the stored `editorial.pub_due` again for up to 16 of them, with a wake after 1 s while more wait. `channels.started`
marks a publication `PUBLICATIONS_OFFER_TAKEN`, so a started one is never offered.
`channels.ended(CONTENT_REFUSED)` with `call = 0` (refused before a call, for example past the missed limit) moves a `due`
publication to `failed` with the stored `channels.refusal_text`.

### No end is lost

The result of a call waits in the pending list until a `clock.tick` writes it into the book, one per tick and second. The
list has one place for every publication and kind of result (`PUBLICATIONS_PENDING_CAP`, 4,096 x 5 = 20,480), so it cannot be
full, however many calls end in one step. A publication waits with `live` or with `failed`, never with both, so the text of
a result (`ends[4096][640]`) needs one place per publication. The first result of a kind counts; `live` takes the place of a waiting `failed` or
`live`, `failed` never replaces another. A desk job's link stays until its result is written, also when the ring comes round.

The stateless derivations live in `systems/posting/shared/posting_pub_derive`: key and hash derivation,
the bounded hash index helpers, channel view construction and ordering, shared record, channel, pending and
emitted types, and small fold and apply helpers. `publications.h` includes its header and re-exports those
declarations. `../pub_fields` holds the event field bounds checks and pins the shared state, mode,
actor, wait, and rejected constants plus the derive constants against `editorial_catalog.h` with static asserts.

## Files

| File | Content |
|---|---|
| `publications.h` | public types, module descriptor, key, apply, and selectors |
| `src/publications_glue.h`, `src/publications_glue.c` | `ev_module`, fold thunks, selector |
| `src/publications_key.c` | wrappers over the shared hash index, stored-count bounds and slot validation; pins the shared capacities |
| `src/publications_fold.c` | event folds with stored-value bounds checks |
| `src/publications_number.c` | who gave the number of a publication |
| `src/publications_apply.c` | checked transitions emitting `pub_*` or `editorial.rejected` |
| `src/publications_desk.c` | builds and checks a desk channel post through `posting_desk_json` |
| `src/publications_select.c` | bounded selectors and view lookups |
| `src/publications_offer.c` | which due posts the channel queue has not taken, and offering them again |
| `src/publications_links.c` | cross-subsystem folds (`refusals[16]`, `jobs[64]`, `pending[20480]`) and `clock.tick` drain via wake exception |
| `tests/publications_bench.*` | `evtest_kit` bench and seed helpers |
| `tests/publications_*_test.c` | key, transition, fold, offer, selector and burst (64 ends in one step) tests |
| `tests/publications_fuzz.c` | fuzz target folding extreme stored records before requests |
