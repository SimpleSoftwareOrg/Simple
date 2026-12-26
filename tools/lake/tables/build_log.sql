CREATE OR REPLACE TEMP TABLE spans AS
SELECT
    getvariable('machine')::VARCHAR AS machine,
    NULL::VARCHAR AS run,
    NULL::VARCHAR AS ticket,
    make_timestamp(event.timestamp[1] * 1000000 + event.timestamp[2] // 1000 - event.data.SpanEnd.duration_us) AS time,
    getvariable('build')::VARCHAR AS build,
    event.data.SpanEnd.duration_us AS duration_us,
    event.data.SpanEnd.data.Command AS command,
    event.data.SpanEnd.data.ActionExecution AS action,
    result.result AS result
FROM read_json(
    getvariable('log'), format = 'newline_delimited', maximum_object_size = 268435456,
    columns = {
        'Event': 'STRUCT(
            "timestamp" BIGINT[],
            data STRUCT(SpanEnd STRUCT(
                duration_us BIGINT,
                data STRUCT(
                    Command STRUCT(build_result STRUCT(build_completed BOOLEAN)),
                    ActionExecution STRUCT(
                        "key" STRUCT(owner STRUCT(TargetLabel STRUCT(label STRUCT(package VARCHAR, "name" VARCHAR)))),
                        "name" STRUCT(category VARCHAR),
                        failed BOOLEAN,
                        wall_time_us BIGINT,
                        execution_kind INTEGER,
                        output_size BIGINT,
                        commands STRUCT(details STRUCT(
                            signed_exit_code INTEGER,
                            metadata STRUCT(execution_stats STRUCT(memory_peak BIGINT))
                        ))[]
                    )
                )
            ))
        )',
        'Result': 'STRUCT(result STRUCT(error JSON, test_response STRUCT(executor_exit_code INTEGER)))'
    }
)
WHERE event.data.SpanEnd.data.Command IS NOT NULL OR event.data.SpanEnd.data.ActionExecution IS NOT NULL OR result.result IS NOT NULL;

INSERT INTO builds
SELECT
    machine,
    run,
    ticket,
    time,
    build,
    duration_us,
    getvariable('command'),
    CASE
        WHEN NOT command.build_result.build_completed OR totals.failed THEN false
        WHEN totals.results > 0 THEN true
    END,
    totals.actions,
    totals.failed_actions
FROM spans, (
    SELECT
        count(action) AS actions,
        count(*) FILTER (action.failed) AS failed_actions,
        count(result) AS results,
        coalesce(bool_or(result.error IS NOT NULL OR result.test_response.executor_exit_code <> 0), false) AS failed
    FROM spans
) AS totals
WHERE command IS NOT NULL;

INSERT INTO actions
SELECT
    machine,
    run,
    ticket,
    time,
    build,
    duration_us,
    action.wall_time_us,
    action.name.category,
    action.key.owner.TargetLabel.label.package || ':' || action.key.owner.TargetLabel.label.name,
    CASE action.execution_kind
        WHEN 1 THEN 'local'
        WHEN 2 THEN 'remote'
        WHEN 3 THEN 'action_cache'
        WHEN 4 THEN 'simple'
        WHEN 6 THEN 'deferred'
        WHEN 7 THEN 'local_dep_file'
        WHEN 8 THEN 'local_worker'
        WHEN 9 THEN 'remote_dep_file_cache'
        WHEN 10 THEN 'local_action_cache'
        ELSE 'number_' || action.execution_kind
    END,
    action.commands[-1].details.signed_exit_code,
    action.output_size,
    action.commands[-1].details.metadata.execution_stats.memory_peak
FROM spans
WHERE action IS NOT NULL;
