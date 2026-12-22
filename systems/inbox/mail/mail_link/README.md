# mail.mail_link

Pure owner-only explicit thread-to-person linking module for `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no blob bytes, and stores no names, text, or reasons.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md) section 3 and section 6.

## Actions (tool family `inbox`, declared at `{8, 1}`)

| Tool | Name | Role | Args |
|---:|---|---|---|
| 17 | `inbox_link_thread_person` | Active owner only | `thread_id`, `person_id`, `reason`, `confirm` |
| 18 | `inbox_unlink_thread_person` | Active owner only | `thread_id`, `confirm` |

Tools outside `17..18` are ignored here.
Every handled call emits one metadata-only `mail.link_viewed` audit entry and one `mail.call_reply` in the same step.

## Rules and limits

- Owner gate: `CALL_CALLER_PERSON`, active in `mail.inbox_roles`, matching an owner email (ASCII case-insensitive).
  Granted responders and staff receive `Refused: owner access is required.\n`.
  Removed, unknown, or non-person callers receive `Refused: caller not permitted.\n`.
- `inbox_link_thread_person`:
  - `thread_id`: 32 lowercase hex digits, non-zero.
  - `person_id`: integer `>= 1` (`uint32_t`).
  - `reason`: 1 to 128 bytes of valid UTF-8 without ASCII/C1 control characters or whitespace-only text. Never stored or echoed.
  - `confirm`: must equal `link thread <32-hex-thread_id> to person <decimal-person_id>`. Checked before thread lookup
    so wrong or missing confirmation never reveals whether a thread exists.
  - Missing, expired, and erased threads answer `Not found: no such thread.\n` (audit `3 not found`).
  - Unknown or removed persons are refused with `Refused: person is unknown or removed.\n`.
  - Already linked threads are refused with `Refused: thread is already linked to a person.\n`.
  - Success emits `mail.thread_linked` (32 B: `thread_id`, `linked_utc`, `person_id`, `linked_by`) — ids and time only.
- `inbox_unlink_thread_person`:
  - `thread_id`: 32 lowercase hex digits, non-zero.
  - `confirm`: must equal `unlink thread <32-hex-thread_id>`. Checked before thread lookup.
  - Missing, expired, and erased threads answer `Not found: no such thread.\n` (audit `3 not found`).
  - Unlinking an unlinked thread is a no-op (`Unchanged: thread is not linked to a person.\n`).
  - Success emits `mail.thread_unlinked` (32 B: `thread_id`, `unlinked_utc`, `person_id`, `unlinked_by`).
- Clearing rules (folded in `mail.messages`):
  - `mail.thread_erased` clears `person_id` in the same step.
  - `people.removed` (`inbox.foreign` entry 5) clears `person_id` on every thread linked to that person.
  - Retention sweep (`mail.message_removed`) leaves `person_id` unchanged while the thread remains.
- Audit selector `mail.link_audit` (229,416 bytes): separate 2,048-row allowed and refused rings with the 64 single-row
  per-person-per-day cap and folded `rest = 1` row. `action`: `1` `link`, `2` `unlink`.

## Tests

- `tests/mail_link_access_test.c`: active owner gate, granted responder/staff/removed/service refusals, audit cap,
  and out-of-range tool ignore.
- `tests/mail_link_actions_test.c`: link/unlink ids only, confirmation checked before existence, unknown/removed person
  and double-link refusals, reason validation without echo, erase/removal clears, and struct sizes.
- `tests/mail_link_audit_gate_test.c`: ticket, address, tool range, argument tail, role, and caller gate refusals.
- `tests/mail_link_audit_link_args_test.c`: link argument syntax, types, duplicates, bounds, UTF-8, and controls.
- `tests/mail_link_audit_confirm_link_test.c`: link confirmation mismatches and confirmation before existence.
- `tests/mail_link_audit_unlink_args_test.c`: unlink argument syntax, thread bounds, confirmation, not-found, unchanged.
- `tests/mail_link_audit_state_test.c`: unknown/removed persons, missing/expired/erased threads, double link, clears.
- `tests/mail_link_audit_audit_test.c`: stored audit fold refusals, audit rings at caps, folded rows, day bounds.
- `tests/mail_link_audit_privacy_test.c`: linked, unlinked, viewed, and reply events carry no name, text, or reason.
- `tests/mail_link_audit_direct_test.c`: unavailable state, emit failures, reply reserve failure, envelope refusals.
- `tests/mail_link_fuzz.c`: arbitrary JSON, structured arguments, envelope fields, stored events, and direct module calls.
