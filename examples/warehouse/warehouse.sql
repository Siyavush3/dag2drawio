/* A small warehouse: raw -> staging -> core -> marts.
   Shows CTEs, MERGE, views, temp tables and COPY. */

COPY INTO raw.events FROM @landing_stage/events/ FILE_FORMAT = (TYPE = JSON);

CREATE TEMP TABLE tmp_sessions AS
WITH ordered AS (
    SELECT user_id, event_time,
           LAG(event_time) OVER (PARTITION BY user_id ORDER BY event_time) AS prev_time
    FROM raw.events
)
SELECT user_id, event_time,
       EXTRACT(EPOCH FROM event_time - prev_time) AS gap_seconds
FROM ordered;

MERGE INTO core.sessions AS t
USING tmp_sessions AS s
    ON t.user_id = s.user_id AND t.event_time = s.event_time
WHEN MATCHED THEN UPDATE SET gap_seconds = s.gap_seconds
WHEN NOT MATCHED THEN INSERT (user_id, event_time, gap_seconds)
    VALUES (s.user_id, s.event_time, s.gap_seconds);

INSERT INTO core.users (id, email, country)
SELECT u.id, u.email, g.country
FROM raw.users u
LEFT JOIN ref.geo g ON g.ip_prefix = u.ip_prefix
WHERE NOT EXISTS (SELECT 1 FROM core.users x WHERE x.id = u.id);

CREATE OR REPLACE VIEW marts.user_activity AS
SELECT u.country, COUNT(DISTINCT s.user_id) AS active_users
FROM core.sessions s
JOIN core.users u ON u.id = s.user_id
GROUP BY u.country;

UPDATE core.users
SET is_active = TRUE
FROM marts.user_activity a
WHERE core.users.country = a.country;

-- Report query: reads tables, writes nothing.
SELECT country, active_users FROM marts.user_activity ORDER BY active_users DESC;
