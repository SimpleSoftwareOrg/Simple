CREATE TEMP TABLE runs AS
SELECT 'build' AS sort, command AS name, coalesce(machine, '') AS place, time, duration_us AS took_us
FROM builds
WHERE
    time >= epoch_ms(getvariable('week_ago')) AND time < epoch_ms(getvariable('now')) AND success
    AND duration_us IS NOT NULL AND command IS NOT NULL
    AND build IN (SELECT build FROM actions WHERE kind IN ('local', 'remote', 'local_worker') AND time < epoch_ms(getvariable('now')))
UNION ALL
SELECT 'test', target, CASE kind WHEN 'remote' THEN 'remote' ELSE coalesce(machine, '') END, time, ran_us
FROM actions
WHERE
    time >= epoch_ms(getvariable('week_ago')) AND time < epoch_ms(getvariable('now')) AND category IN ('ctest_results', 'fuzz_run')
    AND kind IN ('local', 'remote', 'local_worker') AND exit = 0 AND ran_us IS NOT NULL AND target IS NOT NULL;
