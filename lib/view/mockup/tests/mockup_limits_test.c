#include "ctest/ctest.h"
#include "lib/view/mockup/tests/mockup_kit.h"

enum { LIMITS_BYTES = 65536, LIMITS_NAME = 16, LIMITS_FIT = 9538, LIMITS_ROOM = 11000 };

typedef struct limits_pair {
    const char *given;
    const char *fault;
} limits_pair;

typedef struct limits_list {
    const char *start;
    const char *before;
    const char *after;
    const char *end;
} limits_list;

static const char limits_create[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"page\",\"catalogId\":"
                                    "\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"";
static const char limits_parts[] = "{\"id\":\"root\",\"component\":\"Column\",\"children\":[]}";

static core_str_t limits_str(const char *text) {
    return core_str_from_cstr(text);
}

static void limits_put(core_buf_t *text, const limits_list *list, uint32_t count) {
    core_buf_put_str(text, limits_str(list->start));
    for (uint32_t index = 1; index <= count; index++) {
        if (index > 1) core_buf_put_char(text, ',');
        core_buf_put_str(text, limits_str(list->before));
        core_buf_put_u64(text, index);
        core_buf_put_str(text, limits_str(list->after));
    }
    core_buf_put_str(text, limits_str(list->end));
}

static bool limits_taps(uint32_t count) {
    static const limits_list ids = {"{\"id\":\"root\",\"component\":\"Column\",\"children\":[", "\"b", "\"", "]},"};
    static const limits_list buttons = {"", "{\"id\":\"b", "\",\"component\":\"Button\",\"action\":{\"event\":{\"name\":\"pay\"}}}", ""};
    static const limits_list taps = {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[", "{\"page\":\"cart\",\"part\":\"b", "\",\"next\":\"cart\"}", "]}"};
    static char part_bytes[LIMITS_BYTES];
    static char tap_bytes[LIMITS_BYTES];
    core_buf_t parts;
    core_buf_t about;
    if (!core_buf_init(&parts, part_bytes, sizeof part_bytes) || !core_buf_init(&about, tap_bytes, sizeof tap_bytes)) return false;
    limits_put(&parts, &ids, count);
    limits_put(&parts, &buttons, count);
    limits_put(&about, &taps, count);
    mockup_kit_begin();
    mockup_kit_file("about.json", core_buf_str(&about));
    mockup_kit_page("1/cart.jsonl", core_buf_cstr(&parts), "");
    return mockup_kit_read();
}

static void t_forty_taps_pass(ctest_t *test) {
    CHECK(test, limits_taps(MOCKUP_TAPS_MAX));
    CHECK_EQ_U64(test, mockup_kit_set()->jump_count, MOCKUP_TAPS_MAX);
    CHECK(test, !limits_taps(MOCKUP_TAPS_MAX + 1));
    CHECK_EQ_STR(test, mockup_kit_fault(), "about.json: taps are more than 40");
}

static bool limits_names(uint32_t count) {
    static const limits_list names = {"", "\"n", "\":1", ""};
    static char bytes[LIMITS_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return false;
    limits_put(&text, &names, count);
    return mockup_kit_one(limits_parts, core_buf_cstr(&text));
}

static void t_sixty_four_names_in_the_data_pass(ctest_t *test) {
    CHECK(test, limits_names(MOCKUP_DATA_MAX));
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockup_kit_data("/m1/n64"), "1");
    CHECK(test, !limits_names(MOCKUP_DATA_MAX + 1));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: n65 is name 65 in the data, and 64 is the most");
}

static bool limits_newlines(uint32_t count) {
    static char bytes[LIMITS_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return false;
    core_buf_put_str(&text, limits_str("{\"id\":\"pay\",\"component\":\"Text\",\"text\":\""));
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(&text, limits_str("\\n"));
    core_buf_put_str(&text, limits_str("\"}"));
    return mockup_kit_part(core_buf_cstr(&text));
}

static void t_the_parts_are_not_larger_than_their_room(ctest_t *test) {
    CHECK(test, limits_newlines(LIMITS_FIT));
    CHECK_EQ_U64(test, mockup_kit_set()->bytes[0][0], MOCKUP_DRAWN_MAX);
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK(test, !limits_newlines(LIMITS_FIT + 1));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: has more than 57344 bytes of parts when it is drawn");
    CHECK(test, !limits_newlines(LIMITS_ROOM));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: pay: text is too large");
}

static void t_twenty_five_files_pass(ctest_t *test) {
    static char names[MOCKUP_FILES_MAX][LIMITS_NAME];
    mockup_kit_begin();
    mockup_kit_file("about.json", limits_str("{\"title\":\"Pay\",\"why\":{\"1\":\"One\",\"2\":\"Two\",\"3\":\"Three\"}}"));
    for (uint32_t index = 0; index < MOCKUP_FILES_MAX - 1; index++) {
        core_buf_t name;
        CHECK(test, core_buf_init(&name, names[index], sizeof names[index]));
        core_buf_put_u64(&name, index / MOCKUP_SCREENS_MAX + 1);
        core_buf_put_str(&name, limits_str("/s"));
        core_buf_put_u64(&name, index % MOCKUP_SCREENS_MAX);
        core_buf_put_str(&name, limits_str(".jsonl"));
        mockup_kit_page(names[index], limits_parts, "");
    }
    CHECK(test, mockup_kit_read());
    CHECK_EQ_U64(test, mockup_kit_set()->variant_count, MOCKUP_VARIANTS_MAX);
    CHECK_EQ_U64(test, mockup_kit_set()->screen_count, MOCKUP_SCREENS_MAX);
    mockup_kit_page("3/s7.jsonl", limits_parts, "");
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "the mockup: has more than 25 files");
}

static void t_a_file_stands_there_once(ctest_t *test) {
    mockup_kit_begin();
    mockup_kit_file("about.json", limits_str(mockup_kit_about));
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "the mockup: has no page");
    mockup_kit_page("1/cart.jsonl", limits_parts, "");
    mockup_kit_page("1/Zoo.jsonl", limits_parts, "");
    CHECK(test, mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_set()->screens[0], "Zoo");
    CHECK_EQ_STR(test, mockup_kit_set()->screens[1], "cart");
    mockup_kit_page("1/cart.jsonl", limits_parts, "");
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: is given twice");
}

static void t_a_bad_part_of_about_is_named(ctest_t *test) {
    static const limits_pair rows[] = {
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":{}}", "about.json: taps must be a list"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[{\"page\":\"cart\",\"next\":\"cart\"}]}", "about.json: taps need page, part and next"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"\"}}", "about.json: why needs one sentence of 1 to 160 readable bytes for each variant"},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        mockup_kit_begin();
        mockup_kit_file("about.json", limits_str(rows[index].given));
        mockup_kit_page("1/cart.jsonl", limits_parts, "");
        CHECK(test, !mockup_kit_read());
        CHECK_EQ_STR(test, mockup_kit_fault(), rows[index].fault);
    }
}

static void limits_line(ctest_t *test, const char *start, const limits_pair *row) {
    static char bytes[LIMITS_BYTES];
    core_buf_t text;
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    core_buf_put_str(&text, limits_str(start));
    core_buf_put_str(&text, limits_str(row->given));
    mockup_kit_begin();
    mockup_kit_file("about.json", limits_str(mockup_kit_about));
    mockup_kit_file("1/cart.jsonl", core_buf_str(&text));
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), row->fault);
}

static void t_a_bad_line_is_named(ctest_t *test) {
    static const limits_pair none = {"", "1/cart.jsonl: is empty"};
    static const limits_pair rows[] = {
        {"}}\n{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"page\"}}", "1/cart.jsonl: createSurface stands here twice"},
        {",\"theme\":\"dark\"}}", "1/cart.jsonl: theme is not known in createSurface"},
        {",\"components\":{}}}", "1/cart.jsonl: components must be a list"},
        {",\"dataModel\":3}}", "1/cart.jsonl: the data must be one object"},
        {",\"dataModel\":{\"sum\":1}}}\n{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"page\",\"value\":{\"sum\":2}}}",
         "1/cart.jsonl: sum is written twice in the data"},
        {"}}\n{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"page\",\"path\":\"/sum\",\"value\":{\"sum\":2}}}",
         "1/cart.jsonl: write the data in one piece, without a path"},
    };
    limits_line(test, "", &none);
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) limits_line(test, limits_create, &rows[index]);
}

