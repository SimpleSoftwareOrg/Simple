CREATE OR REPLACE TEMP TABLE commits AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    ticket,
    epoch_ms(time_ms) AS time,
    * EXCLUDE (ticket, time_ms) REPLACE (merge = '1' AS merge)
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {
        'ticket': 'VARCHAR', 'time_ms': 'BIGINT', 'project': 'VARCHAR', 'digest': 'VARCHAR', 'pull': 'INTEGER', 'tickets': 'VARCHAR',
        'files': 'BIGINT', 'added': 'BIGINT', 'removed': 'BIGINT', 'folders': 'VARCHAR', 'merge': 'VARCHAR'
    }
);
