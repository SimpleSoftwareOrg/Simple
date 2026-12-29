#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { BIND_BYTES = 65536, BIND_SOURCES = SCREENBLOCK_SOURCES, BIND_READS = 5, BIND_COLUMNS = 16, BIND_DOCUMENT = SCREENDOC_BYTES_MAX };
enum { BIND_PARTS = 160, BIND_GROUPS = 8, BIND_GROUP = 19, BIND_LAST = 16, BIND_GIVEN = 9 };

typedef struct bind_try {
    pageblocks_part part;
    screenblock_drawn drawn;
    face_source sources[BIND_SOURCES];
    face_look look;
    pageblocks_words words[BIND_SOURCES];
    rows_table table;
    rows_field columns[BIND_COLUMNS];
    screendoc_read reads[BIND_READS];
    screendoc_rules documents;
} bind_try;

static bind_try bind_all;
static pageblocks_bound bind_bound;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bind_arena[PAGEBLOCKS_ARENA_BYTES];

static bind_try *bind_begin(uint32_t part) {
    const pageblocks_part *known = blocks_kit_part(part);
    memset(&bind_all, 0, sizeof bind_all);
    bind_all.drawn = *known->drawn;
    if (known->drawn->source_count > 0) bind_all.look = *known->drawn->sources[0].look;
    for (uint32_t index = 0; index < known->drawn->source_count; index++) bind_all.sources[index] = known->drawn->sources[index];
    for (uint32_t index = 0; index < (known->drawn->join != NULL ? 1 : known->drawn->source_count); index++) bind_all.words[index] = known->words[index];
    for (uint32_t index = 0; index < BIND_READS; index++) bind_all.reads[index] = blocks_kit_documents.reads[index];
    bind_all.documents = blocks_kit_documents;
    bind_all.documents.reads = bind_all.reads;
    bind_all.drawn.sources = bind_all.sources;
    bind_all.part = *known;
    bind_all.part.drawn = &bind_all.drawn;
    bind_all.part.words = bind_all.words;
    return &bind_all;
}

static bool bind_good(void) {
    core_arena_t arena;
    if (!core_arena_init(&arena, bind_arena, sizeof bind_arena)) return false;
    bool good = pageblocks_bind(&bind_bound, &bind_all.part, &bind_all.documents, &arena);
    return good && bind_bound.part == &bind_all.part && core_arena_used(&arena) == 0;
}

static bool bind_changed(const char *old, const char *fresh) {
    static char text[BIND_BYTES];
    core_buf_t out;
    core_str_t before = {0};
    core_str_t after = {0};
    bind_try *work = &bind_all;
    if (!core_buf_init(&out, text, sizeof text)) return true;
    if (!core_str_split_once(core_str_from_cstr(work->drawn.document), core_str_from_cstr(old), &before, &after)) return true;
    core_buf_put_str(&out, before);
    core_buf_put_str(&out, core_str_from_cstr(fresh));
    core_buf_put_str(&out, after);
    work->drawn.document = core_buf_cstr(&out);
    return bind_good();
}

static bool bind_named_path(uint32_t place, const char *path) {
    static char first[BIND_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, first, sizeof first)) return false;
    core_buf_put_str(&out, core_str_from_cstr(bind_all.drawn.document));
    bind_all.drawn.document = core_buf_cstr(&out);
    return bind_changed(place == 0 ? "/loans/rows" : "/days/rows", path);
}

static bool bind_edited(uint32_t part, const char *old, const char *fresh) {
    (void)bind_begin(part);
    return bind_changed(old, fresh);
}

static void t_a_copy_of_each_part_binds(ctest_t *test) {
    for (uint32_t part = 0; part < PART_COUNT; part++) {
        (void)bind_begin(part);
        CHECK(test, bind_good());
    }
    CHECK(test, bind_edited(PART_NEXT, "Next is", "Then"));
}

