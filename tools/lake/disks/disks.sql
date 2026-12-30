CREATE OR REPLACE TEMP TABLE disks AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    NULL::VARCHAR AS ticket,
    epoch_ms(time_ms) AS time,
    * EXCLUDE (time_ms)
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {
        'time_ms': 'BIGINT', 'disk': 'VARCHAR', 'used_percent': 'BIGINT', 'written_bytes': 'BIGINT', 'errors': 'BIGINT', 'hours': 'BIGINT',
        'temperature': 'BIGINT', 'spare_percent': 'BIGINT', 'spare_least': 'BIGINT', 'passed': 'BOOLEAN'
    }
);
