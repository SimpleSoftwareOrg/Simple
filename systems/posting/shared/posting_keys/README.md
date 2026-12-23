# posting_keys: the closed list of posting keys

One constant table of `keybook_rule` (`lib/fmt/keybook`): which outside-service keys the owners can set, and to which hosts each may
go. It holds no value and never sees one. The key list (`channels/chan_keys`), the secrets holder and the key page all use this table.

| Number | Name | Account | Form | Host |
|---:|---|---|---|---|
| 1 | `TELEGRAM_BOT_TOKEN_TEST` | test | 1 bot token | `api.telegram.org` |
| 2 | `TELEGRAM_BOT_TOKEN` | live | 1 bot token | `api.telegram.org` |
| 3 | `TELEGRAM_STAFF_BOT_TOKEN` | staff | 1 bot token | `api.telegram.org` |

Row 3 is a bot of its own: it only writes the messages about alerts into the staff chat (`channels/notice_send`). The key store refuses
the bot of row 1 or 2 here, and the bot of row 3 there.

## Rules

- A number is for ever: it stands in the event log. Rows are appended, never moved, and a number is never used again.
- No screen, call or file can add a name or change a host. Only a change of this table can.
- Sign-in settings (`ACCESS_*`), website, till and bank keys are not in the table. They stay in the credentials file.
- At most 32 rows (`KEYBOOK_KEYS`).

`posting_keys_rule(number)` gives the row of a number, or `NULL` for a number that no row has.

`tests/posting_keys_test.c` pins number, name, account, form and host of each row by value, and `keybook_rules_ok` accepts the table.