static void t_a_source_of_the_document_is_a_source_of_the_block(ctest_t *test) {
    CHECK(test, !bind_edited(PART_NEXT, "\"loan\":{\"read\"", "\"lent\":{\"read\""));
    CHECK(test, !bind_edited(PART_NEXT, "library.loans", "library.days"));
    bind_begin(PART_TEAM)->drawn.source_count = 1;
    CHECK(test, !bind_good());
    bind_begin(PART_ALL)->drawn.joined = NULL;
    CHECK(test, !bind_good());
}

static void t_arguments_are_known_given_once_and_none_is_missing(ctest_t *test) {
    CHECK(test, !bind_edited(PART_NIGHT, "\"param\":\"night\"", "\"param\":\"month\""));
    CHECK(test, !bind_edited(PART_TEAM, "\"read\":\"library.duty\"", "\"read\":\"library.duty\",\"args\":{\"night\":\"2025-12-26\"}"));
    bind_begin(PART_TEAM)->sources[1].from_count = 0;
    CHECK(test, !bind_good());
}

static void t_a_look_that_is_never_shown_is_no_source(ctest_t *test) {
    bind_try *work = bind_begin(PART_NEXT);
    work->sources[0].look = &work->look;
    CHECK(test, bind_good());
    work->look.class = FACE_NEVER;
    CHECK(test, !bind_good());
}

static void t_a_sentence_from_one_row_asks_for_one(ctest_t *test) {
    CHECK(test, !bind_edited(PART_NEXT, ",\"rows\":1", ""));
    CHECK(test, !bind_edited(PART_NEXT, "\"rows\":1", "\"rows\":2"));
    bind_begin(PART_LOANS)->words[0].one = NULL;
    CHECK(test, !bind_good());
    bind_begin(PART_LOANS)->words[0].calm = NULL;
    CHECK(test, !bind_good());
}

static const char bind_reader[] = "{\"id\":\"reader\",\"component\":\"Text\"";
static const char bind_reader_button[] =
    "{\"id\":\"reader\",\"component\":\"Button\",\"child\":\"reader_t\",\"action\":{\"event\":{\"name\":\"library.open\","
    "\"context\":{\"id\":{\"@path\":\"id\"}}}}},{\"id\":\"reader_t\",\"component\":\"Text\"";

static rows_field *bind_own_table(uint32_t part) {
    bind_try *work = bind_begin(part);
    work->table = *work->look.thing;
    for (uint32_t index = 0; index < work->table.column_count; index++) work->columns[index] = work->look.thing->columns[index];
    work->table.columns = work->columns;
    work->look.thing = &work->table;
    work->sources[0].look = &work->look;
    work->reads[0].table = &work->table;
    return work->columns;
}

static void t_a_button_in_rows_needs_an_id_everybody_may_see(ctest_t *test) {
    CHECK(test, bind_edited(PART_WIDE, bind_reader, bind_reader_button));
    bind_all.sources[0].also_count = 0;
    CHECK(test, !bind_good());
    rows_field *columns = bind_own_table(PART_LOANS);
    CHECK_EQ_STR(test, columns[0].name, "id");
    CHECK(test, bind_good() && bind_bound.sources[0].pressed);
    columns[0].class = ROWS_CLASS_GUEST;
    CHECK(test, !bind_good());
    columns = bind_own_table(PART_NIGHT);
    columns[0].class = ROWS_CLASS_GUEST;
    CHECK(test, bind_good() && !bind_bound.sources[0].pressed);
}

static void t_a_column_that_is_a_link_or_has_no_class_is_not_shown_yet(ctest_t *test) {
    static const char *const also[] = {"id", "secret"};
    rows_field *columns = bind_own_table(PART_WIDE);
    CHECK_EQ_STR(test, columns[1].name, "title");
    CHECK(test, bind_good());
    columns[1].kind = ROWS_COLUMN_LINK;
    CHECK(test, !bind_good());
    columns[1].kind = ROWS_COLUMN_WORDS;
    CHECK_EQ_STR(test, columns[4].name, "secret");
    bind_all.sources[0].also = also;
    bind_all.sources[0].also_count = 2;
    CHECK(test, bind_good());
    columns[4].kind = ROWS_COLUMN_LINK;
    CHECK(test, !bind_good());
    columns[4].kind = ROWS_COLUMN_WORDS;
    columns[1].class = 0;
    CHECK(test, !bind_good());
}

