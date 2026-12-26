# task.ask

Stateless handler module for the `factory` system. It declares two tools of family `factory`:

- `factory_status` (action `status`, read-only), answered by `task.keep` with the task list;
- `factory_add` (action `add`): it reads `{"issue": 1..99999999, "title": 1 to 200 bytes}` and emits `task.asked`
  (repo `SimpleSoftwareOrg/jui`, branch `main`, priority normal, source cli, no spec, `caller_id` the
  caller's person). A call of a caller class other than a person, the reader or the log (1 to 3) is dropped without a reply.
  Bad arguments get one `call.reply` with `isError` and the reason; `task.keep` answers the rest.

It also answers `caller.ask`. It authenticates nothing: any identity the sign-in admits (any non-empty email)
becomes person 1 over `caller.known`, and an empty email is answered with `caller.refused`. This must be
replaced by a real directory or allow-list before the factory is reachable by anyone but its operator.
