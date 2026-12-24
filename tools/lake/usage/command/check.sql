CREATE MACRO number_at(line, path) AS TRY_CAST(json_extract_string(line, path) AS UBIGINT);

CREATE TABLE raw_answers AS
SELECT
    json_extract_string(json, '$.message.id') AS id,
    json_extract_string(json, '$.timestamp') AS time,
    number_at(json, '$.message.usage.input_tokens') AS fresh,
    number_at(json, '$.message.usage.cache_read_input_tokens') AS cache_read,
    number_at(json, '$.message.usage.cache_creation_input_tokens') AS writes,
    number_at(json, '$.message.usage.cache_creation.ephemeral_5m_input_tokens') AS write_5m,
    number_at(json, '$.message.usage.cache_creation.ephemeral_1h_input_tokens') AS write_1h,
    number_at(json, '$.message.usage.output_tokens') AS output,
    number_at(json, '$.message.usage.output_tokens_details.thinking_tokens') AS thinking
FROM read_ndjson_objects(getvariable('transcripts'), ignore_errors = true, maximum_object_size = 67108864)
WHERE json_extract_string(json, '$.type') = 'assistant'
    AND json_extract_string(json, '$.message.model') <> '<synthetic>'
    AND json_type(json, '$.message.usage') = 'OBJECT';

CREATE TABLE raw_day AS
SELECT
    id,
    fresh,
    cache_read,
    coalesce(write_5m, CASE WHEN write_1h IS NULL THEN writes END) AS write_5m,
    write_1h,
    output - least(coalesce(thinking, 0), output) AS out_text,
    CASE WHEN thinking IS NOT NULL THEN least(thinking, output) END AS out_think
FROM (SELECT * FROM raw_answers QUALIFY row_number() OVER (PARTITION BY id ORDER BY time) = 1)
WHERE starts_with(time, getvariable('day'));

CREATE TABLE table_day AS
SELECT column00 AS id, column09 AS fresh, column10 AS cache_read, column11 AS write_5m, column12 AS write_1h,
    column13 AS out_text, column14 AS out_think
FROM read_csv(getvariable('answers'), delim = '\t', header = false, quote = '', escape = '', nullstr = '', all_varchar = true)
WHERE column01 = 'claude'
    AND strftime(make_timestamp(CAST(column02 AS BIGINT) * 1000), '%Y-%m-%d') = getvariable('day');

CREATE MACRO sums_of(rows) AS TABLE
SELECT
    count(DISTINCT id) AS ids,
    bit_xor(hash(id)) AS ids_hash,
    coalesce(sum(CAST(fresh AS HUGEINT)), 0) AS fresh,
    coalesce(sum(CAST(cache_read AS HUGEINT)), 0) AS cache_read,
    coalesce(sum(CAST(write_5m AS HUGEINT)), 0) AS write_5m,
    coalesce(sum(CAST(write_1h AS HUGEINT)), 0) AS write_1h,
    coalesce(sum(CAST(out_text AS HUGEINT)), 0) AS out_text,
    coalesce(sum(CAST(out_think AS HUGEINT)), 0) AS out_think
FROM query_table(rows);

SELECT 'transcripts' AS source, * FROM sums_of('raw_day')
UNION ALL
SELECT 'answers.tsv' AS source, * FROM sums_of('table_day');