static bool bind_named(uint32_t place, const char *old, const char *name) {
    char quoted[BIND_COLUMNS * 3];
    char path[BIND_COLUMNS * 3];
    core_buf_t out;
    (void)bind_begin(PART_BOTH);
    bind_all.sources[place].name = name;
    if (!core_buf_init(&out, quoted, sizeof quoted)) return false;
    core_buf_put_str(&out, core_str_from_cstr(name));
    core_buf_put_str(&out, core_str_from_cstr("\":{\"read"));
    (void)bind_changed(old, core_buf_cstr(&out));
    if (!core_buf_init(&out, path, sizeof path)) return false;
    core_buf_put_char(&out, '/');
    core_buf_put_str(&out, core_str_from_cstr(name));
    core_buf_put_str(&out, core_str_from_cstr("/rows"));
    return bind_named_path(place, core_buf_cstr(&out));
}

static void t_a_later_list_has_a_name_of_15_bytes_at_most(ctest_t *test) {
    CHECK(test, bind_named(1, "days\":{\"read", "days_of_a_month"));
    CHECK(test, !bind_named(1, "days\":{\"read", "days_of_a_months"));
    CHECK(test, bind_named(0, "loans\":{\"read", "loans_of_a_month"));
}

static void t_a_link_names_the_thing_it_leads_to(ctest_t *test) {
    rows_field *columns = bind_own_table(PART_GO);
    CHECK_EQ_STR(test, columns[7].name, "open");
    CHECK(test, bind_good() && bind_bound.sources[0].pressed);
    columns[7].thing = NULL;
    CHECK(test, !bind_good());
}

static bool bind_set(screenblock_setting setting) {
    static screenblock_setting settings[1];
    (void)bind_begin(PART_SET);
    settings[0] = setting;
    bind_all.part.settings = settings;
    bind_all.part.setting_count = 1;
    return bind_good();
}

static void t_a_setting_is_sound_and_fits_the_argument_it_is_for(ctest_t *test) {
    static const char *const choices[] = {"3", "4"};
    const screenblock_setting known = blocks_kit_part(PART_SET)->settings[0];
    screenblock_setting setting = known;
    CHECK(test, bind_set(known));
    setting.most = 10;
    CHECK(test, !bind_set(setting));
    setting = known;
    setting.least = 0;
    CHECK(test, !bind_set(setting));
    setting = known;
    setting.first = "10";
    CHECK(test, !bind_set(setting));
    setting = known;
    setting.key = "some";
    CHECK(test, !bind_set(setting));
    setting = (screenblock_setting){.key = "many", .title = "How many", .first = "3", .choices = choices, .choice_count = 2, .kind = SCREENBLOCK_CHOICE};
    CHECK(test, !bind_set(setting));
}

static void t_a_choice_of_whole_numbers_is_a_number(ctest_t *test) {
    static const char *const fits[] = {"1", "4", "9"};
    static const char *const above[] = {"1", "4", "10"};
    static const char *const below[] = {"0", "4", "9"};
    static const char *const words[] = {"1", "4", "all"};
    screenblock_setting setting = {.key = "many", .title = "How many", .counting_word = "books", .first = "4", .choices = fits, .choice_count = 3,
                                   .kind = SCREENBLOCK_CHOICE};
    CHECK(test, bind_set(setting));
    setting.choices = above;
    CHECK(test, !bind_set(setting));
    setting.choices = below;
    CHECK(test, !bind_set(setting));
    setting.choices = words;
    CHECK(test, !bind_set(setting));
    setting.choices = fits;
    setting.counting_word = NULL;
    CHECK(test, !bind_set(setting));
}

