# Rules for coding agents in Simple

The rules in [c-rigor-gate/AGENTS.md](https://github.com/Mivr/c-rigor-gate/blob/main/AGENTS.md) apply in full.
Repository-specific additions:

1. **Static memory.** No allocation, ever: `malloc` and friends are denied. Every module takes caller storage; the
   only mutable static data lives in a system's composition root.
2. **Layout.** Library modules live in `lib/<tier>/<module>/` (tiers: base, ds, rt, fmt, io, ui, sim). System modules
   live in `systems/<system>/<subsystem>/<module>/`. `lib/**` never depends on `systems/**`. Each module has one
   public header, its `src/`, its `tests/` and one `BUCK`.
3. **Library rules.** A library module is generic: capacity at init, no system types, no system strings, its own
   tests through its public header only.
4. **Events only between modules of a system.** Modules are pure; state is folds over the event log; I/O happens
   only in adapters. See [docs/architecture.md](docs/architecture.md).
5. **This repository is public.** No token, key, password, real address, hostname, tunnel or account identifier,
   deployment schedule or personal data in the repo, its tests, fixtures, logs or reports. Fakes only. Deployment
   instances live in a separate private repository.
6. **No deploy waits for a time.** A deploy, a release or a merge follows an event: a finished and green change, a report of a user, a metric. Never
   the clock: no quiet hours, no window, no closed days, no scheduled deploy, no hold until a date. Do not propose such a wait, and do not build or
   keep code, workflows or settings for it. What may refuse a deploy or take it back is what is seen of it: a red check, the rehearsal, health, the watch.

**Before you write a container or a helper, look whether it exists.** Run
`sh tools/librarysheet/librarysheet.sh index` (one line per module of `lib/`; `index ds fmt` for some tiers),
then `sh tools/librarysheet/librarysheet.sh show NAME...` for signatures.
