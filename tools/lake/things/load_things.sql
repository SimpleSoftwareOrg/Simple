CREATE OR REPLACE TEMP TABLE things AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    ticket,
    epoch_ms(time_ms) AS time,
    * EXCLUDE (ticket, time_ms)
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {
        'ticket': 'VARCHAR', 'time_ms': 'BIGINT', 'project': 'VARCHAR', 'id': 'VARCHAR', 'kind': 'VARCHAR', 'state': 'VARCHAR',
        'author': 'VARCHAR', 'link': 'VARCHAR', 'replaced_by': 'VARCHAR', 'title_size': 'INTEGER', 'text_size': 'INTEGER'
    }
);
