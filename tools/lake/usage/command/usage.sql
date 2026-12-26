CREATE TABLE answers AS
SELECT
    CASE
        WHEN time_ms < 253402300800000 THEN strftime(DATE '1970-01-01' + CAST(time_ms // 86400000 AS INTEGER), '%Y-%m-%d')
        ELSE 'unknown'
    END AS day,
    *
FROM read_csv(
    getvariable('answers'),
    delim = '\t',
    header = false,
    quote = '',
    escape = '',
    auto_detect = false,
    nullstr = '',
    columns = {
        'id': 'VARCHAR',
        'harness': 'VARCHAR',
        'time_ms': 'BIGINT',
        'time_from': 'VARCHAR',
        'account': 'VARCHAR',
        'session': 'VARCHAR',
        'agent': 'VARCHAR',
        'agent_type': 'VARCHAR',
        'model': 'VARCHAR',
        'fresh': 'UBIGINT',
        'cache_read': 'UBIGINT',
        'write_5m': 'UBIGINT',
        'write_1h': 'UBIGINT',
        'out_text': 'UBIGINT',
        'out_think': 'UBIGINT'
    }
);

CREATE MACRO answers_of_day() AS TABLE
SELECT * EXCLUDE (day)
FROM answers
WHERE day = getvariable('day')
ORDER BY time_ms, id;
