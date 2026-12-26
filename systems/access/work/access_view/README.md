# access.view

What a person reads about people, acts and keys. One `call.reply` for each call of `access_ask`.

**R15:** each row is asked of `lib/view/sight` first; what this person may not see is left out, also from the count. People stand here by number only, because an answer is stored; the window or the page puts the name to it. A member sees only themselves in a team: other people are not theirs to see.

**A call that asks for a touch is answered when its `acts.asked` is there**, with the address of the page; when the keyring asks for no act, the call gets no answer here and ends at the limit of its caller. `work.taken` keeps who agreed to each place in a team, from `acts.accepted`. A key is never shown with its value or a length.

**Not here:** rights (`access_ask`), screens, opening sealed names (`personkeys`).

## State and answers

- `work.pending` tracks one call that returned `ACCESS_WAITS` (`conn`, `call`, `middle`).
- `keyring.opener_asked` and `looks.asked` record `middle` when `head->cause == call`.
- `acts.asked` (part 3 or 4) answers the waiting call with `/door/act/<seq>` when `head->cause` is `call` or `middle`.
- `looks.noted` answers when `middle != 0` and `asked == middle`, with the number of the note and never the content.
- `work.taken` keeps up to 1024 `(act, reference, by_person)` rows from `acts.accepted` of kind `ACTS_INTO_TEAM`, and drops rows on `members.team_left`.

## Lists and screens

- Eight lists (`people`, `teams`, `invitations`, `passkeys`, `sessions`, `acts`, `keys`, `openers`) render plain UTC text and screen rows.
- People, projects, acts and keys are walked by ascending number using `after`. The other lists follow state order.
- An owner sees all people, teams, open invitations, keys, openers and open non-question acts, but only their own passkeys and good sessions.
- An agent sees no rows. Openers are hidden from agents because sight answers without content.
- Acts use `acts_listed` (leaving out part 1) and skip acts that are over. For `ACTS_NEW_VERSION`, `whose` is a project and shares only with members of its team.
- Text output stays within 24,000 bytes minus 96 bytes for the continuation line. Data output for acts stops when `builder->used` exceeds 63,265 bytes and emits `rows_rest`.
- `access_view_table_of` returns the `rows_table` for the eight list tools and `NULL` for all other tools.
