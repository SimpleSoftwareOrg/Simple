CREATE VIEW questions AS SELECT * RENAME (local_day AS day) FROM read_parquet(getvariable('lake') || '/questions/*/questions-*.parquet');

CREATE VIEW runs AS SELECT * RENAME (local_day AS day) FROM read_parquet(getvariable('lake') || '/runs/*/runs-*.parquet');

CREATE MACRO work_of(run, time, number) AS CASE WHEN run = '-' THEN chr(9) || epoch_ms(time) || ' ' || number ELSE run END;

CREATE VIEW steps AS
SELECT
    project, name, version, corner, key, said, place, time, number, day, work_of(run, time, number) AS work,
    place IN ('edit', 'after landing') AS counted
FROM runs
WHERE place <> 'trial of old code' AND said IN ('red', 'green', 'left out');

CREATE VIEW red_stories AS
SELECT steps.*
FROM steps JOIN (SELECT DISTINCT project, work, name FROM steps WHERE said = 'red') AS red USING (project, work, name);

CREATE VIEW episodes AS
WITH red_or_green AS (
    SELECT *, lag(said) OVER turn AS said_before, lag(time) OVER turn AS time_before
    FROM red_stories
    WHERE said <> 'left out'
    WINDOW turn AS (PARTITION BY project, work, name ORDER BY time, number)
)
SELECT *, sum(CAST(said = 'red' AND (said_before IS DISTINCT FROM 'red' OR time > time_before + INTERVAL 24 HOUR) AS INTEGER))
    OVER (PARTITION BY project, work, name ORDER BY time, number) AS episode
FROM red_or_green;

CREATE VIEW causes AS
WITH ends AS (
    SELECT project, work, name, episode, max(time) FILTER (WHERE said = 'red') AS last_red,
        min({'time': time, 'number': number}) FILTER (WHERE said = 'green') AS green
    FROM episodes
    WHERE episode > 0
    GROUP BY ALL
), reds AS (
    SELECT project, work, name, episode, key, min({'time': time, 'number': number}) AS red,
        arg_min(place, {'time': time, 'number': number}) AS first_place, arg_min(day, {'time': time, 'number': number}) AS first_day,
        arg_min({'version': version, 'corner': coalesce(corner, 1), 'day': day}, {'time': time, 'number': number}) FILTER (WHERE counted) AS row
    FROM episodes
    WHERE said = 'red'
    GROUP BY ALL
), ended AS (
    SELECT reds.*, last_red, CASE WHEN green.time <= last_red + INTERVAL 24 HOUR THEN green END AS green
    FROM reds JOIN ends USING (project, work, name, episode)
), changes AS (
    SELECT ended.project, ended.work, ended.name, ended.episode, ended.key,
        list_distinct(flatten(list(string_split(questions.changed, ',')))) AS changed
    FROM ended
    JOIN questions ON questions.project = ended.project AND questions.run = ended.work
        AND {'time': questions.time, 'number': questions.number} > ended.red
        AND {'time': questions.time, 'number': questions.number} <= ended.green
    WHERE questions.place <> 'trial of old code'
    GROUP BY ALL
)
SELECT ended.*, CASE
        WHEN green IS NULL AND (SELECT max(time) FROM questions) > last_red + INTERVAL 24 HOUR THEN 'given up'
        WHEN green IS NULL THEN 'open'
        WHEN list_contains(changed, 'product') THEN 'catch'
        WHEN list_contains(changed, '-') THEN 'not known'
        WHEN list_has_any(changed, ['test', 'check or policy', 'exception']) THEN 'false alarm'
        WHEN changed = ['nothing'] THEN 'unsteady'
        ELSE 'not known'
    END AS came_of_it
FROM ended LEFT JOIN changes USING (project, work, name, episode, key);

CREATE VIEW figures AS
WITH sums AS (
    SELECT project, name, version, coalesce(corner, 1) AS corner,
        count(*) FILTER (WHERE ran) AS runs,
        count(*) FILTER (WHERE said = 'left out') AS left_out,
        count(*) FILTER (WHERE said IN ('did not build', 'machine failed')) AS not_run,
        count(wait_ms) FILTER (WHERE ran) AS wait_timed,
        count(cpu_ms) FILTER (WHERE ran) AS cpu_timed,
        least(coalesce(sum(greatest(wait_ms, 1)) FILTER (WHERE ran AND wait_ms IS NOT NULL), 0), 9223372036854775807) AS wait_ms,
        least(coalesce(sum(greatest(cpu_ms, 1)) FILTER (WHERE ran AND cpu_ms IS NOT NULL), 0), 9223372036854775807) AS cpu_ms,
        coalesce(min(day) FILTER (WHERE ran), 0) AS began,
        coalesce(max(day) FILTER (WHERE ran), 0) AS last
    FROM (SELECT *, said IN ('red', 'green') AS ran FROM runs)
    WHERE place IN ('edit', 'after landing') AND day >= getvariable('since')
    GROUP BY ALL
), ends AS (
    SELECT project, name, row.version AS version, row.corner AS corner, count(*) AS reds,
        count(*) FILTER (WHERE came_of_it = 'catch') AS catches,
        count(*) FILTER (WHERE came_of_it = 'false alarm') AS false_alarms,
        count(*) FILTER (WHERE came_of_it = 'unsteady') AS unsteady,
        count(*) FILTER (WHERE came_of_it = 'given up') AS given_up
    FROM causes
    WHERE row IS NOT NULL AND row.day >= getvariable('since')
    GROUP BY ALL
)
SELECT project, name, version, corner, cpu_ms, wait_ms, runs, coalesce(reds, 0) AS reds, coalesce(catches, 0) AS catches,
    coalesce(false_alarms, 0) AS false_alarms, coalesce(unsteady, 0) AS unsteady, coalesce(given_up, 0) AS given_up,
    left_out, not_run, wait_timed, cpu_timed, began, last
