CREATE OR REPLACE TEMP TABLE toolcalls AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    NULL::VARCHAR AS ticket,
    make_timestamp(time_us) AS time,
    call,
    workspace,
    make_timestamp(began_us) AS began,
    kind,
    part,
    place,
    state,
    code,
    duration_ms,
    answer_size,
    short
FROM read_csv(
    getvariable('rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, nullstr = '',
    columns = {
        'call': 'UBIGINT', 'workspace': 'UBIGINT', 'time_us': 'BIGINT', 'began_us': 'BIGINT', 'kind': 'VARCHAR', 'place': 'VARCHAR',
        'state': 'VARCHAR', 'code': 'INTEGER', 'duration_ms': 'UINTEGER', 'answer_size': 'UINTEGER', 'short': 'BOOLEAN', 'part': 'VARCHAR'
    }
);
