# access.work catalog

The catalog of the `work` subsystem of the `access` system (scope 1, kinds from 4096). One entry is its own: `work.answered`, from
`access_ask` to `access_view`; the others come from nine library catalogs under `lib/mod` and so get their numbers. What an entry means
stands in the README of its library.

| Kind | Constant | Entry |
|---|---|---|
| 4096 | `ACCESS_KIND_MEMBERS_OWNERS_SET` | `members.owners_set` |
| 4097 | `ACCESS_KIND_MEMBERS_OWNER_ACCEPTED` | `members.owner_accepted` |
| 4098 | `ACCESS_KIND_MEMBERS_PERSON_ADDED` | `members.person_added` |
| 4099 | `ACCESS_KIND_MEMBERS_PERSON_REMOVED` | `members.person_removed` |
| 4100 | `ACCESS_KIND_MEMBERS_TEAM_JOINED` | `members.team_joined` |
| 4101 | `ACCESS_KIND_MEMBERS_TEAM_LEFT` | `members.team_left` |
| 4102 | `ACCESS_KIND_MEMBERS_INVITE_MADE` | `members.invite_made` |
| 4103 | `ACCESS_KIND_MEMBERS_INVITE_ENDED` | `members.invite_ended` |
| 4104 | `ACCESS_KIND_MEMBERS_PERSON_SEALED` | `members.person_sealed` |
| 4105 | `ACCESS_KIND_MEMBERS_INVITE_SEALED` | `members.invite_sealed` |
| 4106 | `ACCESS_KIND_PASSKEYS_ADDED` | `passkeys.added` |
| 4107 | `ACCESS_KIND_PASSKEYS_USED` | `passkeys.used` |
| 4108 | `ACCESS_KIND_PASSKEYS_REFUSED` | `passkeys.refused` |
| 4109 | `ACCESS_KIND_PASSKEYS_REMOVED` | `passkeys.removed` |
| 4110 | `ACCESS_KIND_PASSKEYS_SESSION_OPENED` | `passkeys.session_opened` |
| 4111 | `ACCESS_KIND_PASSKEYS_SESSION_KEPT` | `passkeys.session_kept` |
| 4112 | `ACCESS_KIND_PASSKEYS_SESSION_ENDED` | `passkeys.session_ended` |
| 4113 | `ACCESS_KIND_ACTS_ASKED` | `acts.asked` |
| 4114 | `ACCESS_KIND_ACTS_AGREED` | `acts.agreed` |
| 4115 | `ACCESS_KIND_ACTS_ENDED` | `acts.ended` |
| 4116 | `ACCESS_KIND_ACTS_ACCEPTED` | `acts.accepted` |
| 4117 | `ACCESS_KIND_ACTS_NOT_COUNTED` | `acts.not_counted` |
| 4118 | `ACCESS_KIND_KEYRING_KEY_CHANGED` | `keyring.key_changed` |
| 4119 | `ACCESS_KIND_KEYRING_KEY_USED` | `keyring.key_used` |
| 4120 | `ACCESS_KIND_KEYRING_KEY_STALE` | `keyring.key_stale` |
| 4121 | `ACCESS_KIND_KEYRING_OPENER_ASKED` | `keyring.opener_asked` |
| 4122 | `ACCESS_KIND_KEYRING_OPENER_ADDED` | `keyring.opener_added` |
| 4123 | `ACCESS_KIND_KEYRING_OPENER_REMOVED` | `keyring.opener_removed` |
| 4124 | `ACCESS_KIND_KEYRING_BOOK_LOCK_WANTED` | `keyring.book_lock_wanted` |
| 4125 | `ACCESS_KIND_KEYRING_BOOK_LOCKED` | `keyring.book_locked` |
| 4126 | `ACCESS_KIND_KEYRING_BOOK_NOT_LOCKED` | `keyring.book_not_locked` |
| 4127 | `ACCESS_KIND_KEYRING_BOOK_COPIED` | `keyring.book_copied` |
| 4128 | `ACCESS_KIND_LOOKS_ASKED` | `looks.asked` |
| 4129 | `ACCESS_KIND_LOOKS_NOTED` | `looks.noted` |
| 4130 | `ACCESS_KIND_CALLER_ASK` | `caller.ask` |
| 4131 | `ACCESS_KIND_CALLER_KNOWN` | `caller.known` |
| 4132 | `ACCESS_KIND_CALLER_GONE` | `caller.gone` |
| 4133 | `ACCESS_KIND_CALLER_REFUSED` | `caller.refused` |
| 4134 | `ACCESS_KIND_CALL_ASKED` | `call.asked` |
| 4135 | `ACCESS_KIND_CALL_REPLY` | `call.reply` |
| 4136 | `ACCESS_KIND_DECLARE_ROW` | `declare.row` |
| 4137 | `ACCESS_KIND_CLOCK_TICK` | `clock.tick` |
| 4138 | `ACCESS_KIND_CLOCK_WAKE` | `clock.wake` |
| 4139 | `ACCESS_KIND_CALLER_ASK_SEALED` | `caller.ask_sealed` |
| 4140 | `ACCESS_KIND_CALLER_KNOWN_SEALED` | `caller.known_sealed` |
| 4141 | `ACCESS_KIND_CALLER_REFUSED_SEALED` | `caller.refused_sealed` |
| 4142 | `ACCESS_KIND_WORK_ANSWERED` | `work.answered` |

**These numbers stand in every event file of an application with this system.** A new entry goes to the end; no line here ever moves or goes
away. So the entries of one library may stand in two places, as those of `caller` do.

- All of `members`, `passkeys`, `acts`, `keyring` and `looks` is listed. A module that writes one of these events needs its number.
- Of `call` only `asked` and `reply` are listed. Its other entries belong to the front of a server and to the foreign catalog of a system.
- The last field of `work.answered`, `spare`, is always 0 today and plain, never reserved: a range may grow, a role may not.
- `acts.agreed` is only the note that a person touched. Who waits for a yes listens to `acts.accepted`.

`access_work.lock` is the output of `python3 -I -B tools/evlock.py write systems/access/work/catalog`. `access_work_lock_test` checks the layout, the
lock, that every entry of the first five libraries has exactly one number, and each number above.
