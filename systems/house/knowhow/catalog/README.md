# house.knowhow catalog

The catalog of the `knowhow` subsystem of `house` (system 6, slot 1; feature plan R-9, F532). Scope 1, kinds from 4,096.
F532 declares the catalog and the system around it; the modules that emit and fold these facts come with F533 (create,
update, get, list, search, history, restore), F534 (links, check, stale, archive, require, read) and F535 (attach).
`knowhow.required_set` carries Venue staff positions and the roles of `staff.contracts_role_set`; there is no
person-to-contract route into House (lead ruling). `knowhow.readers_set` (F534, entry 17) carries required reading of
everyone or of up to 16 named directory people (the person numbers of `house.roles`), so required reading works while
no role is set (live House has none until an owner sets them with labour `set_role`).

| Index | Kind | Entry | Border | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `KNOWHOW_ARTICLE_SET` 4096 | `knowhow.article_set` | internal | 24 (`knowhow_article_set`) | title, body, steps, tags: 60,000 |
| 1 | `KNOWHOW_BODY_STORED` 4097 | `knowhow.body_stored` | internal | 48 (`knowhow_body_stored`) | none |
| 2 | `KNOWHOW_MEDIA_ATTACHED` 4098 | `knowhow.media_attached` | internal | 16 (`knowhow_media_attached`) | caption: 512 |
| 3 | `KNOWHOW_LINKED` 4099 | `knowhow.linked` | internal | 16 (`knowhow_linked`) | none |
| 4 | `KNOWHOW_CHECKED` 4100 | `knowhow.checked` | internal | 16 (`knowhow_checked`) | none |
| 5 | `KNOWHOW_ARCHIVED` 4101 | `knowhow.archived` | internal | 12 (`knowhow_archived`) | none |
| 6 | `KNOWHOW_REQUIRED_SET` 4102 | `knowhow.required_set` | internal | 16 (`knowhow_required_set`) | none |
| 7 | `KNOWHOW_READ` 4103 | `knowhow.read` | internal | 12 (`knowhow_read`) | none |
| 8 to 12 | 4104 to 4108 | `clock.tick`, `call.asked`, `call.reply`, `declare.row`, `clock.wake` | library | | |
| 13 to 15 | 4109 to 4111 | `io.blob_part`, `io.blob_close`, `io.blob_stored` | library | | |
| 16 | `KNOWHOW_VERSION_WANTED` 4112 | `knowhow.version_wanted` | internal | 64 (`knowhow_version_wanted`) | none |
| 17 | `KNOWHOW_READERS_SET` 4113 | `knowhow.readers_set` | internal | 76 (`knowhow_readers_set`) | none |

Libraries: `clock`, `call`, `declare`, `io`. The `io` entries are for the article texts written as blobs (F533): the
blob row of the root takes `io.blob_part` and `io.blob_close` with the `io.blob_stored` reply of this scope.

## Fields

Every id (`article`, `version`, `media`, `target`) and every person (`editor`, `checker`, `person`, a directory person
of Venue `people`) is 1..4,294,967,295. Every `reserved` field is zero.

