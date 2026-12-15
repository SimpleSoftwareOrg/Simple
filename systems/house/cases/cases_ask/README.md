# cases.ask

The handler module of the case files' tools (house system 6, `cases` slot 2; feature plan R-10, F536). It handles
`call.asked` of the subsystem's `call.unwrap_6` and answers in the same step. It reads `house.roles` (17,680 bytes),
`cases.book` and `cases.text`; it has no state and a scratch of 102,608 bytes (a 96 KiB argument arena, a 4,096-byte
message and the `house_case_facts` it builds for each decision).

| Tool | Action (`house_access`) | Emits |
|---|---|---|
| `open_case` | `create` 4 | `cases.case_set`, `call.reply`, `cases.viewed` |
| `get_case` | `get` 3 | `call.reply`, `cases.viewed` |
| `list_cases` | `list` 1 (rows filtered with `get`) | `call.reply`, `cases.viewed` |
| `grant_case_access` | `grant` 15 | `cases.access_set`, `call.reply`, `cases.viewed` |
| `revoke_case_access` | `revoke` 16 | `cases.access_set` (when there is a grant), `call.reply`, `cases.viewed` |
| `get_cases_status` | `list` 1 | `call.reply`, `cases.viewed` |

At most one of each, so a step either writes the change, the reply and its audit record together or, refused by the
runtime, none of them.

## The order of a call

1. The envelope: a tool of the six, a caller class 1..3, the address and the argument bytes. A broken envelope is
   dropped without a reply (`call.unwrap_6` checked it already).
2. The class check, first: only a person (class 1) who is active in the directory and staff or owner goes on. Anyone
   else is refused with one text and audited as refused.
3. The arguments: one JSON object, unknown names refused; a refusal here is audited as invalid (4).
4. The decision, always `house_access_case` with the case's facts (its grants from `cases.book`, the erased flag) and the
   local day; the grant slot and live levels come from `house_access_grant_slot` and `house_access_grant_level` inside
   it. The answer is the reply, the audit outcome is the `viewed` record's.
5. The act, then the reply, then `cases.viewed` (person, connection, caller class, action, case, rows shown, outcome).

Every call writes exactly one `cases.viewed`: allowed, refused, not found or invalid. Folding them, folding refusals per
person and night into one record after 64, and the separate refusal ring are F538's (`cases.audit`).

## What it says

- Not found is one text and one error for a missing case, an erased one and one the caller may not see:
  `Not found: there is no case N that you may see.` The audit tells them apart (3 not found, 2 refused).
- Owners see the case number `YYYY-nnn` and every grant; a grantee sees the case id, the texts and their own grant only.
- `open_case`: `title` 1..160 bytes without control characters, `description` 0..16,000 (new line and tab allowed),
  `place` inside or outside (required), `night` YYYY-MM-DD not after today, `status` (default open), `assignee` an active
  directory person, `reason` legal evidence (the default) or stated. The reply says the case is kept indefinitely and
  every view and change is recorded. A full book (1,024), a year's 999 numbers or a full text pool are clear refusals.
- `list_cases`: newest first, 50 a page from `offset` 0..1,024; `items` is the rows shown.
- `grant_case_access`: `case`, `person` (an active directory person), `level` view or contribute, `until` YYYY-MM-DD not
  before today (the last day of access). A case grants at most 16 people; the book holds 512 grants.
- `revoke_case_access`: `case`, `person`; with no grant the reply says nothing changed, and the call is still audited.
- `get_cases_status`: no arguments. Owners see the cases (of 1,024), the grants (of 512) and the case text bytes (of
  262,144), each with a warning from 80% full (820 cases, 410 grants, 209,716 bytes); others see how many cases they may
  see. A full table refuses a new case or grant with a clear text, audited as invalid, and never removes or overwrites an
  old one: cases are kept indefinitely as legal evidence.

## Tests

`tests/cases_ask_bench.c` runs the module under `evtest` with `cases.keep` and `house.roles` and invented people
(`owner-a`, `staff-a`, `staff-b`, `staff-gone`, `example.com` addresses). `cases_ask_open_test`, `cases_ask_read_test`,
`cases_ask_grant_test` and `cases_ask_full_test` (the full book, grants and texts refuse and keep the old ones; the
status warning at 820 cases and not at 819) pin every reply and every `viewed` record by value; `cases_ask_fuzz` sends random arguments to
random tools as random callers and checks that each call writes one reply and one `viewed` record last, at most three
records, and that they fold.
