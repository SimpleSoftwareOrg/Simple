CREATE TEMP TABLE belongs AS
SELECT DISTINCT session, run, ticket, source
FROM (
    SELECT unnest(string_split(sessions, ',')) AS session, run, ticket, 'runs' AS source FROM runs
    UNION ALL
    SELECT NULL, run, ticket, 'runs' FROM runs WHERE sessions IS NULL
    UNION ALL
    SELECT session, run, ticket, 'branches' FROM branches
);

CREATE TEMP TABLE session_keys AS
SELECT
    session,
    CASE WHEN count(DISTINCT run) = 1 THEN min(run) END AS run,
    CASE WHEN count(DISTINCT ticket) = 1 THEN min(ticket) END AS ticket,
    count(DISTINCT run) AS runs,
    count(DISTINCT ticket) AS tickets
FROM belongs
WHERE session IS NOT NULL
GROUP BY session;

CREATE TEMP TABLE run_keys AS
SELECT run, CASE WHEN count(DISTINCT ticket) = 1 THEN min(ticket) END AS ticket, count(DISTINCT ticket) AS tickets
FROM belongs
GROUP BY run;

CREATE TEMP TABLE pull_keys AS
SELECT
    regexp_replace(runs.ticket, '-[0-9]+$', '') AS project,
    pull,
    CASE WHEN count(DISTINCT runs.run) = 1 THEN min(runs.run) END AS run,
    CASE WHEN count(DISTINCT belongs.ticket) = 1 THEN min(belongs.ticket) END AS ticket,
    count(DISTINCT runs.run) AS runs
FROM runs
JOIN belongs ON belongs.run = runs.run
WHERE pull IS NOT NULL AND runs.ticket IS NOT NULL
GROUP BY ALL;

CREATE TEMP VIEW found AS
SELECT
    'action' AS record, 'command' AS what, machine, run, ticket, time, session, agent, kind AS name,
    CASE WHEN state = 'ended' THEN coalesce(exit, 'ended') ELSE state END AS state,
    epoch_ms(ended) - epoch_ms(time) AS took_ms, NULL::BIGINT AS amount, NULL::VARCHAR AS account, NULL::VARCHAR AS origin,
    NULL::UBIGINT AS fresh, NULL::UBIGINT AS cache_read, NULL::UBIGINT AS write_5m, NULL::UBIGINT AS write_1h,
    NULL::UBIGINT AS out_text, NULL::UBIGINT AS out_think
FROM lake_commands
UNION ALL BY NAME
SELECT
    'action' AS record, 'call' AS what, machine, run, ticket, coalesce(began, time) AS time, kind AS name,
    CASE WHEN state = 'ended' THEN coalesce(code::VARCHAR, 'ended') ELSE state END AS state, duration_ms::BIGINT AS took_ms
FROM lake_toolcalls
UNION ALL BY NAME
SELECT
    'action' AS record, CASE WHEN category IN ('ctest_results', 'fuzz_run') THEN 'test' ELSE 'step' END AS what,
    machine, run, ticket, time, target AS name, exit::VARCHAR AS state, duration_us // 1000 AS took_ms
FROM lake_actions
UNION ALL BY NAME
SELECT
    'build' AS record, 'job' AS what, machine, run, ticket, time, kind AS name, exit::VARCHAR AS state,
    epoch_ms(ended) - epoch_ms(started) AS took_ms
FROM lake_jobs
UNION ALL BY NAME
SELECT
    'build' AS record, 'build' AS what, machine, run, ticket, time, command AS name,
    CASE success WHEN true THEN 'good' WHEN false THEN 'failed' END AS state, duration_us // 1000 AS took_ms
