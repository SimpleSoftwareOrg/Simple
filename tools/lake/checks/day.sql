CREATE OR REPLACE TEMP TABLE questions AS
SELECT
    epoch_ms(CAST(time AS BIGINT)) AS time, CAST(number AS INTEGER) AS number, CAST(day AS INTEGER) AS local_day,
    tree, question, judge, edit, run, item, CAST(nullif(required, '-') AS BIGINT) AS required, CAST(stored AS BIGINT) AS stored,
    project, model, place, changed, CAST(nullif(drawn, '-') AS BIGINT) AS drawn
FROM read_csv(getvariable('question_rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, columns = {
    'number': 'VARCHAR', 'day': 'VARCHAR', 'tree': 'VARCHAR', 'question': 'VARCHAR', 'judge': 'VARCHAR', 'edit': 'VARCHAR', 'run': 'VARCHAR',
    'item': 'VARCHAR', 'required': 'VARCHAR', 'stored': 'VARCHAR', 'project': 'VARCHAR', 'model': 'VARCHAR', 'place': 'VARCHAR',
    'changed': 'VARCHAR', 'time': 'VARCHAR', 'drawn': 'VARCHAR'});

CREATE OR REPLACE TEMP TABLE runs AS
SELECT
    name, time, number, local_day, questions.project, questions.run, questions.place, version, key,
    CAST(nullif(cpu_ms, '-') AS BIGINT) AS cpu_ms, CAST(nullif(wait_ms, '-') AS BIGINT) AS wait_ms,
    CAST(nullif(corner, '-') AS INTEGER) AS corner, CAST(findings AS BIGINT) AS findings, said, why
FROM read_csv(getvariable('check_rows'), delim = '\t', header = false, quote = '', escape = '', auto_detect = false, columns = {
    'place_in_file': 'INTEGER', 'name': 'VARCHAR', 'version': 'VARCHAR', 'key': 'VARCHAR', 'cpu_ms': 'VARCHAR', 'wait_ms': 'VARCHAR',
    'corner': 'VARCHAR', 'findings': 'VARCHAR', 'said': 'VARCHAR', 'why': 'VARCHAR'}) AS lines
JOIN questions ON questions.number = lines.place_in_file;