FROM sums LEFT JOIN ends USING (project, name, version, corner);

CREATE VIEW slips AS
WITH turns AS (
    SELECT *, lag(said) OVER turn AS said_before, lag(place) OVER turn AS place_before
    FROM red_stories
    WINDOW turn AS (PARTITION BY project, work, name ORDER BY time, number)
)
SELECT turns.project, name, version, corner, turns.day, tree, turns.time, turns.number
FROM turns JOIN questions USING (time, number)
WHERE said = 'red' AND said_before = 'left out' AND place_before = 'edit';

CREATE VIEW report_checks AS
SELECT project, name, corner, sum(runs) AS runs, sum(reds) AS reds, sum(catches) AS catches, sum(false_alarms) AS false_alarms,
    sum(unsteady) AS unsteady, sum(given_up) AS given_up, sum(reds - catches - false_alarms - unsteady - given_up) AS no_end,
    sum(left_out) AS left_out, sum(not_run) AS not_run, round(sum(cpu_ms) / 1000, 1) AS cpu_s, round(sum(wait_ms) / 1000, 1) AS wait_s,
    round(100 * sum(wait_ms) / nullif(sum(sum(wait_ms)) OVER (), 0), 1) AS share,
    CASE WHEN sum(reds) = 0 AND sum(runs) > 0 THEN least(1000000, (3000000 + sum(runs) - 1) // sum(runs)) END AS at_most
FROM figures
GROUP BY project, name, corner
ORDER BY project, name, corner;

CREATE VIEW report_days AS
WITH asked AS (
    SELECT day, count(*) AS questions FROM questions WHERE place IN ('edit', 'after landing') AND day >= getvariable('since') GROUP BY day
), ran AS (
    SELECT day, count(*) AS runs,
        round(sum(greatest(cpu_ms, 1)) FILTER (WHERE cpu_ms IS NOT NULL) / 1000, 1) AS cpu_s,
        round(sum(greatest(wait_ms, 1)) FILTER (WHERE wait_ms IS NOT NULL) / 1000, 1) AS wait_s
    FROM runs
    WHERE place IN ('edit', 'after landing') AND said IN ('red', 'green')
    GROUP BY day
), ends AS (
    SELECT row.day AS day, count(*) AS reds, count(*) FILTER (WHERE came_of_it = 'catch') AS catches,
        count(*) FILTER (WHERE came_of_it = 'false alarm') AS false_alarms, count(*) FILTER (WHERE came_of_it = 'unsteady') AS unsteady,
        count(*) FILTER (WHERE came_of_it = 'given up') AS given_up
    FROM causes
    WHERE row IS NOT NULL
    GROUP BY ALL
)
SELECT strftime(DATE '1970-01-01' + day, '%Y-%m-%d') AS day, questions, coalesce(runs, 0) AS runs, coalesce(reds, 0) AS reds,
    coalesce(catches, 0) AS catches, coalesce(false_alarms, 0) AS false_alarms, coalesce(unsteady, 0) AS unsteady,
    coalesce(given_up, 0) AS given_up, coalesce(cpu_s, 0) AS cpu_s, coalesce(wait_s, 0) AS wait_s
FROM asked LEFT JOIN ran USING (day) LEFT JOIN ends USING (day)
ORDER BY day;

CREATE VIEW report_late AS
WITH first_seen AS (
    SELECT project, name, count(*) FILTER (WHERE first_place = 'edit') AS on_edit,
        count(*) FILTER (WHERE first_place = 'before good') AS before_good,
        count(*) FILTER (WHERE first_place = 'after landing') AS after_landing
    FROM causes
    WHERE first_day >= getvariable('since')
    GROUP BY project, name
), missed AS (
    SELECT project, name, count(*) AS slips FROM slips WHERE day >= getvariable('since') GROUP BY project, name
)
SELECT project, name, on_edit, before_good, after_landing, coalesce(slips, 0) AS slips
FROM first_seen LEFT JOIN missed USING (project, name)
WHERE before_good + after_landing > 0
ORDER BY before_good + after_landing DESC, project, name;

CREATE VIEW report_dear AS
SELECT project, name, sum(catches) AS catches, round(sum(wait_ms) / 1000, 1) AS wait_s, round(sum(wait_ms) / 1000 / sum(catches), 1) AS wait_s_each
FROM figures
GROUP BY project, name
HAVING sum(catches) > 0
ORDER BY sum(wait_ms) / sum(catches) DESC, project, name
LIMIT 10;
