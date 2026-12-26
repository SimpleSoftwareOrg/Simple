# task.keep

The pure module that holds the factory's tasks (#279). It answers `task.asked` with `task.created` (the next
task number) or `task.refused` (reason 2 when the issue already has a task, reason 1 when 64 tasks are held), and
replies to the `factory_add` call that caused it.

Selectors:

- `task.book` (`task_book`, 17,936 bytes): up to 64 rows in creation order (task number, issue, title), the
  highest task number and a count of refusals. Folded from `task.created` and `task.refused`; rows are never freed.
- `task.waits` (`task_waits`, 136 bytes): the last eight `factory_add` calls (`seq`, `conn`), folded from
  `call.asked`. A `task.asked` whose `cause` matches one gets a `call.reply`; any other gets none.

It also answers `factory_status` (`call.asked` tool 0) with the list: `task N: issue X: TITLE` per line, or
`no tasks`. Control bytes in issue and title show as spaces. A call of a caller class other than a person, the reader or the log (1 to 3) is dropped without a reply.
