SELECT strftime(time, '%Y-%m-%d') AS day, project, count(*) AS opened, count(*) FILTER (state <> 'open') AS closed_since
FROM things
WHERE kind = 'ticket' AND NOT coalesce(contains(link, '/pull/'), false)
GROUP BY ALL
ORDER BY ALL;

WITH named AS (
    SELECT project, time, unnest(string_split(tickets, ',')) AS number
    FROM commits
), landed AS (
    SELECT project, number, max(time) AS time
    FROM named
    GROUP BY ALL
)
SELECT things.project, count(*) AS tickets, median(date_diff('hour', things.time, landed.time) / 24) AS median_days,
    max(date_diff('hour', things.time, landed.time) / 24) AS longest_days
FROM things JOIN landed ON things.id = landed.project || '-' || landed.number
WHERE things.kind = 'ticket' AND things.state = 'closed' AND landed.time >= things.time
GROUP BY ALL
ORDER BY ALL;

SELECT things.id, strftime(things.time, '%Y-%m-%d') AS day, things.replaced_by, commits.files, commits.added, commits.removed
FROM things JOIN commits ON things.id = commits.project || '@' || left(commits.digest, 12)
WHERE things.kind = 'commit' AND things.state = 'replaced'
ORDER BY ALL;
