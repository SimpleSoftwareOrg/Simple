CREATE TEMP TABLE trail AS
SELECT *
FROM records
WHERE
    record NOT IN ('machine', 'account')
    AND (
        CASE getvariable('way') WHEN 'session' THEN session WHEN 'run' THEN run ELSE ticket END = getvariable('name')
        OR (
            getvariable('way') = 'session' AND record = 'run'
            AND run IN (SELECT run FROM belongs WHERE session = getvariable('name'))
        )
    )
QUALIFY what <> 'commit' OR row_number() OVER (PARTITION BY what, name ORDER BY ticket) = 1;

CREATE TEMP VIEW trail_lines AS
SELECT
    strftime(time, '%Y-%m-%dT%H:%M:%SZ') AS time, what, coalesce(run, 'without a run') AS run, session, agent, name, state, took_ms, answers,
    fresh, cache_read, write_5m, write_1h, out_text, out_think
FROM (
    SELECT time, what, run, session, agent, name, state, took_ms
    FROM trail
    WHERE record <> 'use' AND what <> 'step'
    UNION ALL BY NAME
    SELECT
        max(time) AS time, 'tokens' AS what, run, session, agent, name, account AS state, count(*) AS answers, sum(fresh) AS fresh,
        sum(cache_read) AS cache_read, sum(write_5m) AS write_5m, sum(write_1h) AS write_1h, sum(out_text) AS out_text,
        sum(out_think) AS out_think
    FROM trail
    WHERE record = 'use'
    GROUP BY run, session, agent, name, account
) AS lines
ORDER BY lines.time NULLS LAST, what, run, session, agent, name, state, took_ms;

CREATE TEMP TABLE session_sums AS
SELECT
    session, count(*)::HUGEINT AS answers, sum(fresh) AS fresh, sum(cache_read) AS cache_read, sum(write_5m) AS write_5m,
    sum(write_1h) AS write_1h, sum(out_text) AS out_text, sum(out_think) AS out_think
FROM trail
WHERE record = 'use'
GROUP BY session;

CREATE TEMP VIEW trail_sessions AS
SELECT session_sums.*, report.list_price, report.unpriced
FROM session_sums
LEFT JOIN report ON report.dimension = 'session' AND report.name = session_sums.session
ORDER BY session;

CREATE TEMP VIEW trail_without_run AS
SELECT what, count(*) FILTER (here) AS here, count(*) FILTER (NOT here) AS everywhere
FROM (
    SELECT what, false AS here FROM records WHERE run IS NULL AND what IN ('command', 'call', 'job', 'build', 'test', 'answer')
    UNION ALL
    SELECT what, true FROM trail WHERE run IS NULL AND what IN ('command', 'call', 'job', 'build', 'test', 'answer')
)
GROUP BY what
ORDER BY what;

CREATE TEMP VIEW trail_scope AS
SELECT DISTINCT session, run
FROM belongs
WHERE CASE getvariable('way') WHEN 'session' THEN session WHEN 'run' THEN run ELSE ticket END = getvariable('name');

CREATE TEMP VIEW trail_holes AS
SELECT hole, about
FROM (
    SELECT 1 AS place, 'run-without-session' AS hole, run AS about
    FROM trail_scope
    GROUP BY run
    HAVING run IS NOT NULL AND count(session) = 0
    UNION ALL
    SELECT DISTINCT 2, 'session-without-commands', session
    FROM trail_scope
    WHERE session IS NOT NULL AND session NOT IN (SELECT session FROM lake_commands WHERE session IS NOT NULL)
    UNION ALL
    SELECT DISTINCT 3, 'session-without-answers', session
    FROM trail_scope
    WHERE session IS NOT NULL AND session NOT IN (SELECT session FROM lake_answers WHERE session IS NOT NULL)
    UNION ALL
    SELECT 4, 'sessions-in-two-runs', count(*)::VARCHAR FROM session_keys WHERE runs > 1 HAVING count(*) > 0
    UNION ALL
    SELECT 5, 'sessions-with-two-tickets', count(*)::VARCHAR FROM session_keys WHERE tickets > 1 HAVING count(*) > 0
    UNION ALL
    SELECT 6, 'runs-with-two-tickets', count(*)::VARCHAR FROM run_keys WHERE tickets > 1 HAVING count(*) > 0
    UNION ALL
    SELECT 7, 'pulls-of-two-runs', count(*)::VARCHAR FROM pull_keys WHERE runs > 1 HAVING count(*) > 0
    UNION ALL
    SELECT 8, 'steps-not-shown', count(*)::VARCHAR FROM trail WHERE what = 'step' HAVING count(*) > 0
    UNION ALL
    SELECT 9, 'tokens-differ', session_sums.session
    FROM session_sums
    LEFT JOIN report ON report.dimension = 'session' AND report.name = session_sums.session
    WHERE
        (session_sums.answers, session_sums.fresh, session_sums.cache_read, session_sums.write_5m, session_sums.write_1h,
         session_sums.out_text, session_sums.out_think)
        IS DISTINCT FROM
        (report.answers, report.fresh, report.cache_read, report.write_5m, report.write_1h, report.out_text, report.out_think)
)
ORDER BY place, about;
