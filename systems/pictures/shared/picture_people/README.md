# pictures.people

Who may bring in a picture and who may give or take back an OK. It only folds. The default is no.

| Selector | Bytes | Folds |
|---|---:|---|
| `pictures.people` | 9,224 | `people.added`, `email_set`, `removed`, `editorial.posting_editor_set`, `posting_approver_set` |

128 people of 72 bytes (number, active, editor role, approver right, email of at most 64 bytes) and two counts.

## The right

`picture_people_right(book, email, &person)` gives two bits. A person may have both.

| Bit | May | Who |
|---:|---|---|
| 1 | bring in a picture, note, waive | posting editor (role 2) |
| 2 | give and take back an OK | posting approver |

0 is nothing: everybody else. 3 is an editor who is also an approver.

- The email is compared without ASCII case and must be the whole address. An email of nobody or of two active people gives 0. `person` is set only when
  the right is above 0.
- A removed person has 0 at once. A role or approver right taken back counts at once. Nothing is remembered from an earlier look.
- Ask at every entry: the module that writes a decision calls this for the person of that call.

## Order

The order of the log decides, as in posting and in the venue's people. The last entry wins, for giving and for taking away. The time written in an
entry is not read. A right that arrives before the person is kept and gives nothing until the person is added.

## The same answer as posting

The rule mirrors `authorize_action` in `systems/posting/editorial/posting_ask/src/posting_ask_on.c`: approve needs the approver right, a change needs the
editor role. A test of this system may not link a posting module, so the 12 combinations of role and approver right are a table in
`picture_people_posting_test`, copied by hand. A change of `authorize_action` must change that table.

## Refusals

Counted in `unapplied` and changing nothing: person 0 or past 128, an email over 64 bytes, a wrong tail, a role over 2, an approver value over 1, reserved
bytes, and a 65th approver (the limit of posting).

## Tests

`picture_people_right_test`, `picture_people_posting_test` (the 12 combinations above),
`picture_people_wiring_test`, `picture_people_model_fuzz`, `picture_people_bytes_fuzz`.
