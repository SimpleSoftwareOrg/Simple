#include "lib/view/screendoc/tests/screendoc_chart_kit.h"

#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { SHAPE_CARD = 1, SHAPE_DAY, SHAPE_PART, KEY_ID = 1, KEY_TOTAL, KEY_DAY, KEY_STATE, KEY_COUNT, KEY_SLOW, KEY_MONEY, KEY_SHARE, KEY_BARE };

static const rows_field chart_columns[] = {
    {.name = "id", .shape = SHAPE_CARD, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "total_count", .shape = SHAPE_CARD, .key = KEY_TOTAL, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "All", .fact = "all"},
    {.name = "day", .shape = SHAPE_DAY, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = 1, .label = "Day", .fact = "a day"},
    {.name = "day_state", .shape = SHAPE_DAY, .key = KEY_STATE, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "Day",
     .states = "whole part", .fact = "a state"},
    {.name = "asked_count", .shape = SHAPE_DAY, .key = KEY_COUNT, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Asked", .fact = "asked"},
    {.name = "slow_ms_count", .shape = SHAPE_DAY, .key = KEY_SLOW, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Slow", .fact = "slow"},
    {.name = "taken_cents", .shape = SHAPE_DAY, .key = KEY_MONEY, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Taken", .fact = "taken"},
    {.name = "old", .shape = SHAPE_DAY, .key = KEY_BARE, .kind = ROWS_COLUMN_WORDS},
    {.name = "part", .shape = SHAPE_PART, .key = KEY_STATE, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "Part",
     .states = "own disk", .fact = "a part"},
    {.name = "share_count", .shape = SHAPE_PART, .key = KEY_SHARE, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Share", .fact = "share"},
};
static const rows_list chart_lists[] = {{.name = "days", .shape = SHAPE_DAY, .parent = SHAPE_CARD}, {.name = "parts", .shape = SHAPE_PART,
    .parent = SHAPE_CARD}};
static const rows_table chart_table = {.columns = chart_columns, .lists = chart_lists, .shape = SHAPE_CARD, .column_count = 10, .list_count = 2};
static const screendoc_read chart_reads[] = {{.name = "club.figures", .table = &chart_table}};
const screendoc_rules screendoc_chart_kit_rules = {.reads = chart_reads, .read_count = 1};

const char screendoc_chart_kit_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/told/rows\",\"componentId\":\"card\"}},"
    "{\"id\":\"card\",\"component\":\"Column\",\"children\":[\"bars\",\"pie\"]},"
    "{\"id\":\"bars\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
    "\"@accessibility\":{\"label\":\"Requests per day\"},"
    "\"rows\":{\"path\":\"days\"},\"label\":{\"@path\":\"day\"},\"unknown\":\"not known\",\"children\":[\"asked\",\"slow\"]},"
    "{\"id\":\"asked\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Requests\","
    "\"value\":{\"@path\":\"asked_count\"},\"color\":\"blue\"},"
    "{\"id\":\"slow\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Slow ones\",\"unit\":\"ms\","
    "\"value\":{\"@path\":\"slow_ms_count\"}},"
    "{\"id\":\"pie\",\"component\":\"PieChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
    "\"@accessibility\":{\"label\":\"Where the time goes\"},"
    "\"rows\":{\"path\":\"parts\"},\"label\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"part\"},"
    "\"from\":{\"own\":\"Own work\",\"disk\":\"Disk\"},\"otherwise\":\"Else\"}},\"unknown\":\"unknown\",\"unit\":\"%\","
    "\"value\":{\"@path\":\"share_count\"}}";

const char *screendoc_chart_kit_judged(const char *parts) {
    return screendoc_kit_judged(&screendoc_chart_kit_rules, screendoc_kit_small("\"told\":{\"read\":\"club.figures\"}", parts), "today");
}

const screendoc *screendoc_chart_kit_read(void) {
    return screendoc_kit_read();
}
