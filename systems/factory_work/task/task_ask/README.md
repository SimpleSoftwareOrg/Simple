# task.ask

Stateless handler module for the `factory` system. It declares the single read-only tool `factory_status`
(family `factory`, action `status`) and answers every `call.asked` with the fixed text `no tasks` over
`call.reply`, keeping no stored state of its own.

It also answers `caller.ask`. It authenticates nothing: any identity the sign-in admits (any non-empty email)
becomes person 1 over `caller.known`, and an empty email is answered with `caller.refused`. This must be
replaced by a real directory or allow-list before any tool that reads or changes state (#279).
