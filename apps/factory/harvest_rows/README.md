# apps/factory/harvest_rows

The process row `docker-harvest` (#306), made from the run's own container spec: the same image, limits and mounts, without the
model key mount and without the env file, with the command `factory-harvest` and the name `<run prefix>-harvest-<run id>`.

The request of the harvest carries a step id, so no piece may take the request's run id. Every run id piece is a number from the
request instead, and `run.result` sends the run id once per piece: `HARVEST_ROWS_IDS` (the name and the three per-run mounts).
A spec with another count is refused.

The harvest container keeps the run's network but gets no key. A profile without network is a follow-up.
