#include "lib/view/screendoc/tests/screendoc_chart_kit.h"

#include <string.h>

enum { KIT_MANY_BYTES = 16384 };
enum { SHAPE_CARD = 1, SHAPE_DAY, SHAPE_PART, KEY_ID = 1, KEY_TOTAL, KEY_DAY, KEY_STATE,
      KEY_COUNT, KEY_SLOW, KEY_MONEY, KEY_SHARE, KEY_BARE, KEY_SPENT, KEY_KNOWN, KEY_ROUGH, KEY_ESTIMATED, KEY_LINE };

static const rows_field chart_columns[] = {
    {.name = "id", .shape = SHAPE_CARD, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "total_count", .shape = SHAPE_CARD, .key = KEY_TOTAL, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "All", .fact = "all"},
    {.name = "day", .shape = SHAPE_DAY, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = 1, .label = "Day", .fact = "a day"},
    {.name = "day_state", .shape = SHAPE_DAY, .key = KEY_STATE, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "Day",
     .states = "whole part", .fact = "a state"},
    {.name = "asked_count", .shape = SHAPE_DAY, .key = KEY_COUNT, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Asked", .fact = "asked"},
    {.name = "slow_ms_count", .shape = SHAPE_DAY, .key = KEY_SLOW, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 2, .label = "Slow", .fact = "slow"},
    {.name = "taken_cents", .shape = SHAPE_DAY, .key = KEY_MONEY, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Taken", .fact = "taken"},
    {.name = "old", .shape = SHAPE_DAY, .key = KEY_BARE, .kind = ROWS_COLUMN_WORDS},
    {.name = "part", .shape = SHAPE_PART, .key = KEY_STATE, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "Part",
     .states = "own disk", .fact = "a part"},
    {.name = "share_count", .shape = SHAPE_PART, .key = KEY_SHARE, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Share", .fact = "share"},
    {.name = "spent_count", .shape = SHAPE_DAY, .key = KEY_SPENT, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Spent", .fact = "spent",
     .with = "known"},
    {.name = "known", .shape = SHAPE_DAY, .key = KEY_KNOWN, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .label = "Known", .fact = "whether it is all"},
    {.name = "rough_count", .shape = SHAPE_DAY, .key = KEY_ROUGH, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Rough", .fact = "rough",
     .with = "estimated"},
    {.name = "estimated", .shape = SHAPE_DAY, .key = KEY_ESTIMATED, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .label = "Estimated",
     .fact = "whether it is a guess"},
    {.name = "line_cents", .shape = SHAPE_DAY, .key = KEY_LINE, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Line", .fact = "a cost",
     .with = "known estimated"},
};
static const rows_list chart_lists[] = {{.name = "days", .shape = SHAPE_DAY, .parent = SHAPE_CARD}, {.name = "parts", .shape = SHAPE_PART,
    .parent = SHAPE_CARD}};
static const rows_table chart_table = {.columns = chart_columns, .lists = chart_lists, .shape = SHAPE_CARD, .column_count = 15, .list_count = 2};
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
    return screendoc_kit_judged(&screendoc_chart_kit_rules, screendoc_kit_small("\"told\":{\"read\":\"club.figures\",\"rows\":1}", parts), "today");
}

const char *screendoc_chart_kit_listed(const char *parts) {
    return screendoc_kit_judged(&screendoc_chart_kit_rules, screendoc_kit_small("\"told\":{\"read\":\"club.figures\"}", parts), "today");
}

const char *screendoc_chart_kit_everywhere(const char *parts, screendoc_kit_edit edit) {
    static char edited[2][KIT_MANY_BYTES];
    static uint32_t turn;
    core_buf_t text;
    const char *place = strstr(parts, edit.old);
    if (place == NULL) return "the edit fits no place";
    turn ^= 1U;
    if (!core_buf_init(&text, edited[turn], sizeof edited[turn])) return "no room";
    for (; place != NULL; place = strstr(parts, edit.old)) {
        core_buf_put(&text, parts, (size_t)(place - parts));
        core_buf_put_str(&text, core_str_from_cstr(edit.fresh));
        parts = place + strlen(edit.old);
    }
    core_buf_put_str(&text, core_str_from_cstr(parts));
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}

const screendoc *screendoc_chart_kit_read(void) {
    return screendoc_kit_read();
}

static void kit_ids(core_buf_t *text, uint32_t count, const char *before) {
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(text, core_str_from_cstr(index == 0 ? "\"" : ",\""));
        core_buf_put_str(text, core_str_from_cstr(before));
        core_buf_put_u64(text, index);
        core_buf_put_char(text, '"');
    }
}

static void kit_series(core_buf_t *text, uint32_t chart, uint32_t place, const char *label) {
    core_buf_put_str(text, core_str_from_cstr(",{\"id\":\"s"));
    core_buf_put_u64(text, chart);
    core_buf_put_str(text, core_str_from_cstr("_"));
    core_buf_put_u64(text, place);
    core_buf_put_str(text, core_str_from_cstr("\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
                                              "\"value\":{\"@path\":\"asked_count\"},\"label\":\""));
    core_buf_put_str(text, core_str_from_cstr(label));
    core_buf_put_str(text, core_str_from_cstr("\"}"));
}

static void kit_chart(core_buf_t *text, uint32_t chart, uint32_t series, const char *label) {
    static const char digits[] = "0123456789";
    char before[] = "s0_";
    before[1] = digits[chart % (sizeof digits - 1u)];
    core_buf_put_str(text, core_str_from_cstr(",{\"id\":\"c"));
    core_buf_put_u64(text, chart);
    core_buf_put_str(text, core_str_from_cstr("\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
                                              "\"@accessibility\":{\"label\":\"Per day\"},\"rows\":{\"path\":\"days\"},"
                                              "\"label\":{\"@path\":\"day\"},\"unknown\":\"not known\",\"children\":["));
    kit_ids(text, series, before);
    core_buf_put_str(text, core_str_from_cstr("]}"));
    for (uint32_t place = 0; place < series; place++) kit_series(text, chart, place, label);
}

const char *screendoc_chart_kit_many(uint32_t charts, uint32_t series, const char *label) {
    static char parts[KIT_MANY_BYTES];
    core_buf_t text;
    CORE_BUF_START(&text, parts);
    core_buf_put_str(&text, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/told/rows\",\"componentId\":\"card\"}},"
                                               "{\"id\":\"card\",\"component\":\"Column\",\"children\":["));
    kit_ids(&text, charts, "c");
    core_buf_put_str(&text, core_str_from_cstr("]}"));
    for (uint32_t chart = 0; chart < charts; chart++) kit_chart(&text, chart, series, label);
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}