| Entry | Fields |
|---|---|
| `knowhow.article_set` | `article` u32, `version` u32, `editor` u32, `category` u16 0..255 (0 none), `access` u8 1 staff, 2 owners, `flags` u8 0..1 (bit 0: this version restores an earlier one), `title_bytes` u16 1..160, `body_bytes` u16 0..60,000, `steps_bytes` u16 0..16,000, `tags_bytes` u16 0..512; the four texts follow in that order, together at most 60,000 bytes (the Markdown subset of the plan) |
| `knowhow.body_stored` | `article`, `version`, `bytes` u32 1..60,000 (the blob's length), `reserved` u32, `hash` u8[32] (the blob's SHA-256) |
| `knowhow.media_attached` | `article`, `media`, `editor`, `caption_bytes` u16 0..512, `attached` u8 0 detached, 1 attached, `reserved` u8; the caption follows |
| `knowhow.linked` | `article`, `target` (the other article), `editor`, `linked` u8 0 unlinked, 1 linked, `reserved` u8[3] |
| `knowhow.checked` | `article`, `version` (the version found current), `checker`, `day` i32 10,957..47,481 (2000-01-01..2099-12-31, Money's night range) |
| `knowhow.archived` | `article`, `editor`, `archived` u8 0 back in use, 1 archived, `reserved` u8[3] |
| `knowhow.required_set` | `article`, `editor`, `positions` u32 (bit p-1: staff position p, Venue `staff` positions 1..32), `roles` u8 0..3 (bit 0 bar, bit 1 door: the staff roles of `staff.contracts_role_set`), `reserved` u8[3] |
| `knowhow.read` | `article`, `version`, `person` |
| `knowhow.readers_set` | `article`, `editor`, `everyone` u8 0..1, `count` u8 0..16, `reserved` u8[2], `people` u32[16] (the first `count` are distinct directory people, the rest zero); replaces the article's everyone flag and named readers |
| `knowhow.version_wanted` | `ticket` (the asking call's `call_ticket`: `conn` u64, `person` u32 1.., `tool` u16 0..159, `caller` u8 1..3, `reserved` u8), `article`, `version`, `offset` u32 0..60,000 (where the shown body starts), `bytes` u32 1..60,000 (the blob's length), `hash` u8[32] (the blob of that version) |

## Rulings and choices (F532)

- Field names of one or two letters are not allowed in this repository, so the plan's `from`/`to` of `knowhow.linked`
  are `article`/`target` and the plan's `by` of `knowhow.checked` is `checker`.
- Every change carries its actor (`editor`) next to the plan's fields, as the R-10 review asks of House's facts.
- `knowhow.media_attached`, `knowhow.linked` and `knowhow.archived` carry a 0/1 field so that the same kind can undo
  itself (detach, unlink, unarchive); the plan lists only the forward action.
- The time of a fact is its head's time; no entry repeats it.
- `knowhow.version_wanted` (a fixup of F532 made with F533) is a step of a call, not a fact of the base: a handler
  reads a blob only when its 32-byte hash is in the payload of the record it handles (`lib/rt/evstep`), and a
  `call.asked` carries no hash. So the module that answers `get` with a version, or `restore`, emits this record with
  the version's hash from `knowhow.book` and reads the blob in its handler, in the same cascade.
- Every entry is internal. A border is not part of an entry's hash, so a later task may make one external without a new
  entry when a route out of House needs it.

The lock is produced by `python3 -I -B tools/evlock.py write systems/house/knowhow/catalog`.

## The tool table

`knowhow_table` holds thirteen tools: row 0 `get_knowhow_status` (read-only), answered by `knowhow.status` (F532), and the
article tools F533 and F534 appended, answered by `knowhow.ask`: 1 `create_knowhow_article`, 2 `update_knowhow_article`, 3
`get_knowhow_article` (read-only), 4 `list_knowhow_articles` (read-only), 5 `search_knowhow` (read-only), 6
`get_knowhow_history` (read-only), 7 `restore_knowhow_version`, 8 `link_knowhow_articles`, 9 `check_knowhow_article`, 10
`archive_knowhow_article`, 11 `require_knowhow_reading`, 12 `mark_knowhow_read`. F534 added no entry. `get_knowhow_article` accepts `piece` (0 to 4095) after `offset`. `list_knowhow_articles`
accepts `to_read` and `newest` before `offset`; `create_knowhow_article` documents that staff may create staff articles
and owners-only articles need an owner.

## Files

| File | Content |
|---|---|
| `knowhow_catalog.h`, `knowhow_catalog.c` | the payloads, kinds, limits and the catalog |
| `knowhow_table.c` | the tool rows |
| `knowhow.lock` | the lock |
| `tests/knowhow_lock_test.c` | the layout and the lock through `lib/rt/evcat` |
| `tests/knowhow_entries_test.c` | name, scope, kinds, libraries, sizes, the text tails at their limits and one past, every bound at its limit and one past |