static void t_a_bad_value_is_named(ctest_t *test) {
    static const limits_pair rows[] = {
        {"{\"id\":\"pay\",\"component\":\"Card\",\"child\":3}", "1/cart.jsonl: pay: child must be the id of a part"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":{\"@call\":\"required\",\"catalogId\":\"other\"}}",
         "1/cart.jsonl: pay: other is not a known catalog"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":{\"@call\":\"required\",\"now\":1}}", "1/cart.jsonl: pay: now is not known in a call"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":{\"@path\":\"/sum\"}}}}",
         "1/cart.jsonl: pay: formatString needs its value written out as one text"},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        CHECK(test, !mockup_kit_part(rows[index].given));
        CHECK_EQ_STR(test, mockup_kit_fault(), rows[index].fault);
    }
}

CTEST_SUITE("mockup_limits", {"forty_taps_pass", t_forty_taps_pass}, {"sixty_four_names_in_the_data_pass", t_sixty_four_names_in_the_data_pass},
            {"the_parts_are_not_larger_than_their_room", t_the_parts_are_not_larger_than_their_room},
            {"twenty_five_files_pass", t_twenty_five_files_pass}, {"a_file_stands_there_once", t_a_file_stands_there_once},
            {"a_bad_part_of_about_is_named", t_a_bad_part_of_about_is_named}, {"a_bad_line_is_named", t_a_bad_line_is_named},
            {"a_bad_value_is_named", t_a_bad_value_is_named})