FROM lake_builds
UNION ALL BY NAME
SELECT 'machine' AS record, 'disk' AS what, machine, run, ticket, time, disk AS name, used_percent AS amount
FROM lake_disks
UNION ALL BY NAME
SELECT 'machine' AS record, 'folder' AS what, machine, run, ticket, time, folder AS name, bytes AS amount
FROM lake_folders
UNION ALL BY NAME
SELECT
    'use' AS record, 'answer' AS what, CASE WHEN time_ms < 253402300800000 THEN epoch_ms(time_ms) END AS time, session, agent, model AS name,
    account, 1 AS amount, fresh, cache_read, write_5m, write_1h, out_text, out_think
FROM lake_answers
UNION ALL BY NAME
SELECT
    'account' AS record, 'account' AS what, min(CASE WHEN time_ms < 253402300800000 THEN epoch_ms(time_ms) END) AS time, session, account AS name,
    account, count(*) AS amount
FROM lake_answers
WHERE account IS NOT NULL
GROUP BY account, session
UNION ALL BY NAME
SELECT
    'run' AS record, 'run' AS what, run, ticket, epoch_ms(started_ms) AS time,
    CASE WHEN parent IS NOT NULL THEN 'goes on from ' || parent ELSE 'new' END AS name,
    coalesce(outcome, CASE WHEN ended_ms IS NULL THEN 'open' END) AS state, ended_ms - started_ms AS took_ms, origin
FROM runs
UNION ALL BY NAME
SELECT
    'alarm' AS record, 'alarm' AS what, epoch_ms(at_ms) AS time, session, agent, concat_ws(' ', alarm, kind) AS name,
    CASE WHEN closed_ms IS NULL THEN 'open' ELSE 'closed' END AS state, closed_ms - at_ms AS took_ms
FROM alarms
UNION ALL BY NAME
SELECT 'result' AS record, kind AS what, machine, run, ticket, time, id AS name, state
FROM lake_things
WHERE kind IN ('ticket', 'review', 'message')
UNION ALL BY NAME
SELECT
    'result' AS record, 'commit' AS what, machine, coalesce(parts.run, pull_keys.run) AS run,
    coalesce(project || '-' || number, pull_keys.ticket) AS ticket, time,
    project || '@' || left(digest, 12) AS name
FROM (SELECT *, unnest(coalesce(string_split(tickets, ','), [NULL])) AS number FROM lake_commits) AS parts
LEFT JOIN pull_keys USING (project, pull);

CREATE TEMP VIEW records AS
SELECT
    found.* REPLACE (
        coalesce(found.run, session_keys.run) AS run,
        coalesce(found.ticket, run_keys.ticket, session_keys.ticket) AS ticket
    ),
    NULL::VARCHAR AS goal
FROM found
LEFT JOIN session_keys ON session_keys.session = found.session
LEFT JOIN run_keys ON run_keys.run = coalesce(found.run, session_keys.run);

CREATE TEMP VIEW machine_records AS
SELECT machine, run, ticket, time, goal, origin, what, name, amount FROM records WHERE record = 'machine';

CREATE TEMP VIEW account_records AS
SELECT machine, run, ticket, time, goal, origin, account, session, amount AS answers FROM records WHERE record = 'account';

CREATE TEMP VIEW run_records AS
SELECT machine, run, ticket, time, goal, origin, name, state, took_ms FROM records WHERE record = 'run';

CREATE TEMP VIEW build_records AS
SELECT machine, run, ticket, time, goal, origin, what, name, state, took_ms FROM records WHERE record = 'build';

CREATE TEMP VIEW action_records AS
SELECT machine, run, ticket, time, goal, origin, what, session, agent, name, state, took_ms FROM records WHERE record = 'action';

CREATE TEMP VIEW use_records AS
SELECT
    machine, run, ticket, time, goal, origin, account, session, agent, name AS model, fresh, cache_read, write_5m, write_1h, out_text, out_think
FROM records
WHERE record = 'use';

CREATE TEMP VIEW alarm_records AS
SELECT machine, run, ticket, time, goal, origin, session, agent, name, state, took_ms FROM records WHERE record = 'alarm';
