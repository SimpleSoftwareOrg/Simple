# Records of the `factory.run` catalog

A header-only helper of the `run` subsystem: the record layouts, sizes and enumerations of its own kinds, except for those
that `run/catalog/run_catalog.h` holds itself (wanted, refused, lost, container, output, screen, clone).

`run/catalog` holds the entries, their order and `run.lock`. It includes and exports `catalog_records.h`, which includes the
nine headers below. A module that needs only a layout can depend on this package alone. What each record means stands in
`run/catalog/README.md`.

| Header | Kinds |
|---|---|
| `run_agent_records.h` | `run.agent.*` |
| `run_brief_records.h` | `run.brief.*` |
| `run_disk_records.h` | `run.disk.*` |
| `run_follow_records.h` | `run.again.asked`, `run.follows`, `run.clone.check` |
| `run_limit_records.h` | `run.start.asked`, `run.limits.set`, `run.limits.reached` |
| `run_order_records.h` | `run.asked`, `run.answered`, `run.discard.wanted`, `run.discarded`, `run.issues.*`, `run.limit` |
| `run_result_records.h` | `run.patch.*`, `run.publish.*`, `run.published`, `run.pull.*`, `run.report.read` |
| `run_said_records.h` | `run.said.*` |
| `run_show_records.h` | `run.show.*` |

- A record of a kind that is in the lock never changes its size or layout. A new kind gets its record here and its entry in `run/catalog`.
- None of the nine headers includes another one. There is no function, no state and no dependency.
