
CREATE VIEW things AS
FROM read_parquet(getvariable('lake') || '/things/*/things-*.parquet', union_by_name = true);

CREATE VIEW commits AS
FROM read_parquet(getvariable('lake') || '/commits/*/commits-*.parquet', union_by_name = true);
