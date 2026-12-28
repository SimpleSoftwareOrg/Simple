#include "lib/view/screendoc/tests/screendoc_address_kit.h"

#include "lib/view/screendoc/tests/screendoc_kit.h"

static const rows_field address_columns[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "open", .shape = 1, .key = 3, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = 1, .label = "Open"},
};
static const rows_table address_table = {.columns = address_columns, .shape = 1, .column_count = 3};

static const char *const address_groups[] = {"bar", "door"};
static const screendoc_argument address_asked[] = {
    {.name = "count", .least = 1, .most = 14},
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "span", .kind = SCREENDOC_ARGUMENT_RANGE},
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "group", .choices = address_groups, .choice_count = 2, .kind = SCREENDOC_ARGUMENT_CHOICE},
    {.name = "thing", .least = 2, .most = 5, .kind = SCREENDOC_ARGUMENT_PICK},
    {.name = "find", .least = 2, .most = 5, .kind = SCREENDOC_ARGUMENT_WORDS},
    {.name = "after", .most = 9999, .kind = SCREENDOC_ARGUMENT_PLACE},
};
static const screendoc_read address_reads[] = {
    {.name = "desk.plan", .table = &address_table, .says = "title", .arguments = address_asked, .argument_count = 8}};
static const screendoc_parameter address_parameters[] = {
    {.name = "count", .kind = SCREENDOC_ARGUMENT_NUMBER}, {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "span", .kind = SCREENDOC_ARGUMENT_RANGE},   {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "group", .kind = SCREENDOC_ARGUMENT_CHOICE}, {.name = "thing", .kind = SCREENDOC_ARGUMENT_PICK},
    {.name = "find", .kind = SCREENDOC_ARGUMENT_WORDS},   {.name = "after", .kind = SCREENDOC_ARGUMENT_PLACE},
};
const screendoc_rules screendoc_kit_address_rules = {
    .reads = address_reads, .parameters = address_parameters, .read_count = 1, .parameter_count = 8, .moves = true};

const char *screendoc_kit_source(const screendoc_rules *rules, const char *given) {
    const char *source = screendoc_kit_joined("\"plan\":{\"read\":\"desk.plan\",\"args\":{", given, "}}");
    const char *root = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/plan/rows\",\"componentId\":\"line\"}},"
                       "{\"id\":\"line\",\"component\":\"Text\",\"text\":{\"@path\":\"title\"},\"juiVerbatim\":true}";
    return screendoc_kit_judged(rules, screendoc_kit_small(source, root), "today");
}

const char *screendoc_kit_button(const screendoc_rules *rules, const char *event) {
    const char *head = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/plan/rows\",\"componentId\":\"line\"}},"
                       "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Open\"},"
                       "{\"id\":\"line\",\"component\":\"Button\",\"child\":\"word\",\"action\":{\"event\":{";
    const char *parts = screendoc_kit_joined(head, event, "}}}");
    return screendoc_kit_judged(rules, screendoc_kit_small("\"plan\":{\"read\":\"desk.plan\"}", parts), "today");
}

const char *screendoc_kit_shown(const screendoc_rules *rules, const char *column) {
    const char *head = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/plan/rows\",\"componentId\":\"line\"}},"
                       "{\"id\":\"line\",\"component\":\"Text\",\"text\":{\"@path\":\"";
    const char *parts = screendoc_kit_joined(head, column, "\"},\"juiVerbatim\":true}");
    return screendoc_kit_judged(rules, screendoc_kit_small("\"plan\":{\"read\":\"desk.plan\"}", parts), "today");
}

const char *screendoc_kit_bar(const screendoc_rules *rules, const char *settings) {
    const char *head = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/pace/rows\",\"componentId\":\"bar\"}},"
                       "{\"id\":\"bar\",\"component\":\"PaceBar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.work.v1\",";
    const char *parts = screendoc_kit_joined(head, settings, "}");
    return screendoc_kit_judged(rules, screendoc_kit_small("\"pace\":{\"read\":\"desk.pace\"}", parts), "today");
}
