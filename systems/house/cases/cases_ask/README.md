# cases.ask

The handler module of the case files' tools (house system 6, `cases` slot 2; feature plan R-10, F536 and F537). It
handles `call.asked` of the subsystem's `call.unwrap_6` and answers in the same step. It reads `house.roles` (17,680
bytes), `cases.book`, `cases.text` and, from F537, `cases.people`, `cases.entries` and `cases.actions` of `cases.file`;
it has no state and a scratch of 109,408 bytes (a 96 KiB argument arena, a 4,096-byte message, the `house_case_facts` it
builds for each decision and the facts of up to 32 linked cases for a profile decision).

| Tool | Action (`house_access`) | Emits |
|---|---|---|
| `open_case` | `create` 4 | `cases.case_set`, `call.reply`, `cases.viewed` |
| `get_case` | `get` 3 | `call.reply`, `cases.viewed` |
| `list_cases` | `list` 1 (rows filtered with `get`) | `call.reply`, `cases.viewed` |
| `grant_case_access` | `grant` 15 | `cases.access_set`, `call.reply`, `cases.viewed` |
| `revoke_case_access` | `revoke` 16 | `cases.access_set` (when there is a grant), `call.reply`, `cases.viewed` |
| `get_cases_status` | `list` 1 | `call.reply`, `cases.viewed` |
| `set_case_person` | `set_person` 14 (owners; a new profile has no facts) | `cases.person_set`, `call.reply`, `cases.viewed` |
| `get_case_person` | `person` 13 (through the cases the profile is part of) | `call.reply`, `cases.viewed` |
| `list_case_people` | `people` 12 (rows filtered with `person`) | `call.reply`, `cases.viewed` |
| `set_case_role` | `update` 5 | `cases.person_role` (unless nothing changes), `call.reply`, `cases.viewed` |
| `relate_cases` | `update` 5 on `case` | `cases.related`, `call.reply`, `cases.viewed` |
| `add_case_entry` | `add_entry` 6 (contribute) | `cases.entry_added`, `call.reply`, `cases.viewed` |
| `list_case_entries` | `get` 3 | `call.reply`, `cases.viewed` |
| `set_case_action` | `add_action` 7 (contribute) | `cases.action_set`, `call.reply`, `cases.viewed` |
| `complete_case_action` | `complete_action` 8 (contribute) | `cases.action_done`, `call.reply`, `cases.viewed` |
| `set_case_outcome` | `set_outcome` 9 (owners) | `cases.outcome_set`, `call.reply`, `cases.viewed` |
| `list_case_bans` | `bans` 10 (the door: every active staff member) | `call.reply`, `cases.viewed` |

At most one of each, so a step either writes the change, the reply and its audit record together or, refused by the
runtime, none of them.

## The order of a call

1. The envelope: a tool number a call can carry (0..159), a caller class 1..3, the address and the argument bytes. A
   broken envelope is dropped without a reply (`call.unwrap_6` checked it already). A tool that is not one of the
   nineteen (a newer version declared it, and this one runs after a rollback) is refused at once with one text; nothing
   is read, written or audited.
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
  old one: cases are kept indefinitely as legal evidence. From F537 owners also see the profiles (of 512), profile roles
  (1,024), links between cases (256), profile text bytes (65,536), entries (1,024), entry text bytes (131,072), actions
  (512), outcomes (256) and action and outcome text bytes (32,768), each with the same 80% warning.
- `get_case` (F537) adds the people of the case with their roles and outcomes, the related cases the caller may see, the
  actions and the number of entries; an erased person of the case is only counted (`People: 1 erased`): no number, role or outcome; sections over the page budget end with `- and more`.
- `set_case_person`: `profile` (none makes a new one with a random id), `alias` 1..64 bytes (required for a new one),
  `description` 0..3,000, `contacts` 0..1,000; an omitted text keeps the old one. Profiles hold aliases, never real names.
  Nothing can check that, so `open_case`, the tools that write free text and their replies tell the writer to use an alias,
  never a real name.
  Only owners make or change them.
- `get_case_person`: the alias, the description and the cases the caller may see with the role and outcome in each;
  contacts are shown to owners only. Staff see a profile only through a case they may view; any other profile is not
  found (audited as refused).
- `list_case_people`: 50 a page from `offset`; owners see every profile, staff the ones they may see. The number of cases behind
  a profile counts only the ones the caller may see.
- `set_case_role`: `case`, `profile`, `role` subject, victim, witness, reporter, staff or none (none removes the profile
  from the case; refused while a ban of the profile from this case stands, tonight or later). A profile is part of at most 32 cases; the files hold 1,024 roles.
- `relate_cases`: `case`, `other`, `related` (default true); at most 256 links.
- `add_case_entry`: `case`, `text` 1..32,000 bytes, `source` staff (default), guest, camera, authority or other. Owners
  and contributors only, so a viewer is refused and a person without a grant does not find the case. Entries are never
  changed or removed; the files hold 1,024 entries and 131,072 text bytes.
- `list_case_entries`: oldest first from `offset`, 50 a page and at most about 24,000 text bytes, so a long entry comes
  alone; `items` is the entries shown.
