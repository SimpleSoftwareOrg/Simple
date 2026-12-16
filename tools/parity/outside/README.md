# tools/parity/outside

Scripted outside services for the runner (`plan/wave5/port.md` T677a–d). `tools/parity/new` takes a `parity_outside_setup` (which services, 1 iCash, 2 D1, 4 Viva, and the venue's
configuration text) and answers every request to those services from the case's `answer` steps.

## What it does

- **Credentials.** `parity_outside_credentials` writes invented values for every secret of the chosen services
  (`KEY=value` and `<KEY>_HOSTS=<host>`, the host each key goes to: Viva's merchant key
  to `www`, its account client to `accounts`; and with Viva the passage `VIVA_TAKEN_HOSTS=accounts.vivapayments.com,api.vivapayments.com`,
  so the token taken from `accounts` is the bearer at `api`, T677c), then the venue text. None of the values may
  reach the event file, the lake, a blob, the log or a reply: `new_secrets_test` looks for each of them there.
- **Routes.** `parity_outside_route_of` names a request by service and operation, the words of an `answer` step:
  iCash by its method after `/clientapi/v1/` (`operations-list.<status>` by the `OperationStatus` field, lower case;
  `add-sale-item-group.update` when the form edits a group); Viva by its path without the query, `/` written `.`,
  lower case (`api.wallets`); D1 (a POST to a path ending `/query`) as `query.<verb>`, the first word of the body's `sql`
  in lower case (`query.insert`, `query.update`), so a case tells writes from reads; a read (`select` or `with`) of a
  known stream is `query.select.<stream>` by a mark of its statement (`changed`, `events`, `series`, `missing`, `check`,
  `all`), so a case answers each stream whatever order the calls take; `query` alone when the body has no `sql` string
  (`src/outside_d1.c`, T677b). The account and database in the path never name a route.
- **Queue.** An `answer` step for a scripted service is queued; a request takes the first queued answer of its service
  and operation, in step order. A request with none is answered `UNREACHABLE`, not exchanged, and counted.
- **Exchange log.** Each request routed is one line, `<step> <service> <operation> <status> <method> <path> <body>`,
  status 0 when unanswered, the three texts escaped as in a transcript.

## Tests

`outside_route_test` (routes of each service, services not asked for, lengths), `outside_queue_test` (queue order
and room, the credentials, the service digit, the log line), `outside_route_fuzz` (the routes of any request).
