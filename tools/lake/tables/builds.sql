CREATE OR REPLACE TEMP TABLE builds (
    machine VARCHAR, run VARCHAR, ticket VARCHAR, time TIMESTAMP, build VARCHAR, duration_us BIGINT, command VARCHAR, success BOOLEAN,
    actions BIGINT, failed_actions BIGINT
);

CREATE OR REPLACE TEMP TABLE actions (
    machine VARCHAR, run VARCHAR, ticket VARCHAR, time TIMESTAMP, build VARCHAR, duration_us BIGINT, ran_us BIGINT, category VARCHAR,
    target VARCHAR, kind VARCHAR, exit INTEGER, output_size BIGINT, memory BIGINT
);
