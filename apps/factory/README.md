# factory

The `factory` application shell (part one): its app declaration (`apps/factory/app`), its binary
(`apps/factory/root`), and two systems (`systems/factory_work`, named `factory`; `systems/factory_front`,
named `factory_front`).

Three lock files are permanent: `factory.task` (scope 1), `factory.foreign` (scope 15), and `factory_front.mcp`
(scope 1), along with the order of their entries. `factory.task` holds the factory's first own entries,
`task.asked`, `task.created` and `task.refused` (#279).

## Tasks

`factory_add` (action `add`) asks for a task for a JUI issue; `task.keep` creates it or refuses it, and
`factory_status` (action `status`) lists the tasks held. At most 64 tasks are held, and none is freed yet.

## Screen

The binary also serves JUI's skeleton screen (#280) on the Unix socket `<--dir>/ui.sock`: a count and an Add
button. Each Add press is one `screen.pressed` event, and every connected client gets the new count. The count
survives a restart because it is folded from the event file. Only the operator's own user can connect (mode
`0600`); there is no sign-in on this socket.

## Before wider use

The caller answer in `task.ask` admits every signed-in email as one fixed person (person 1), so anyone who can
sign in can add tasks. That answer must be replaced by a real directory or allow-list before the factory is
reachable by anyone but its operator. Deploy it only with `ACCESS_MODE` enforce (the default); log mode admits
any claimed email.
