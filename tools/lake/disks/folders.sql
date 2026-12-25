CREATE OR REPLACE TEMP TABLE folders AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    NULL::VARCHAR AS ticket,
    epoch_ms(time_ms) AS time,
    * EXCLUDE (time_ms)
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {'time_ms': 'BIGINT', 'folder': 'VARCHAR', 'bytes': 'BIGINT', 'files': 'BIGINT', 'limit_bytes': 'BIGINT', 'whole': 'BOOLEAN'}
);
