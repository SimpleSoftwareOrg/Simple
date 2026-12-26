CREATE OR REPLACE TEMP TABLE week AS
FROM read_parquet(getvariable('files')::VARCHAR[])
WHERE time >= getvariable('first')::TIMESTAMP AND time < getvariable('first')::TIMESTAMP + INTERVAL 7 DAY
    AND machine IS NOT DISTINCT FROM getvariable('machine')::VARCHAR;

CREATE OR REPLACE TEMP TABLE parts AS SELECT part, count(*) AS calls FROM week GROUP BY part;

CREATE OR REPLACE TEMP TABLE places AS SELECT coalesce(place, '') AS place, count(*) AS calls FROM week GROUP BY ALL;

CREATE OR REPLACE TEMP TABLE boxed AS
SELECT kind, count(*) AS calls FROM week WHERE place = 'box' GROUP BY kind ORDER BY calls DESC, kind LIMIT 20;

CREATE OR REPLACE TEMP TABLE failed AS
SELECT call, workspace, kind, code, began, began + to_milliseconds(duration_ms::BIGINT) AS ended
FROM week WHERE state = 'ended' AND code <> 0;

CREATE OR REPLACE TEMP TABLE judged AS
SELECT failed.call, failed.workspace, failed.kind, failed.code,
    coalesce(bool_or(later.began >= failed.ended AND later.began <= failed.ended + INTERVAL 1 MINUTE), false) AS again,
    failed.ended IS NULL OR coalesce(bool_or(later.began IS NULL AND later.time >= failed.ended), false) AS unsure
FROM failed LEFT JOIN week AS later
    ON later.workspace = failed.workspace AND later.kind = failed.kind AND later.call > failed.call
GROUP BY failed.call, failed.workspace, failed.kind, failed.code, failed.ended;

CREATE OR REPLACE TEMP TABLE again AS
SELECT kind, count(*) AS calls, string_agg(DISTINCT code::VARCHAR, ' ' ORDER BY code::VARCHAR) AS codes
FROM judged WHERE again GROUP BY kind ORDER BY calls DESC, kind LIMIT 20;

CREATE OR REPLACE TEMP TABLE unclear AS SELECT count(*) AS calls FROM judged WHERE unsure AND NOT again;
