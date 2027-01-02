#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"

enum {
    PLACE_SHAPE = 1,
    PLACE_LINE_SHAPE = 2,
    PLACE_COLUMNS = 7,
    PLACE_DAYS_BIT = 1u << 1,
    PLACE_LIST_BIT = 1u << 0,
    PLACE_SECOND_LIST_BIT = 1u << 1,
    PLACE_DOC_BYTES = 8192,
    PLACE_WHY_BYTES = 1024
};

static const char place_refusal[] =
    "a form that is sent with a value of its page needs a read that is asked with the night, the month or the thing of the address.";

static const rows_field place_base_columns[PLACE_COLUMNS] = {
    {.name = "id", .shape = PLACE_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Row", .fact = "The row"},
    {.name = "night_day", .shape = PLACE_SHAPE, .key = 2, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Day", .fact = "The day"},
    {.name = "note", .shape = PLACE_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 24, .label = "Note"},
    {.name = "id", .shape = PLACE_LINE_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Line", .fact = "The line"},
    {.name = "line_day", .shape = PLACE_LINE_SHAPE, .key = 2, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Line day", .fact = "The line day"},
    {.name = "words", .shape = PLACE_LINE_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Words"},
    {.name = "item_note", .shape = PLACE_LINE_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 24, .label = "Item note"},
};

static const rows_list place_lists[] = {{.name = "lines", .shape = PLACE_LINE_SHAPE, .parent = PLACE_SHAPE, .row_limit = 4}};
static const char *const place_save_takes[] = {"line", "date"};
static const char *const place_rows_takes[] = {"rows", "tag"};
static const char *const place_two_takes[] = {"first", "second", "tag"};
static const screendoc_press place_presses[] = {
    {.name = "desk.save", .takes = place_save_takes, .word = "Save note", .take_count = 1, .may_count = 1,
     .days = PLACE_DAYS_BIT, .fields = true},
    {.name = "desk.save_rows", .takes = place_rows_takes, .word = "Save rows", .take_count = 1, .may_count = 1,
     .lists = PLACE_LIST_BIT, .fields = true},
    {.name = "desk.save_two", .takes = place_two_takes, .word = "Save two", .take_count = 2, .may_count = 1,
     .lists = PLACE_LIST_BIT | PLACE_SECOND_LIST_BIT, .fields = true},
};
static const screendoc_parameter place_parameters[] = {
    {.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT},
    {.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH},
    {.name = "thing", .kind = SCREENDOC_ARGUMENT_PICK},
};
static const face_argument place_night_face_args[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};
static const screendoc_argument place_night_doc_args[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const face_argument place_month_face_args[] = {{.name = "month", .kind = FACE_ARGUMENT_MONTH, .required = true}};
static const screendoc_argument place_month_doc_args[] = {{.name = "month", .kind = SCREENDOC_ARGUMENT_MONTH}};
static const face_argument place_thing_face_args[] = {{.name = "thing", .kind = FACE_ARGUMENT_PICK, .byte_limit = 24, .required = true}};
static const screendoc_argument place_thing_doc_args[] = {{.name = "thing", .kind = SCREENDOC_ARGUMENT_PICK, .least = 1, .most = 24}};
static const pageblocks_words place_words_one[] = {{.name = "Notes", .area = "the desk", .calm = "No notes."}};
static const pageblocks_words place_words_two[] = {
    {.name = "Notes", .area = "the desk", .calm = "No notes."},
    {.name = "More", .area = "the desk", .calm = "No more."},
};
static const char *const place_also_ids[] = {"id", "lines/id"};
static const screenblock_setting place_thing_setting[] = {
    {.key = "thing", .title = "Which item", .counting_word = "items", .first = "item_one", .read = "desk.list", .kind = SCREENBLOCK_FROM_READ},
};

static const char place_form_head[] =
    "{\"surfaceId\":\"place_test\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"edit\",\"sources\":{";
static const char place_form_mid[] =
    "}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"form\",\"list\"]},"
    "{\"id\":\"form\",\"component\":\"Form\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"children\":[\"line\"]},"
    "{\"id\":\"line\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Line\","
    "\"error\":{\"@path\":\"/form/faults/line\"},\"child\":\"line_in\"},"
    "{\"id\":\"line_in\",\"component\":\"TextField\",\"label\":\"Line\",\"value\":{\"@path\":\"/form/line\"}},";
static const char place_top_mid[] =
    "}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"form\",\"list\",\"save\"]},"
    "{\"id\":\"form\",\"component\":\"Form\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"children\":[\"line\"]},"
    "{\"id\":\"line\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Line\","
    "\"error\":{\"@path\":\"/form/faults/line\"},\"child\":\"line_in\"},"
    "{\"id\":\"line_in\",\"component\":\"TextField\",\"label\":\"Line\",\"value\":{\"@path\":\"/form/line\"}},";
static const char place_plain_mid[] = "}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"save\"]},";

static const char place_src_night[] = "\"notes\":{\"read\":\"desk.notes\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}";
static const char place_src_fixed[] = "\"notes\":{\"read\":\"desk.notes\",\"args\":{\"night\":\"2027-01-13\"},\"rows\":1}";
static const char place_src_month[] = "\"notes\":{\"read\":\"desk.notes\",\"args\":{\"month\":{\"param\":\"month\"}},\"rows\":1}";
static const char place_src_thing[] = "\"notes\":{\"read\":\"desk.notes\",\"args\":{\"thing\":{\"param\":\"thing\"}},\"rows\":1}";
static const char place_src_joined[] = "\"notes\":{\"read\":\"desk.notes\",\"rows\":1}";
static const char place_src_two_mixed[] =
    "\"notes\":{\"read\":\"desk.notes\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1},"
    "\"more\":{\"read\":\"desk.more\",\"args\":{\"night\":\"2027-01-13\"},\"rows\":1}";

static const char place_row_save[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save\","
    "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save note\"}]}";

static const char place_row_fixed[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save\","
    "\"context\":{\"date\":\"2027-01-13\",\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save note\"}]}";

static const char place_row_inputs[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"note_in\"}},"
    "{\"id\":\"note_in\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"/notes/rows\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}]}";

static const char place_nested_save[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"lines\"]},"
    "{\"id\":\"lines\",\"component\":\"Column\",\"children\":{\"path\":\"lines\",\"componentId\":\"line_b\"}},"
    "{\"id\":\"line_b\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save\","
    "\"context\":{\"date\":{\"@path\":\"line_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save note\"}]}";

static const char place_top_one[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"note_in\"}},"
    "{\"id\":\"note_in\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"/notes/rows\"},\"tag\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}]}";

static const char place_top_two[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":[\"l1\",\"l2\"]},"
    "{\"id\":\"l1\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"n1\"}},"
    "{\"id\":\"n1\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"l2\",\"component\":\"Column\",\"children\":{\"path\":\"/more/rows\",\"componentId\":\"n2\"}},"
    "{\"id\":\"n2\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save_two\","
    "\"context\":{\"first\":{\"@path\":\"/notes/rows\"},\"second\":{\"@path\":\"/more/rows\"},\"tag\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save two\"}]}";

static const char place_row_other_src[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.save\","
    "\"context\":{\"date\":{\"@path\":\"/more/rows\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save note\"}]}";

static void place_dummy_join(rows *builder, const void *subject) {
    (void)builder;
    (void)subject;
}

static rows_field place_columns[PLACE_COLUMNS];
static rows_table place_table;
static face_look place_looks[2];
static face_source place_sources[2];
static screenblock_drawn place_drawn;
static pageblocks_part place_part;
static screendoc_read place_reads[2];
static screendoc_rules place_rules;
static pageblocks_bound place_bound;
static char place_text[PLACE_DOC_BYTES];
static char place_why[PLACE_WHY_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char place_arena[PAGEBLOCKS_ARENA_BYTES];

static const char *place_doc(const char *sources, const char *middle, const char *tail) {
    core_buf_t out;
    CORE_BUF_START(&out, place_text);
    core_buf_put_str(&out, core_str_from_cstr(place_form_head));
    core_buf_put_str(&out, core_str_from_cstr(sources));
    core_buf_put_str(&out, core_str_from_cstr(middle));
    core_buf_put_str(&out, core_str_from_cstr(tail));
    return core_buf_cstr(&out);
}

static void place_setup(const face_argument *face_args, const screendoc_argument *doc_args, uint16_t arg_count) {
    memcpy(place_columns, place_base_columns, sizeof place_columns);
    place_table = (rows_table){.columns = place_columns, .lists = place_lists, .shape = PLACE_SHAPE, .column_count = PLACE_COLUMNS, .list_count = 1};
    place_looks[0] = (face_look){.read = "desk.notes", .thing = &place_table, .arguments = face_args, .argument_count = arg_count,
                                 .way = FACE_COLLECT, .class = FACE_QUIET};
    place_sources[0] = (face_source){.name = "notes", .look = &place_looks[0], .also = place_also_ids, .also_count = 2};
    place_drawn = (screenblock_drawn){.name = "place_test", .sources = place_sources, .number = 1, .source_count = 1};
    place_part = (pageblocks_part){.drawn = &place_drawn, .words = place_words_one};
    place_reads[0] = (screendoc_read){.name = "desk.notes", .table = &place_table, .says = "night_day", .arguments = doc_args, .argument_count = arg_count};
    place_rules = (screendoc_rules){.reads = place_reads, .presses = place_presses, .parameters = place_parameters,
                                    .read_count = 1, .press_count = 3, .parameter_count = 3, .moves = true};
}

static bool place_bind(const char *document) {
    core_arena_t arena;
    core_buf_t why;
    place_drawn.document = document;
    memset(place_why, 0, sizeof place_why);
    CORE_BUF_START(&why, place_why);
    const pageblocks_binding binding = {.documents = &place_rules, .arena = &arena, .why = &why};
    return core_arena_init(&arena, place_arena, sizeof place_arena) && pageblocks_bind_why(&place_bound, &place_part, NULL, &binding) &&
           core_arena_used(&arena) == 0;
}

static bool place_refused_why(const char *document) {
    return !place_bind(document) && strstr(place_why, place_refusal) != NULL;
}

static void t_night_source_taken_and_fixed_day_refused(ctest_t *test) {
    place_setup(place_night_face_args, place_night_doc_args, 1);
    CHECK(test, place_bind(place_doc(place_src_night, place_form_mid, place_row_save)));
    CHECK(test, pageblocks_bound_fits_place(&place_bound, PAGEBLOCKS_PLACE_NIGHT));
    CHECK(test, !pageblocks_bound_fits_place(&place_bound, 0u));
    CHECK(test, !pageblocks_bound_fits_place(&place_bound, PAGEBLOCKS_PLACE_MONTH));
    CHECK(test, place_refused_why(place_doc(place_src_fixed, place_form_mid, place_row_save)));
}

static void t_month_and_thing_sources_taken_and_setting_refused(ctest_t *test) {
    place_setup(place_month_face_args, place_month_doc_args, 1);
    CHECK(test, place_bind(place_doc(place_src_month, place_form_mid, place_row_save)));
    CHECK(test, pageblocks_bound_fits_place(&place_bound, PAGEBLOCKS_PLACE_MONTH));
    place_setup(place_thing_face_args, place_thing_doc_args, 1);
    CHECK(test, place_bind(place_doc(place_src_thing, place_form_mid, place_row_save)));
    CHECK(test, pageblocks_bound_fits_place(&place_bound, PAGEBLOCKS_PLACE_THING));
    place_part.settings = place_thing_setting;
    place_part.setting_count = 1;
    CHECK(test, place_refused_why(place_doc(place_src_thing, place_form_mid, place_row_save)));
}

static void t_form_with_fixed_words_and_row_inputs_taken(ctest_t *test) {
    place_setup(place_night_face_args, place_night_doc_args, 1);
    CHECK(test, place_bind(place_doc(place_src_fixed, place_form_mid, place_row_fixed)));
    CHECK(test, pageblocks_bound_fits_place(&place_bound, 0u));
    CHECK(test, place_bind(place_doc(place_src_fixed, place_plain_mid, place_row_inputs)));
    CHECK(test, pageblocks_bound_fits_place(&place_bound, 0u));
}

static void t_nested_list_button_refused_with_fixed_day(ctest_t *test) {
    place_setup(place_night_face_args, place_night_doc_args, 1);
    CHECK(test, place_refused_why(place_doc(place_src_fixed, place_form_mid, place_nested_save)));
    CHECK(test, place_bind(place_doc(place_src_night, place_form_mid, place_nested_save)));
}

static void t_joined_block_checks_every_source_and_setting(ctest_t *test) {
    static const face_given night_given[] = {{.argument = "night", .parameter = "night"}};
    static const face_given fixed_given[] = {{.argument = "night", .fixed = "2027-01-13"}};
    static const face_given thing_given[] = {{.argument = "thing", .parameter = "thing"}};
    place_setup(place_night_face_args, place_night_doc_args, 1);
    place_drawn.join = place_dummy_join;
    place_drawn.joined = &place_table;
    place_sources[0].given = night_given;
    place_sources[0].given_count = 1;
    CHECK(test, place_bind(place_doc(place_src_joined, place_form_mid, place_row_save)));
    place_sources[0].given = fixed_given;
    CHECK(test, place_refused_why(place_doc(place_src_joined, place_form_mid, place_row_save)));
    place_setup(place_thing_face_args, place_thing_doc_args, 1);
    place_drawn.join = place_dummy_join;
    place_drawn.joined = &place_table;
    place_sources[0].given = thing_given;
    place_sources[0].given_count = 1;
    place_part.settings = place_thing_setting;
    place_part.setting_count = 1;
    CHECK(test, place_refused_why(place_doc(place_src_joined, place_form_mid, place_row_save)));
}

static void t_joined_block_mixed_sources_refused(ctest_t *test) {
    static const face_given night_given[] = {{.argument = "night", .parameter = "night"}};
    static const face_given fixed_given[] = {{.argument = "night", .fixed = "2027-01-13"}};
    place_setup(place_night_face_args, place_night_doc_args, 1);
    place_looks[1] = place_looks[0];
    place_looks[1].read = "desk.more";
    place_sources[0].given = night_given;
    place_sources[0].given_count = 1;
    place_sources[1] = (face_source){.name = "more", .look = &place_looks[1], .given = fixed_given, .given_count = 1};
    place_drawn.source_count = 2;
    place_drawn.join = place_dummy_join;
    place_drawn.joined = &place_table;
    place_part.words = place_words_two;
    CHECK(test, place_refused_why(place_doc(place_src_joined, place_form_mid, place_row_save)));
}

static void t_top_button_checks_all_sources_and_row_forbids_other(ctest_t *test) {
    place_setup(place_night_face_args, place_night_doc_args, 1);
    CHECK(test, place_bind(place_doc(place_src_night, place_top_mid, place_top_one)));
    CHECK(test, place_refused_why(place_doc(place_src_fixed, place_top_mid, place_top_one)));
    place_looks[1] = place_looks[0];
    place_looks[1].read = "desk.more";
    place_sources[1] = (face_source){.name = "more", .look = &place_looks[1], .also = place_also_ids, .also_count = 2};
    place_reads[1] = place_reads[0];
    place_reads[1].name = "desk.more";
    place_drawn.source_count = 2;
    place_part.words = place_words_two;
    place_rules.read_count = 2;
    CHECK(test, place_refused_why(place_doc(place_src_two_mixed, place_top_mid, place_top_two)));
    CHECK(test, !place_bind(place_doc(place_src_two_mixed, place_form_mid, place_row_other_src)));
    CHECK(test, strstr(place_why, "starts at the top") != NULL);
}

CTEST_SUITE("pageblocks_bind_place",
            {"night_source_taken_and_fixed_day_refused", t_night_source_taken_and_fixed_day_refused},
            {"month_and_thing_sources_taken_and_setting_refused", t_month_and_thing_sources_taken_and_setting_refused},
            {"form_with_fixed_words_and_row_inputs_taken", t_form_with_fixed_words_and_row_inputs_taken},
            {"nested_list_button_refused_with_fixed_day", t_nested_list_button_refused_with_fixed_day},
            {"joined_block_checks_every_source_and_setting", t_joined_block_checks_every_source_and_setting},
            {"joined_block_mixed_sources_refused", t_joined_block_mixed_sources_refused},
            {"top_button_checks_all_sources_and_row_forbids_other", t_top_button_checks_all_sources_and_row_forbids_other})
