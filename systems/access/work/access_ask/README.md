# access.ask

The tools for people, acts and keys: arguments, right, rule, in this order. It answers with one `work.answered`, which `access_view` turns into words, and writes at most one more event.

**Five things need a touch and are only asked for**: a new owner, a person into a team, a machine in, a machine out, another paper opener. The act waits for a touch on its page, and no tool here can agree; `access_ask_acts_test` holds it to that. Six things happen at once, without a touch: removing a person or a passkey, ending a session, taking a person out of a team, withdrawing an invitation, refusing an act. `invite` only answers `PAGE` (for `/door/invite`), because the code may stand in no event. An agent may list and ask; why something cannot be asked for it never hears. Someone else's passkey or session, or an act the caller has no right to refuse, is answered like a number that was never given. Openers are asked for by `keyring.opener_asked`; the module `keyring` then asks for the act. No name can be typed in: it would stand in the log in plain text.

**Not here:** the words (`access_view`), the touch (`acts`), whether the public part is a real key (`agebox`).

## Tools

| Tool | Name | Level | Event |
|---|---|---|---|
| 0, 1, 2, 9, 11, 13, 15, 16 | `people_list`, `teams_list`, `invitations_list`, `passkeys_list`, `sessions_list`, `acts_list`, `keys_list`, `openers_list` | normal (signed in, agent) | `work.answered` (`LIST`) |
| 3 | `invite` | normal (owner) | `work.answered` (`PAGE`) |
| 4 | `invitation_withdraw` | normal (owner) | `members.invite_ended` |
| 5 | `person_remove` | normal (whose, owner) | `members.person_removed` |
| 6 | `owner_accept` | touch, `ACTS_NEW_OWNER` (owner; agent twin) | `acts.asked` |
| 7 | `team_add` | touch, `ACTS_INTO_TEAM` (owner; agent twin) | `acts.asked` |
| 8 | `team_take_out` | normal (whose, owner) | `members.team_left` |
| 10 | `passkey_remove` | normal (signed in) | `passkeys.removed` |
| 12 | `session_end` | normal (signed in) | `passkeys.session_ended` |
| 14 | `act_refuse` | normal (whose, owner, team) | `acts.ended` |
| 17 | `opener_machine_in` | touch, `ACTS_MACHINE_IN` (owner; agent twin) | `keyring.opener_asked` |
| 18 | `opener_take_out` | touch, `ACTS_MACHINE_OUT` (owner; agent twin) | `acts.asked` |
| 19 | `opener_replace_paper` | touch, `ACTS_PAPER_OPENER` (owner; agent twin) | `keyring.opener_asked` |
| 20 | `content_open` | normal (signed in, agent) | `looks.asked` |

## Rules

- Envelopes outside range get no answer. Missing scratch, unknown tool, wrong tail length, invalid JSON or a missing read state get `BROKEN`.
- Arguments are checked first with `lib/view/args`. Unknown arguments are refused before field checks.
- Only caller 1 is a person; callers 2 to 5 are agents. Unknown persons calling as caller 1 get `NOT_KNOWN`.
- An agent gets `NOT_POSSIBLE` for every rule refusal.
- `work.answered` is always written before the second event.
- Touch tools check `acts_may_ask`: duplicates return `OPEN_ALREADY` for `acts.asked` tools, missing clock returns `NO_TIME`, and the 17th open act from the same asker returns `TOO_MANY`.
- No handler emits or reads `acts.agreed` or `acts.accepted`.
