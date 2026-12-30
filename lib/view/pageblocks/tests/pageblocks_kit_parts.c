#include "lib/view/pageblocks/tests/pageblocks_kit_parts.h"

enum { SHAPE_LOAN = 1, SHAPE_READER, SHAPE_DAY, SHAPE_DUTY, SHAPE_JOINED, SHAPE_LENT };
enum { KEY_ID = 1, KEY_TITLE, KEY_DAY, KEY_FEE, KEY_SECRET, KEY_OPEN, KEY_COUNT, KEY_FEES,
      PARTS_FEES = 777, PARTS_LENT = 5, PARTS_TITLE_BYTES = 8192, PARTS_ID_BYTES = 32, PARTS_BRAND_MOST = 9 };

static const rows_field parts_loan_columns[] = {
    {.name = "id", .shape = SHAPE_LOAN, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Loan"},
    {.name = "title", .shape = SHAPE_LOAN, .key = KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Book"},
    {.name = "day", .shape = SHAPE_LOAN, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "fee", .shape = SHAPE_LOAN, .key = KEY_FEE, .kind = ROWS_COLUMN_MONEY, .rank = 2, .class = ROWS_CLASS_MONEY, .label = "Fee"},
    {.name = "secret", .shape = SHAPE_LOAN, .key = KEY_SECRET, .kind = ROWS_COLUMN_WORDS, .rank = 3, .class = ROWS_CLASS_OPEN, .label = "Secret"},
    {.name = "id", .shape = SHAPE_READER, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Reader"},
    {.name = "name", .shape = SHAPE_READER, .key = KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 2, .class = ROWS_CLASS_GUEST, .label = "Name"},
    {.name = "open", .shape = SHAPE_LOAN, .key = KEY_OPEN, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Open",
     .thing = "night"},
    {.name = "day", .shape = SHAPE_LENT, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Day", .fact = "the day"},
    {.name = "lent_count", .shape = SHAPE_LENT, .key = KEY_COUNT, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = ROWS_CLASS_OPEN,
     .label = "Lent", .fact = "how many"},
    {.name = "fee_count", .shape = SHAPE_LENT, .key = KEY_FEES, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = ROWS_CLASS_MONEY,
     .label = "Fees", .fact = "the fees"},
};
static const rows_list parts_loan_lists[] = {{.name = "readers", .shape = SHAPE_READER, .parent = SHAPE_LOAN},
                                             {.name = "days", .shape = SHAPE_LENT, .parent = SHAPE_LOAN}};
static const rows_table parts_loans = {
    .columns = parts_loan_columns, .lists = parts_loan_lists, .shape = SHAPE_LOAN, .column_count = 11, .list_count = 2};
static const rows_field parts_day_columns[] = {
    {.name = "id", .shape = SHAPE_DAY, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "title", .shape = SHAPE_DAY, .key = KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "What"},
    {.name = "day", .shape = SHAPE_DAY, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = ROWS_CLASS_STAFF, .label = "Day"},
};
static const rows_table parts_days = {.columns = parts_day_columns, .shape = SHAPE_DAY, .column_count = 3};
static const rows_field parts_duty_columns[] = {
    {.name = "id", .shape = SHAPE_DUTY, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Duty"},
    {.name = "title", .shape = SHAPE_DUTY, .key = KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_STAFF, .label = "Who"},
};
static const rows_table parts_duty = {.columns = parts_duty_columns, .shape = SHAPE_DUTY, .column_count = 2};
static const rows_field parts_joined_columns[] = {
    {.name = "id", .shape = SHAPE_JOINED, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Thing"},
    {.name = "title", .shape = SHAPE_JOINED, .key = KEY_TITLE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "What"},
};
static const rows_table parts_joined = {.columns = parts_joined_columns, .shape = SHAPE_JOINED, .column_count = 2};

static const face_argument parts_loan_arguments[] = {
    {.name = "brand", .least = 1, .most = PARTS_BRAND_MOST, .kind = FACE_ARGUMENT_NUMBER},
    {.name = "night", .kind = FACE_ARGUMENT_NIGHT},
};
static const face_argument parts_duty_arguments[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};
static const face_look parts_looks[BLOCKS_READS] = {
    {.read = "library.loans", .thing = &parts_loans, .way = FACE_COLLECT, .class = FACE_QUIET, .arguments = parts_loan_arguments, .argument_count = 2},
    {.read = "library.days", .thing = &parts_days, .way = FACE_COLLECT, .class = FACE_QUIET},
    {.read = "library.duty", .thing = &parts_duty, .way = FACE_COLLECT, .class = FACE_NOTED, .arguments = parts_duty_arguments, .argument_count = 1},
    {.read = "library.case", .thing = &parts_loans, .way = FACE_COLLECT, .class = FACE_STORED},
};
static const screendoc_argument parts_shown_arguments[] = {
    {.name = "brand", .least = 1, .most = PARTS_BRAND_MOST, .kind = SCREENDOC_ARGUMENT_NUMBER},
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
};
static const screendoc_read parts_reads[] = {
    {.name = "library.loans", .table = &parts_loans, .says = "title", .arguments = parts_shown_arguments, .argument_count = 2},
    {.name = "library.days", .table = &parts_days, .says = "title"},
    {.name = "library.duty", .table = &parts_duty, .says = "title"},
    {.name = "library.case", .table = &parts_loans, .says = "title"},
    {.name = "library.all", .table = &parts_joined, .says = "title"},
};
static const char *const parts_open_takes[] = {"id"};
static const screendoc_press parts_presses[] = {{.name = "library.open", .takes = parts_open_takes, .take_count = 1}};
static const screendoc_parameter parts_parameters[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const char *const parts_links[] = {"staff", "keys"};
const screendoc_rules blocks_kit_documents = {.reads = parts_reads, .presses = parts_presses, .parameters = parts_parameters, .read_count = 5,
                                              .press_count = 1, .parameter_count = 1, .links = parts_links, .link_count = 2, .moves = true};

static const char parts_next_document[] =
    "{\"surfaceId\":\"next\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Next\",\"icon\":\"home\",\"sources\":{\"loan\":{\"read\":\"library.loans\",\"rows\":1}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loan/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Next is ${title}, ${day}.\"}}}]}";
static const char parts_loans_document[] =
    "{\"surfaceId\":\"loans\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Loans\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"list\"]},"
    "{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/none\",\"componentId\":\"calm_t\"}},"
    "{\"id\":\"calm_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Column\",\"children\":[\"loan_t\",\"loan_fee\",\"open\"]},"
    "{\"id\":\"loan_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"loan_fee\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"fee\"}},"
    "{\"id\":\"open\",\"component\":\"Button\",\"child\":\"open_t\",\"action\":{\"event\":{\"name\":\"library.open\","
    "\"context\":{\"id\":{\"@path\":\"id\"}}}}},"
    "{\"id\":\"open_t\",\"component\":\"Text\",\"text\":\"Open\"}]}";
static const char parts_team_document[] =
    "{\"surfaceId\":\"team\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Team\",\"icon\":\"home\",\"sources\":{\"day\":{\"read\":\"library.days\",\"rows\":1},"
    "\"duty\":{\"read\":\"library.duty\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"days\",\"list\"]},"
    "{\"id\":\"days\",\"component\":\"Column\",\"children\":{\"path\":\"/day/rows\",\"componentId\":\"day_t\"}},"
    "{\"id\":\"day_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/duty/rows\",\"componentId\":\"duty_t\"}},"
    "{\"id\":\"duty_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_all_document[] =
    "{\"surfaceId\":\"all\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"All\",\"icon\":\"home\",\"sources\":{\"all\":{\"read\":\"library.all\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/all/rows\",\"componentId\":\"one\"}},"
    "{\"id\":\"one\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_case_document[] =
    "{\"surfaceId\":\"case\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Case\",\"icon\":\"home\",\"sources\":{\"case\":{\"read\":\"library.case\",\"rows\":1}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/case/rows\",\"componentId\":\"one\"}},"
    "{\"id\":\"one\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_night_document[] =
    "{\"surfaceId\":\"night\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Night\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\","
    "\"args\":{\"brand\":2,\"night\":{\"param\":\"night\"}}}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_wide_document[] =
    "{\"surfaceId\":\"wide\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Wide\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Column\",\"children\":[\"loan_t\",\"people\"]},"
    "{\"id\":\"loan_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"people\",\"component\":\"Column\",\"children\":{\"path\":\"readers\",\"componentId\":\"reader\"}},"
    "{\"id\":\"reader\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}}]}";

static const char parts_chart_document[] =
    "{\"surfaceId\":\"lent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Lent\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\",\"rows\":1}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"lent_days\"}},"
    "{\"id\":\"lent_days\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
    "\"@accessibility\":{\"label\":\"Loans a day\"},\"rows\":{\"path\":\"days\"},\"label\":{\"@path\":\"day\"},\"unknown\":\"not known\","
    "\"children\":[\"lent\",\"fees\"]},"
    "{\"id\":\"lent\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Loans\","
    "\"value\":{\"@path\":\"lent_count\"}},"
    "{\"id\":\"fees\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Fees\","
    "\"value\":{\"@path\":\"fee_count\"}}]}";
static const char parts_go_document[] =
    "{\"surfaceId\":\"go\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Ways\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"loan_t\",\"action\":{\"event\":{\"name\":\"_go\","
    "\"context\":{\"to\":{\"@path\":\"open\"}}}}},"
    "{\"id\":\"loan_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_both_document[] =
    "{\"surfaceId\":\"both\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Both\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\"},"
    "\"days\":{\"read\":\"library.days\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"loans\",\"days\"]},"
    "{\"id\":\"loans\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"days\",\"component\":\"Column\",\"children\":{\"path\":\"/days/rows\",\"componentId\":\"day\"}},"
    "{\"id\":\"day\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_set_document[] =
    "{\"surfaceId\":\"set\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Set\",\"icon\":\"home\",\"sources\":{\"loans\":{\"read\":\"library.loans\","
    "\"args\":{\"brand\":{\"param\":\"many\"},\"night\":{\"param\":\"night\"}}}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
static const char parts_links_document[] =
    "{\"surfaceId\":\"links\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Outside\",\"icon\":\"home\",\"sources\":{}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"keys\",\"staff\"]},"
    "{\"id\":\"keys\",\"component\":\"Button\",\"child\":\"keys_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:keys\"}}}},"
    "{\"id\":\"keys_t\",\"component\":\"Text\",\"text\":\"Open the keys\"},"
    "{\"id\":\"staff\",\"component\":\"Button\",\"child\":\"staff_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:staff\"}}}},"
    "{\"id\":\"staff_t\",\"component\":\"Text\",\"text\":\"Open the door list\"}]}";

static void parts_repeated(rows *builder, const char *words, uint32_t times) {
    static char bytes[PARTS_TITLE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return;
    for (uint32_t index = 0; index < times; index++) core_buf_put_str(&text, core_str_from_cstr(words));
    rows_text_data(builder, KEY_TITLE, core_buf_str(&text));
}

static void parts_readers(rows *builder, const blocks_kit_read *read) {
    for (uint32_t index = 0; index < read->readers; index++) {
        rows_begin(builder, SHAPE_READER);
        rows_unsigned_data(builder, KEY_ID, index + 1);
        parts_repeated(builder, read->reader, read->reader_repeat);
    }
}

static void parts_lent(rows *builder, const blocks_kit_read *read) {
    for (uint32_t index = 0; index < read->days_lent; index++) {
        rows_begin(builder, SHAPE_LENT);
        rows_signed_data(builder, KEY_DAY, read->day + index);
        rows_unsigned_data(builder, KEY_COUNT, PARTS_LENT + index);
        rows_unsigned_data(builder, KEY_FEES, PARTS_FEES);
    }
}

static void parts_row(rows *builder, const blocks_kit_read *read, uint16_t shape, uint32_t index) {
    rows_begin(builder, shape);
    rows_unsigned_data(builder, KEY_ID, read->same_ids ? 1 : index + 1);
    parts_repeated(builder, read->title, read->title_repeat);
    if (shape == SHAPE_DUTY) return;
    if (read->day > 0) rows_signed_data(builder, KEY_DAY, read->day + index);
    if (shape == SHAPE_DAY) return;
    rows_cents_data(builder, KEY_FEE, 1234);
    rows_text_data(builder, KEY_SECRET, core_str_from_cstr(read->hidden));
    if (read->leads != NULL) rows_text_data(builder, KEY_OPEN, core_str_from_cstr(read->leads));
    parts_readers(builder, read);
    parts_lent(builder, read);
}

static void parts_fill(rows *builder, const void *subject, uint16_t shape) {
    const blocks_kit_read *read = subject;
    for (uint32_t index = 0; index < read->count; index++) parts_row(builder, read, shape, index);
    if (read->rest > 0) rows_rest(builder, shape, read->rest);
}

static void parts_fill_loans(rows *builder, const void *subject) {
    parts_fill(builder, subject, SHAPE_LOAN);
}

static void parts_fill_days(rows *builder, const void *subject) {
    parts_fill(builder, subject, SHAPE_DAY);
}

static void parts_fill_duty(rows *builder, const void *subject) {
    parts_fill(builder, subject, SHAPE_DUTY);
}

rows_fill_fn blocks_kit_fill(uint32_t read) {
    static const rows_fill_fn fills[BLOCKS_READS] = {parts_fill_loans, parts_fill_days, parts_fill_duty, parts_fill_loans};
    return fills[read];
}

static void parts_join_one(rows *builder, const rows_data *data, const char *before) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    char own[PARTS_ID_BYTES];
    core_buf_t text;
    while (rows_data_next(data, &place)) {
        if (!core_buf_init(&text, own, sizeof own)) return;
        core_buf_put_str(&text, core_str_from_cstr(before));
        core_buf_put_str(&text, rows_data_text(data, place, core_str_from_cstr("id"), digits));
        rows_begin(builder, SHAPE_JOINED);
        rows_text_data(builder, KEY_ID, core_buf_str(&text));
        rows_text_data(builder, KEY_TITLE, rows_data_text(data, place, core_str_from_cstr("title"), digits));
    }
}

static void parts_join(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    if (joining->read[0]) parts_join_one(builder, &joining->sources[0], "d");
    if (joining->read[1]) parts_join_one(builder, &joining->sources[1], "u");
}

static const char *const parts_also_id[] = {"id"};
static const face_from parts_from_day[] = {{.argument = "night", .source = "day", .column = "day"}};
static const face_source parts_next_sources[] = {{.name = "loan", .look = &parts_looks[BLOCKS_LOANS]}};
static const face_source parts_loans_sources[] = {{.name = "loans", .look = &parts_looks[BLOCKS_LOANS], .also = parts_also_id, .also_count = 1}};
static const face_source parts_team_sources[] = {
    {.name = "day", .look = &parts_looks[BLOCKS_DAYS]},
    {.name = "duty", .look = &parts_looks[BLOCKS_DUTY], .from = parts_from_day, .from_count = 1},
};
static const face_source parts_both_sources[] = {
    {.name = "loans", .look = &parts_looks[BLOCKS_LOANS], .also = parts_also_id, .also_count = 1},
    {.name = "days", .look = &parts_looks[BLOCKS_DAYS], .also = parts_also_id, .also_count = 1},
};
static const face_given parts_given[] = {{.argument = "brand", .parameter = "many"}, {.argument = "night", .parameter = "night"}};
static const face_source parts_given_sources[] = {
    {.name = "loans", .look = &parts_looks[BLOCKS_LOANS], .given = parts_given, .given_count = 2},
    {.name = "days", .look = &parts_looks[BLOCKS_DAYS]},
};
static const face_given parts_extra_given[] = {{.argument = "night", .fixed = "2027-01-16"}};
static const face_source parts_extra_sources[] = {
    {.name = "day", .look = &parts_looks[BLOCKS_DAYS]},
    {.name = "duty", .look = &parts_looks[BLOCKS_DUTY], .given = parts_extra_given, .given_count = 1, .extra = true},
};
static const screenblock_setting parts_settings[] = {
    {.key = "many", .title = "How many", .counting_word = "books", .first = "3", .least = 1, .most = PARTS_BRAND_MOST, .step = 1,
     .kind = SCREENBLOCK_NUMBER}};
static const face_source parts_case_sources[] = {{.name = "case", .look = &parts_looks[BLOCKS_CASE], .only = true}};
static const pageblocks_words parts_next_words[] = {{.name = "The next loan", .area = "the shelves", .calm = "No loan."}};
static const pageblocks_words parts_loans_words[] = {
    {.name = "The loans", .area = "the shelves", .calm = "No loans.", .one = "loan", .many = "loans"}};
static const pageblocks_words parts_team_words[] = {
    {.name = "The day", .area = "the days", .calm = "No day."},
    {.name = "The duty", .area = "the duty list", .calm = "No duty.", .one = "person", .many = "people"},
};
static const pageblocks_words parts_all_words[] = {{.name = "All things", .area = "all things", .calm = "Nothing.", .one = "thing", .many = "things"}};
static const pageblocks_words parts_both_words[] = {
    {.name = "The loans", .area = "the shelves", .calm = "No loans.", .one = "loan", .many = "loans"},
    {.name = "The days", .area = "the days", .calm = "No days.", .one = "day", .many = "days"},
};
static const pageblocks_words parts_case_words[] = {{.name = "The case", .area = "the cases", .calm = "No such case."}};
static const screenblock_drawn parts_drawn[PART_COUNT] = {
    {.name = "next", .document = parts_next_document, .sources = parts_next_sources, .number = 1, .source_count = 1},
    {.name = "loans", .document = parts_loans_document, .sources = parts_loans_sources, .number = 2, .source_count = 1},
    {.name = "team", .document = parts_team_document, .sources = parts_team_sources, .number = 3, .source_count = 2},
    {.name = "all", .document = parts_all_document, .sources = parts_team_sources, .join = parts_join, .joined = &parts_joined, .number = 4,
     .source_count = 2},
    {.name = "case", .document = parts_case_document, .sources = parts_case_sources, .number = 5, .source_count = 1},
    {.name = "night", .document = parts_night_document, .sources = parts_loans_sources, .number = 6, .source_count = 1},
    {.name = "wide", .document = parts_wide_document, .sources = parts_loans_sources, .number = 7, .source_count = 1},
    {.name = "go", .document = parts_go_document, .sources = parts_loans_sources, .number = 8, .source_count = 1},
    {.name = "both", .document = parts_both_document, .sources = parts_both_sources, .number = 9, .source_count = 2},
    {.name = "set", .document = parts_set_document, .sources = parts_loans_sources, .number = 10, .source_count = 1},
    {.name = "all", .document = parts_all_document, .sources = parts_given_sources, .join = parts_join, .joined = &parts_joined, .number = 11,
     .source_count = 2},
    {.name = "links", .document = parts_links_document, .number = 12},
    {.name = "all", .document = parts_all_document, .sources = parts_extra_sources, .join = parts_join, .joined = &parts_joined, .number = 13,
     .source_count = 2},
    {.name = "lent", .document = parts_chart_document, .sources = parts_loans_sources, .number = 14, .source_count = 1},
};
static const pageblocks_part parts_all[PART_COUNT] = {
    {.drawn = &parts_drawn[PART_NEXT], .words = parts_next_words},   {.drawn = &parts_drawn[PART_LOANS], .words = parts_loans_words},
    {.drawn = &parts_drawn[PART_TEAM], .words = parts_team_words},   {.drawn = &parts_drawn[PART_ALL], .words = parts_all_words},
    {.drawn = &parts_drawn[PART_CASE], .words = parts_case_words},   {.drawn = &parts_drawn[PART_NIGHT], .words = parts_loans_words},
    {.drawn = &parts_drawn[PART_WIDE], .words = parts_loans_words},  {.drawn = &parts_drawn[PART_GO], .words = parts_loans_words},
    {.drawn = &parts_drawn[PART_BOTH], .words = parts_both_words},
    {.drawn = &parts_drawn[PART_SET], .words = parts_loans_words, .settings = parts_settings, .setting_count = 1},
    {.drawn = &parts_drawn[PART_GIVEN], .words = parts_all_words, .settings = parts_settings, .setting_count = 1},
    {.drawn = &parts_drawn[PART_LINKS]},                            {.drawn = &parts_drawn[PART_EXTRA], .words = parts_all_words},
    {.drawn = &parts_drawn[PART_CHART], .words = parts_loans_words},
};

const pageblocks_part *blocks_kit_part(uint32_t part) {
    return &parts_all[part];
}
