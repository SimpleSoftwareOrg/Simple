CREATE OR REPLACE TEMP TABLE jobs AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    NULL::VARCHAR AS ticket,
    epoch_ms(asked) AS time,
    * EXCLUDE (asked) REPLACE (epoch_ms(started) AS started, epoch_ms(ended) AS ended)
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {
        'asked': 'BIGINT', 'started': 'BIGINT', 'ended': 'BIGINT', 'exit': 'INTEGER', 'slot': 'VARCHAR', 'lane': 'VARCHAR',
        'place': 'VARCHAR', 'again': 'BOOLEAN', 'cut': 'BOOLEAN', 'kind': 'VARCHAR'
    }
);