static void t_a_choice_is_one_the_argument_takes(ctest_t *test) {
    static const char *const offered[] = {"new", "old"};
    static const char *const choices[] = {"new", "old", "all"};
    static const screenblock_setting setting = {.key = "many", .title = "Which", .first = "new", .choices = choices, .choice_count = 2,
                                                .kind = SCREENBLOCK_CHOICE};
    face_argument argument = {.name = "brand", .choices = offered, .choice_count = 2, .kind = FACE_ARGUMENT_CHOICE};
    screendoc_argument shown = {.name = "brand", .choices = offered, .choice_count = 2, .kind = SCREENDOC_ARGUMENT_CHOICE};
    screenblock_setting more = setting;
    (void)bind_begin(PART_SET);
    CHECK(test, bind_changed(",\"night\":{\"param\":\"night\"}", ""));
    bind_all.look.arguments = &argument;
    bind_all.look.argument_count = 1;
    bind_all.sources[0].look = &bind_all.look;
    bind_all.reads[0].arguments = &shown;
    bind_all.reads[0].argument_count = 1;
    bind_all.part.settings = &setting;
    bind_all.part.setting_count = 1;
    CHECK(test, bind_good());
    more.choice_count = 3;
    bind_all.part.settings = &more;
    CHECK(test, !bind_good());
}

static void t_a_block_has_8_settings_of_different_names_at_most(ctest_t *test) {
    static const char *const keys[] = {"many", "a", "b", "c", "d", "e", "f", "g", "h"};
    static screenblock_setting settings[9];
    for (uint32_t index = 0; index < 9; index++) {
        settings[index] = blocks_kit_part(PART_SET)->settings[0];
        settings[index].key = keys[index];
    }
    (void)bind_begin(PART_SET);
    bind_all.part.settings = settings;
    bind_all.part.setting_count = 7;
    CHECK(test, bind_good());
    settings[6].key = "a";
    CHECK(test, !bind_good());
    settings[6].key = "f";
    bind_all.part.setting_count = 8;
    CHECK(test, !bind_good());
    bind_all.documents.parameter_count = 0;
    CHECK(test, bind_edited(PART_SET, ",\"night\":{\"param\":\"night\"}", ""));
    bind_all.part.settings = settings;
    bind_all.part.setting_count = 8;
    bind_all.documents.parameter_count = 0;
    CHECK(test, bind_good());
    bind_all.part.setting_count = 9;
    CHECK(test, !bind_good());
}

static bool bind_joined_given(face_given given, uint16_t count) {
    static face_given all[2];
    (void)bind_begin(PART_GIVEN);
    all[0] = given;
    bind_all.sources[0].given = all;
    bind_all.sources[0].given_count = count;
    return bind_good();
}

static void t_a_joined_block_names_values_that_are_there(ctest_t *test) {
    CHECK(test, bind_joined_given((face_given){.argument = "brand", .parameter = "many"}, 1));
    CHECK(test, bind_joined_given((face_given){.argument = "night", .parameter = "night"}, 1));
    CHECK(test, !bind_joined_given((face_given){.argument = "brand", .parameter = "night"}, 1));
    CHECK(test, !bind_joined_given((face_given){.argument = "brand", .parameter = "nobody"}, 1));
    CHECK(test, !bind_joined_given((face_given){.argument = "nothing", .parameter = "many"}, 1));
}

static void t_a_joined_block_may_ask_for_a_fixed_value(ctest_t *test) {
    CHECK(test, bind_joined_given((face_given){.argument = "brand", .fixed = "7"}, 1));
    CHECK_EQ_U64(test, bind_bound.sources[0].given[0].bytes, 1);
    CHECK_EQ_U64(test, (unsigned char)bind_bound.sources[0].text[0], '7');
    CHECK(test, bind_bound.sources[0].given[0].parameter == NULL);
    CHECK(test, !bind_joined_given((face_given){.argument = "nothing", .fixed = "7"}, 1));
    CHECK(test, !bind_joined_given((face_given){.argument = "brand", .parameter = "many", .fixed = "7"}, 1));
    CHECK(test, !bind_joined_given((face_given){.argument = "brand", .fixed = ""}, 1));
}

