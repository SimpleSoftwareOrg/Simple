# apps/factory/harvest_rows

The process row `docker-harvest` (#306), made from the run's own container spec: the same image, CPU and process limits and mounts, without the
model key mount and without the env file, with the command `factory-harvest` and the name `<run prefix>-harvest-<run id>`.

Its memory is its own, `HARVEST_ROWS_MEMORY_MIB` (2 GiB): it runs `git add` and `git diff`, not an agent. `image/tests/image_test.sh`
harvests a patch of the largest allowed size under that limit.

The request of the harvest carries a step id, so no piece may take the request's run id. Every run id piece is a number from the
request instead, and `run.result` sends the run id once per piece: `HARVEST_ROWS_IDS` (the name and the three per-run mounts).
A spec with another count is refused.

The harvest has no network (`--network=none`), whichever engine ran, and gets no key and no login. An agent can leave a copy of its login in the clone or
in the cache, and git reads objects and an index that the agent wrote. It needs no network: its own git folder has no remote.
