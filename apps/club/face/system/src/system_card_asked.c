#include "apps/club/face/system/src/system_card_internal.h"

static const rows_field requests_columns[] = {
    {.name = "id", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of this row"},
    {.name = "day_state", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "Today", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = "running unknown",
     .fact = "running: the figures of today go on; unknown: the figures are not read yet"},
    {.name = "today_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Today", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Requests of people and of Claude today, since 00:00 UTC, without the looks at this page"},
    {.name = "failed_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_FAILED, .kind = ROWS_COLUMN_NUMBER,
     .label = "Failed", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "How many of them failed"},
    {.name = "typical_ms_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_TYPICAL, .kind = ROWS_COLUMN_NUMBER,
     .label = "Usual answer", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Half of the answers of today were ready after this time, in ms; not known: no request"},
    {.name = "most_ms_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_MOST, .kind = ROWS_COLUMN_NUMBER,
     .label = "Slow ones", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "95 of 100 answers of today were ready after this time, in ms; not known: no request"},
    {.name = "id", .shape = CARD_DAY, .key = CARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of this row"},
    {.name = "day", .shape = CARD_DAY, .key = CARD_KEY_DAY, .kind = ROWS_COLUMN_DAY,
     .label = "Day", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "A day from 00:00 to 24:00 UTC; the oldest is first, today is not among them"},
    {.name = "day_state", .shape = CARD_DAY, .key = CARD_KEY_DAY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "Whole", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = card_day_states,
     .fact = "part: the recording began on this day; unknown: nothing was recorded"},
    {.name = "request_count", .shape = CARD_DAY, .key = CARD_KEY_DAY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Requests", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Requests of a whole day; not known for any other day"},
    {.name = "most_ms_count", .shape = CARD_DAY, .key = CARD_KEY_DAY_MOST, .kind = ROWS_COLUMN_NUMBER,
     .label = "Slow ones", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "95 of 100 answers of a whole day were ready after this time, in ms"},
    {.name = "id", .shape = CARD_PART, .key = CARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of this row"},
    {.name = "part", .shape = CARD_PART, .key = CARD_KEY_PART, .kind = ROWS_COLUMN_STATE,
     .label = "Part", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = "own disk sending queue services asleep",
     .fact = "Where the time went; asleep: the program waited for an answer that comes later"},
    {.name = "share_count", .shape = CARD_PART, .key = CARD_KEY_SHARE, .kind = ROWS_COLUMN_NUMBER,
     .label = "Share", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Percent of the time of all answers of today; all parts together are 100"},
};

static const rows_list requests_lists[] = {
    {.name = "days", .shape = CARD_DAY, .parent = SYSTEM_CARD_SHAPE},
    {.name = "parts", .shape = CARD_PART, .parent = SYSTEM_CARD_SHAPE},
};

const rows_table system_card_requests_table = {
    .columns = requests_columns,
    .lists = requests_lists,
    .shape = SYSTEM_CARD_SHAPE,
    .column_count = sizeof requests_columns / sizeof requests_columns[0],
    .list_count = sizeof requests_lists / sizeof requests_lists[0],
};

static const rows_field outside_columns[] = {
    {.name = "id", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of this row"},
    {.name = "hour_ms_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_HOUR_MS, .kind = ROWS_COLUMN_NUMBER,
     .label = "This hour", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "How long the club waited for other services in this hour, in ms"},
    {.name = "today_ms_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_DAY_MS, .kind = ROWS_COLUMN_NUMBER,
     .label = "Today", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The same since 00:00 UTC, in ms"},
    {.name = "worst_ms_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_WORST_MS, .kind = ROWS_COLUMN_NUMBER,
     .label = "Longest wait", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The longest single wait of today, in ms"},
    {.name = "id", .shape = CARD_SERVICE, .key = CARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of this row"},
    {.name = "service", .shape = CARD_SERVICE, .key = CARD_KEY_SERVICE, .kind = ROWS_COLUMN_STATE,
     .label = "Service", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = "till sign_in website cards",
     .fact = "Which service"},
    {.name = "answer", .shape = CARD_SERVICE, .key = CARD_KEY_ANSWER, .kind = ROWS_COLUMN_STATE,
     .label = "Answer", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = "not_yet answered refused late",
     .fact = "late: silent for three times as long as usual; refused: the last answer was an error"},
    {.name = "answered_at", .shape = CARD_SERVICE, .key = CARD_KEY_ANSWERED, .kind = ROWS_COLUMN_MOMENT,
     .label = "Answered", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The last good answer; not known: none since the start"},
    {.name = "silent_minutes_count", .shape = CARD_SERVICE, .key = CARD_KEY_SILENT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Silent", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Minutes since the last good answer, or since the start of the program"},
};

static const rows_list outside_lists[] = {
    {.name = "services", .shape = CARD_SERVICE, .parent = SYSTEM_CARD_SHAPE},
};

const rows_table system_card_outside_table = {
    .columns = outside_columns,
    .lists = outside_lists,
    .shape = SYSTEM_CARD_SHAPE,
    .column_count = sizeof outside_columns / sizeof outside_columns[0],
    .list_count = sizeof outside_lists / sizeof outside_lists[0],
};

static const rows_field slowest_columns[] = {
    {.name = "id", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of this row"},
    {.name = "kind", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_KIND, .kind = ROWS_COLUMN_STATE,
     .label = "Kind", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = "other call page press picture media hook",
     .fact = "What was asked for"},
    {.name = "name", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .label = "Name", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The internal name of what was asked for"},
    {.name = "title", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Title", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The title of the page or the area and the action; not known when there is none"},
    {.name = "times_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_TIMES, .kind = ROWS_COLUMN_NUMBER,
     .label = "Times", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "How often it was asked for today"},
    {.name = "worst_ms_count", .shape = SYSTEM_CARD_SHAPE, .key = CARD_KEY_WORST, .kind = ROWS_COLUMN_NUMBER,
     .label = "Slowest", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The slowest answer of today, in ms"},
};

const rows_table system_card_slowest_table = {
    .columns = slowest_columns,
    .shape = SYSTEM_CARD_SHAPE,
    .column_count = sizeof slowest_columns / sizeof slowest_columns[0],
};
