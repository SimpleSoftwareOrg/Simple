CREATE OR REPLACE TEMP TABLE phases AS
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {
        'number': 'BIGINT', 'phase': 'VARCHAR', 'id': 'VARCHAR', 'time_ms': 'BIGINT', 'session': 'VARCHAR', 'agent': 'VARCHAR',
        'background': 'VARCHAR', 'kind': 'VARCHAR', 'digest': 'VARCHAR', 'size': 'BIGINT', 'exit': 'VARCHAR', 'task': 'VARCHAR'
    }
)
QUALIFY row_number() OVER (PARTITION BY phase, id ORDER BY number) = 1;

CREATE OR REPLACE TEMP TABLE stopped AS
SELECT stop.task, min(answer.time_ms) AS time_ms
FROM phases AS stop
JOIN phases AS answer ON answer.id = stop.id AND answer.phase = 'end'
WHERE stop.phase = 'stop' AND answer.exit IS DISTINCT FROM 'error'
GROUP BY stop.task;

CREATE OR REPLACE TEMP TABLE commands AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    NULL::VARCHAR AS ticket,
    epoch_ms(start.time_ms) AS time,
    start.id,
    start.session,
    start.agent,
    start.kind,
    start.background = '1' OR moved.task IS NOT NULL AS background,
    epoch_ms(coalesce(ended.time_ms, stopped.time_ms)) AS ended,
    CASE
        WHEN ended.id IS NOT NULL THEN 'ended'
        WHEN stopped.task IS NOT NULL THEN 'stopped'
        WHEN gone.id IS NOT NULL THEN 'gone'
        ELSE 'open'
    END AS state,
    ended.exit,
    ended.size AS answer_size
FROM (FROM phases WHERE phase = 'start') AS start
LEFT JOIN (FROM phases WHERE phase = 'moved') AS moved ON moved.id = start.id
LEFT JOIN (FROM phases WHERE phase = 'end') AS ended ON ended.id = start.id
LEFT JOIN (FROM phases WHERE phase = 'gone') AS gone ON gone.id = start.id
LEFT JOIN stopped ON stopped.task = moved.task
WHERE start.time_ms >= getvariable('oldest')::BIGINT;
