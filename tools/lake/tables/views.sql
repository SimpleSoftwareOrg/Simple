CREATE VIEW commands AS
FROM read_parquet(getvariable('lake') || '/commands/*/commands-*.parquet', union_by_name = true);

CREATE VIEW jobs AS
FROM read_parquet(getvariable('lake') || '/jobs/*/jobs-*.parquet', union_by_name = true);

CREATE VIEW failed_jobs AS
FROM jobs
WHERE exit <> 0 AND NOT again;

CREATE VIEW builds AS
FROM read_parquet(getvariable('lake') || '/builds/*/builds-*.parquet', union_by_name = true);

CREATE VIEW actions AS
FROM read_parquet(getvariable('lake') || '/actions/*/actions-*.parquet', union_by_name = true);

CREATE VIEW answers AS
FROM read_parquet(getvariable('answers') || '/*.parquet', union_by_name = true);
