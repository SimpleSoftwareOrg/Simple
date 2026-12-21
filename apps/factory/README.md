# factory

The `factory` application shell (part one): its app declaration (`apps/factory/app`), its binary
(`apps/factory/root`), and two systems (`systems/factory_work`, named `factory`; `systems/factory_front`,
named `factory_front`).

On merge, three lock files become permanent: `factory.task` (scope 1), `factory.foreign` (scope 15), and
`factory_front.mcp` (scope 1), along with the order of their present entries. All three hold library entries
only; no event kind defined by the factory itself exists yet.

## Before real tools

The caller answer in `task.ask` admits every signed-in email as one fixed person (person 1). That answer must
be replaced by a real directory or allow-list before any tool that reads or acts (#279). Deploy it only with `ACCESS_MODE` enforce (the default); log mode admits any claimed email.