- `set_case_action`: `case`, `number` (the action's number; none adds the next one), `what` 1..500 bytes (required for a new one), `due`
  YYYY-MM-DD, `assignee` an active directory person; at most 512 actions.
- `complete_case_action`: `case`, `number`, `result` 0..2,000 bytes, `done` (default true; false opens it again).
- `set_case_outcome`: `case`, `profile` (part of the case), `outcome` withdrawn, talked, warned, banned or reported, `day`
  (a new outcome's default is today), `authority` and `reference` 0..160 bytes each: left out, the old text stays; empty,
  it is cleared. A
  ban needs `from` and `until`, its first and last club night, both included. A night is `eutime_night`'s, as in Trade
  and Money: local noon to the next local noon, named by the date it starts on, so a ban until Friday still holds at
  01:00 on Saturday and one from Saturday does not hold yet. Any other outcome ends the ban, and
  carries over the two texts only. The same outcome again is a correction: `day`, `from`, `until`, `scope` and `series`
  left out stay as they were, so only `scope` all widens a ban for a series to every event. The reply states the outcome
  in full: the nights, the events, both texts and the day.
  A new ban has `scope` all (every event, the default) or series with `series` 1 to 4 calendar series ids of 32 hex digits.
  One outcome per profile and case, changed in place; at most 256.
- `list_case_bans`: the bans active this club night of kept cases and profiles: the alias, the last night and the
  scope, never the case. Every active staff member may ask, as the door needs it.
- A call that fails after its access check, on an argument or a full table, is audited as invalid, not as allowed.
- `get_case_audit` (owners): the rows of `cases.audit`, newest first, 50 a page; `show` allowed (default) or refused,
  filters `case`, `profile`, `person`, `from`, `until`. The view is itself audited.
- `erase_case_data` (owners): one `case` or one `profile`, with a `reason` of 1..512 bytes and
  `confirm`, exactly `erase case <id>` or `erase profile <id>`; writes `cases.erased`. Without that text nothing is erased, the
  refusal says which text it needs, and the call is audited as invalid. An erased row leaves the door list, so its bans end
  with it: the refusal states how many bans that are active or still to come would end and until which night the last one
  runs (or none), and the reply how many ended. Both count by the club night, as the door list does, a profile's over all
  its kept cases, and neither names an alias. Both also say how many uploaded files go with a case (F540). `cases.gate` then asks
  the media store to remove the ones no other file shares; copies stay in the backups. Every read treats the target as absent from then on, for owners
  too; a case shows only how many of its people are erased, and the audit keeps the profile's number. `set_case_outcome` and `set_case_role` do not find an
  erased profile, so its old texts are not written again. What people typed in entries, actions and descriptions stays and may still mention an erased
  person: the refusal and the reply say so.
  The reply says that the record stays in the event log and its backups: both keep the erased texts, the reason and every
  audit record (`tools/lake/cases/case_trail.py` was removed on 31 December 2026, last in 63113b7d2). Nothing erases by itself: only a person's call to this
  tool writes `cases.erased` (`only_a_call_can_erase` in `house_system_test`).

The text pools are shared by many rows; a text that does not fit is refused with a clear text, audited as invalid, and
nothing is overwritten or evicted. No argument is named `action`: Front's family `cases` already uses that name to
choose the tool, so an action's number is `number`. The argument readers and the plain words of a reply (days, times,
numbers, status, place and level) are the helper library `cases_words` (F537), kept apart so this module stays under its
2,000 code lines. For the same reason the texts of a case's people, related cases and actions, of a profile and of the list of profiles are in `cases.file`
(F555), together with the rule who may see which profile (`cases_file_access.h`): this module fills in the caller, the day and the books and has no copy of it; each recorded kind has its own emit in `cases_ask_glue.c`. `get_case` lists the case's uploaded files (`cases_media_show.h`, F540); files on
entries, ban photos and the case export are not here yet;
the audit rows themselves are the selector of `cases_audit`.

## Tests

`tests/cases_ask_bench.c` runs the module under `evtest` with `cases.keep`, `cases.file`, `cases.media` and `house.roles` and invented people
(`owner-a`, `staff-a`, `staff-b`, `staff-gone`, `example.com` addresses). `cases_ask_open_test`, `cases_ask_read_test`,
`cases_ask_grant_test` and `cases_ask_full_test` (the full book, grants and texts refuse and keep the old ones; the
status warning at 820 cases and not at 819), `cases_ask_people_test` (profiles, roles, links, who sees a profile, the
full profile, role, link and text tables), `cases_ask_entries_test` (entries within a grant, paging, the full entry and
action tables) and `cases_ask_outcome_test` (outcomes, texts left out and cleared, bans for the door, the full
outcome table), `cases_ask_correct_test` (an outcome set again: what stays, what a new kind drops,
the refusals), `cases_ask_files_test` (a case's own files, newest first, 20 at most; the count when erasing), `cases_ask_absent_test` (marks in every text of a person, then every answer of every tool, for an owner, a viewer and a contributor, after the
person is erased; a new tool without a row there fails), `cases_ask_erase_bans_test` (no ban, an active one, one still to come, one over at the noon after its last
night, a profile banned in two cases) and `cases_ask_nights_test` (a ban around midnight and noon on its first and last night, and on both
nights when summer time changes) pin every reply and
every `viewed` record by value; `cases_ask_fuzz` sends random arguments (with seeds for every tool) to
random tools as random callers and checks that each call writes one reply and one `viewed` record last, at most three
records, and that they fold.