static void t_a_block_without_a_join_takes_no_given_value(ctest_t *test) {
    const face_given alone = {.argument = "brand", .parameter = "many"};
    (void)bind_begin(PART_LOANS);
    bind_all.sources[0].given = &alone;
    bind_all.sources[0].given_count = 1;
    CHECK(test, !bind_good());
}

static void t_a_document_has_32768_bytes_at_most(ctest_t *test) {
    static const char start[] = "{\"surfaceId\"";
    static char spaces[BIND_DOCUMENT + 1];
    core_buf_t out;
    size_t left = BIND_DOCUMENT - core_str_from_cstr(blocks_kit_part(PART_NEXT)->drawn->document).len;
    CHECK(test, left < BIND_DOCUMENT && core_buf_init(&out, spaces, sizeof spaces));
    for (size_t index = 0; index < left; index++) core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, core_str_from_cstr(start));
    CHECK(test, bind_edited(PART_NEXT, start, core_buf_cstr(&out)));
    CHECK_EQ_U64(test, core_str_from_cstr(bind_all.drawn.document).len, 32768);
    core_buf_truncate(&out, left);
    core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, core_str_from_cstr(start));
    CHECK(test, !bind_edited(PART_NEXT, start, core_buf_cstr(&out)));
}

static bool bind_arguments(uint32_t count, uint32_t last) {
    static const char *const names[] = {"a_1", "a_2", "a_3", "a_4", "a_5", "a_6", "a_7", "a_8", "a_9"};
    static face_argument asked[BIND_GIVEN];
    static screendoc_argument shown[BIND_GIVEN];
    static char text[BIND_DOCUMENT];
    core_buf_t out;
    if (!core_buf_init(&out, text, sizeof text)) return false;
    core_buf_put_str(&out, core_str_from_cstr("\"rows\":1,\"args\":{"));
    for (uint32_t index = 0; index < count; index++) {
        asked[index] = (face_argument){.name = names[index], .kind = FACE_ARGUMENT_WORDS, .byte_limit = SCREENDOC_ARGUMENT_BYTES};
        shown[index] = (screendoc_argument){.name = names[index], .kind = SCREENDOC_ARGUMENT_WORDS, .most = SCREENDOC_ARGUMENT_BYTES};
        core_buf_put_str(&out, core_str_from_cstr(index == 0 ? "\"" : ",\""));
        core_buf_put_str(&out, core_str_from_cstr(names[index]));
        core_buf_put_str(&out, core_str_from_cstr("\":\""));
        for (uint32_t place = 0; place < (index + 1 == count ? last : SCREENDOC_ARGUMENT_BYTES); place++) core_buf_put_char(&out, 'w');
        core_buf_put_char(&out, '"');
    }
    core_buf_put_char(&out, '}');
    (void)bind_own_table(PART_NEXT);
    bind_all.look.arguments = asked;
    bind_all.look.argument_count = count & UINT16_MAX;
    bind_all.reads[0].arguments = shown;
    bind_all.reads[0].argument_count = count & UINT16_MAX;
    return bind_changed("\"rows\":1", core_buf_cstr(&out));
}

static void t_a_source_has_8_arguments_and_511_bytes_of_them_at_most(ctest_t *test) {
    CHECK(test, bind_arguments(8, 63) && bind_bound.sources[0].given_count == 8);
    CHECK(test, !bind_arguments(8, 64));
    CHECK(test, !bind_arguments(9, 1));
    CHECK(test, bind_arguments(8, 1));
}

static void bind_group(core_buf_t *out, uint32_t group, uint32_t count) {
    core_buf_put_str(out, core_str_from_cstr("{\"id\":\"g"));
    core_buf_put_u64(out, group);
    core_buf_put_str(out, core_str_from_cstr("\",\"component\":\"Column\",\"children\":["));
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(out, core_str_from_cstr(index == 0 ? "\"x" : ",\"x"));
        core_buf_put_u64(out, group * BIND_PARTS + index);
        core_buf_put_char(out, '"');
    }
    core_buf_put_str(out, core_str_from_cstr("]},"));
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(out, core_str_from_cstr("{\"id\":\"x"));
        core_buf_put_u64(out, group * BIND_PARTS + index);
        core_buf_put_str(out, core_str_from_cstr("\",\"component\":\"Divider\"},"));
    }
}

static const char *bind_many_parts(uint32_t last) {
    static char text[BIND_DOCUMENT];
    core_buf_t out;
    if (!core_buf_init(&out, text, sizeof text)) return "";
    core_buf_put_str(&out, core_str_from_cstr("[{\"id\":\"root\",\"component\":\"Column\",\"children\":["));
    for (uint32_t group = 0; group < BIND_GROUPS; group++) {
        core_buf_put_str(&out, core_str_from_cstr("\"g"));
        core_buf_put_u64(&out, group);
        core_buf_put_str(&out, core_str_from_cstr("\","));
    }
    core_buf_put_str(&out, core_str_from_cstr("\"list\"]},"));
    for (uint32_t group = 0; group < BIND_GROUPS; group++) bind_group(&out, group, group == BIND_GROUPS - 1 ? last : BIND_GROUP);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"list\""));
    return core_buf_cstr(&out);
}

static void t_a_document_has_160_parts_at_most(ctest_t *test) {
    CHECK(test, bind_edited(PART_NEXT, "[{\"id\":\"root\"", bind_many_parts(BIND_LAST)));
    CHECK(test, !bind_edited(PART_NEXT, "[{\"id\":\"root\"", bind_many_parts(BIND_LAST + 1)));
}

CTEST_SUITE("pageblocks_bind", {"a_copy_of_each_part_binds", t_a_copy_of_each_part_binds},
            {"a_source_of_the_document_is_a_source_of_the_block", t_a_source_of_the_document_is_a_source_of_the_block},
            {"arguments_are_known_given_once_and_none_is_missing", t_arguments_are_known_given_once_and_none_is_missing},
            {"a_look_that_is_never_shown_is_no_source", t_a_look_that_is_never_shown_is_no_source},
            {"a_sentence_from_one_row_asks_for_one", t_a_sentence_from_one_row_asks_for_one},
            {"a_button_in_rows_needs_an_id_everybody_may_see", t_a_button_in_rows_needs_an_id_everybody_may_see},
            {"a_column_that_is_a_link_or_has_no_class_is_not_shown_yet", t_a_column_that_is_a_link_or_has_no_class_is_not_shown_yet},
            {"a_source_has_8_arguments_and_511_bytes_of_them_at_most", t_a_source_has_8_arguments_and_511_bytes_of_them_at_most},
            {"a_later_list_has_a_name_of_15_bytes_at_most", t_a_later_list_has_a_name_of_15_bytes_at_most},
            {"a_link_names_the_thing_it_leads_to", t_a_link_names_the_thing_it_leads_to},
            {"a_setting_is_sound_and_fits_the_argument_it_is_for", t_a_setting_is_sound_and_fits_the_argument_it_is_for},
            {"a_choice_of_whole_numbers_is_a_number", t_a_choice_of_whole_numbers_is_a_number},
            {"a_choice_is_one_the_argument_takes", t_a_choice_is_one_the_argument_takes},
            {"a_block_has_8_settings_of_different_names_at_most", t_a_block_has_8_settings_of_different_names_at_most},
            {"a_joined_block_may_ask_for_a_fixed_value", t_a_joined_block_may_ask_for_a_fixed_value},
            {"a_block_without_a_join_takes_no_given_value", t_a_block_without_a_join_takes_no_given_value},
            {"a_joined_block_names_values_that_are_there", t_a_joined_block_names_values_that_are_there},
            {"a_document_has_32768_bytes_at_most", t_a_document_has_32768_bytes_at_most},
            {"a_document_has_160_parts_at_most", t_a_document_has_160_parts_at_most})
