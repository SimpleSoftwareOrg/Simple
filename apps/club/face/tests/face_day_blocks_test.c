#include <stdio.h>
#include <string.h>

#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/invented/invented.h"
#include "ctest/ctest.h"
#include "apps/club/screens/clubd_screens.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screenweight/screenweight.h"

enum { TEST_ARENA_BYTES = 1048576, TEST_WORDS_BYTES = 4096, TEST_COLUMN_BYTES = 1024, TEST_SAID_BYTES = 64 };

static const char *const test_blocks[] = {"tonight", "night_plan", "my_shifts", "coming", "links",
                                          "categories", "products", "product", "till_changes",
                                          "must_read", "articles",
                                          "posts_waiting", "posts_planned", "posts_not_sent", "post",
                                          "night_money", "next_nights", "earlier_nights", "month",
                                          "waits", "next_shift", "post_approval", "keys_fine", "keys_now", "keys_wrong"};
enum { TEST_BLOCKS = sizeof test_blocks / sizeof test_blocks[0] };
static const char test_night[] =
    "{\"night\":{\"none\":[],\"rows\":[{\"troubles\":[{},{},{}],\"lead\":[],\"events\":["
    "{\"tickets\":[{},{},{}],\"mine\":[{},{},{}]},{\"tickets\":[{},{},{}],\"mine\":[{},{},{}]},{\"tickets\":[{},{},{}],\"mine\":[{},{},{}]}"
    "]}]}}";
static const char test_tonight[] =
    "{\"night\":{\"none\":[],\"rows\":[{\"troubles\":[{},{},{}],\"lead\":[{\"cancelled\":[{},{},{}]}],\"events\":["
    "{\"tickets\":[{},{},{}],\"mine\":[{},{},{}]},{\"tickets\":[{},{},{}],\"mine\":[{},{},{}]},{\"tickets\":[{},{},{}],\"mine\":[{},{},{}]}"
    "]}]}}";
static const char *const test_three[TEST_BLOCKS] = {
    test_tonight, test_night,
    "{\"shifts\":{\"none\":[],\"rows\":[{\"lead\":[{\"notes\":[{},{},{}]}],\"head\":[],\"later\":[]},"
    "{\"lead\":[],\"head\":[{}],\"later\":["
    "{\"open\":[{}],\"gone\":[],\"err\":[{}],\"warn\":[{},{},{}]},"
    "{\"open\":[{}],\"gone\":[],\"err\":[{}],\"warn\":[{},{},{}]},"
    "{\"open\":[{}],\"gone\":[],\"err\":[{}],\"warn\":[{},{},{}]}]}]}}",
    "{\"nights\":{\"none\":[],\"rows\":[{},{},{}]}}", "{}",
    "{\"groups\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"group\":{\"none\":[],\"rows\":[{}]},"
    "\"drinks\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"drink\":{\"none\":[],\"rows\":[{}]},\"recipe\":{\"none\":[],\"rows\":[{\"parts\":[{},{},{}],\"plain\":[]}]}}",
    "{\"changes\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"unread\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"articles\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"posts\":{\"none\":[],\"rows\":[{},{},{}]}}", "{\"posts\":{\"none\":[],\"rows\":[{},{},{}]}}", "{\"posts\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"post\":{\"none\":[],\"rows\":[{\"facts\":[{},{},{}],\"pictures\":[{},{},{}],\"times\":[{},{},{}],"
    "\"places\":[{},{},{}],\"notes\":[{},{},{}],\"unread\":[{},{},{}]}]}}",
    "{\"money\":{\"rows\":[{\"total\":[{}],\"parts\":[{},{},{}],\"paid\":[{}],\"tips\":[{},{}],\"notes\":[{},{},{}]}]}}",
    "{\"nights\":{\"none\":[],\"rows\":[{},{},{}]}}", "{\"nights\":{\"none\":[],\"rows\":[{},{},{}]}}",
    "{\"month\":{\"rows\":[{\"entries\":[{},{},{}],\"later\":[{},{},{}]}]}}",
    "{\"waits\":{\"none\":[],\"rows\":[{\"posts\":[{}],\"rows\":[{}]}]}}",
    "{\"shifts\":{\"none\":[],\"rows\":[{\"open\":[{\"open_notes\":[{},{},{}]}],\"gone\":[]}]}}",
    "{\"yes\":{\"none\":[],\"rows\":[{}]}}",
    "{\"keys\":{\"rows\":[{}]}}", "{\"keys\":{\"rows\":[{}]}}", "{\"keys\":{\"rows\":[{}]}}"
};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char test_bytes[TEST_ARENA_BYTES];
static core_arena_t test_arena;
static screendoc test_doc;
static char test_reasons[SCREENDOC_REASONS_BYTES];
static char test_words[TEST_WORDS_BYTES];
static char test_columns[TEST_COLUMN_BYTES];
static bool test_narrow;

static const screendoc *test_checked(const char *block) {
    const screenfile_block *found = face_day_kit_read(block, test_narrow ? SCREENFILE_NARROW : SCREENFILE_WIDE);
    core_buf_t reasons;
    if (found == NULL || !core_arena_init(&test_arena, test_bytes, sizeof test_bytes)) return NULL;
    memset(test_reasons, 0, sizeof test_reasons);
    if (!core_buf_init(&reasons, test_reasons, sizeof test_reasons - 1)) return NULL;
    screendoc_input input = {.text = core_str_from_cstr(found->drawn.document), .screen = core_str_from_cstr(block),
                             .rules = &club_documents, .arena = &test_arena};
    return screendoc_check(&test_doc, &input, &reasons) ? &test_doc : NULL;
}

static const char *test_shown(const char *block, uint32_t place) {
    const screendoc *doc = test_checked(block);
    size_t used = 0;
    memset(test_columns, 0, sizeof test_columns);
    if (doc == NULL || place >= doc->source_count) return test_reasons;
    const rows_table *table = doc->sources[place].read->table;
    for (uint32_t index = 0; index < table->column_count && used < sizeof test_columns; index++) {
        if (!screendoc_shows_column(&doc->sources[place], index)) continue;
        used += (size_t)snprintf(test_columns + used, sizeof test_columns - used, "%s ", table->columns[index].name);
    }
    return test_columns;
}

static void test_every_document(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_BLOCKS; index++) {
        const screendoc *doc = test_checked(test_blocks[index]);
        CHECK_EQ_STR(test, test_reasons, "");
        CHECK(test, doc != NULL && doc->part_count <= PAGEBLOCKS_DOCUMENT_PARTS);
    }
}

static void t_every_document_is_accepted_and_small(ctest_t *test) {
    (void)face_day_kit_begin("links");
    for (uint32_t index = 0; index < club_documents.read_count; index++) {
        const screendoc_rules one = {.reads = &club_documents.reads[index], .read_count = 1};
        if (!screendoc_rules_sound(&one)) CHECK_EQ_STR(test, club_documents.reads[index].name, "sound");
    }
    CHECK(test, screendoc_rules_sound(&club_documents));
    test_every_document(test);
    test_narrow = true;
    test_every_document(test);
    test_narrow = false;
}

typedef struct test_weight {
    uint64_t parts;
    uint64_t kept;
    uint64_t drawn;
} test_weight;

static void test_weigh(ctest_t *test, uint32_t block, test_weight *page) {
    screenweight weight = {0};
    const json_value_t *data = NULL;
    const screendoc *doc = test_checked(test_blocks[block]);
    CHECK(test, doc != NULL && json_parse(&test_arena, core_str_from_cstr(test_three[block]), NULL, &data, NULL) == JSON_OK);
    const screendoc_feed feed = {.data = data, .rows = {3, 3, 3}};
    for (uint32_t part = 0; doc != NULL && part < doc->part_count; part++) CHECK(test, screenweight_add(&weight, doc->parts[part].value));
    page->parts += test_doc.part_count;
    page->kept += weight.kept;
    page->drawn += screendoc_drawn(&test_doc, &feed);
}

static uint32_t test_weigh_page(ctest_t *test, core_str_t text) {
    test_weight page = {.parts = 20, .kept = 6000, .drawn = 30};
    char wanted[TEST_SAID_BYTES];
    uint32_t found = 0;
    for (uint32_t index = 0; index < TEST_BLOCKS; index++) {
        (void)snprintf(wanted, sizeof wanted, "\"block\":\"%s\"", test_blocks[index]);
        if (core_str_find(text, core_str_from_cstr(wanted)) == CORE_NPOS) continue;
        test_weigh(test, index, &page);
        found++;
    }
    CHECK(test, page.parts <= 480 && page.kept <= SCREENFRAME_ROOM_KEPT && page.drawn <= 380);
    return found;
}

static void t_the_blocks_of_every_page_fit_it_together(ctest_t *test) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t found = 0;
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) {
        found += test_weigh_page(test, text);
        test_narrow = true;
        (void)test_weigh_page(test, text);
        test_narrow = false;
    }
    CHECK(test, found >= 20);
}

static const char *const test_quiet[] = {"tonight", "night_plan", "my_shifts", "coming", "links", "categories",
                                         "products", "product", "till_changes", "articles", "article", "must_read",
                                         "posts_waiting", "posts_planned", "posts_not_sent", "post",
                                         "night_money", "next_nights", "earlier_nights", "month",
                                          "waits", "next_shift", "post_approval"};

static bool test_is(const json_value_t *part, const char *key, const char *word) {
    core_str_t found = {0};
    return json_get_str(json_obj_get(part, core_str_from_cstr(key)), &found) && core_str_eq(found, core_str_from_cstr(word));
}

static bool test_part_quiet(const json_value_t *part) {
    if (test_is(part, "component", "Divider")) return false;
    if (test_is(part, "component", "Button")) {
        if (test_is(part, "id", "mine_button")) return json_obj_get(part, core_str_from_cstr("variant")) == NULL;
        return test_is(part, "variant", test_is(part, "id", "warn_button") ? "primary" : "borderless");
    }
    if (test_is(part, "name", "arrowForward")) return test_is(part, "juiTone", "quiet");
    if (test_is(part, "name", "warning")) return test_is(part, "juiTone", "warning") || test_is(part, "juiTone", "error");
    return !test_is(part, "variant", "caption") || test_is(part, "id", "foot");
}

static void test_quiet_rows(ctest_t *test) {
    for (size_t index = 0; index < sizeof test_quiet / sizeof *test_quiet; index++) {
        const screendoc *doc = test_checked(test_quiet[index]);
        CHECK(test, doc != NULL && doc->part_count > 0);
        for (uint32_t part = 0; doc != NULL && part < doc->part_count; part++) CHECK(test, test_part_quiet(doc->parts[part].value));
    }
}

static void t_rows_are_quiet_and_only_what_needs_somebody_has_a_colour(ctest_t *test) {
    (void)face_day_kit_begin("links");
    test_quiet_rows(test);
    test_narrow = true;
    test_quiet_rows(test);
    test_narrow = false;
}

static const json_value_t *test_part(const screendoc *doc, const char *name) {
    for (uint32_t part = 0; doc != NULL && part < doc->part_count; part++) {
        if (test_is(doc->parts[part].value, "id", name)) return doc->parts[part].value;
    }
    return NULL;
}

static void t_a_narrow_row_has_its_name_above_and_a_dot_nobody_reads_aloud(ctest_t *test) {
    static const char *const rows[][4] = {{"coming", "night_line", "night_title", "night_dot"}, {"posts_waiting", "post_line", "post_title", "post_dot"},
                                          {"posts_planned", "post_line", "post_title", "post_dot"}, {"posts_not_sent", "post_line", "post_title", "post_dot"}};
    test_narrow = true;
    for (size_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        bool hidden = false;
        core_str_t first = {0};
        const screendoc *doc = test_checked(rows[index][0]);
        const json_value_t *line = test_part(doc, rows[index][1]);
        const json_value_t *spoken = json_obj_get(test_part(doc, rows[index][3]), core_str_from_cstr("@accessibility"));
        CHECK(test, test_is(line, "component", "Column"));
        CHECK(test, json_get_str(json_at(json_obj_get(line, core_str_from_cstr("children")), 0), &first));
        CHECK(test, core_str_eq(first, core_str_from_cstr(rows[index][2])));
        CHECK(test, json_get_bool(json_obj_get(spoken, core_str_from_cstr("hidden")), &hidden) && hidden);
    }
    test_narrow = false;
}

static void t_my_shifts_shows_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("my_shifts", 0),
                 "state overlap event_title position_name position_number night_day start_at end_at near from_before overlap_title "
                 "overlap_start_at overlap_end_at leads to_night ");
}

static void t_a_night_shows_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("tonight", 0),
                 "night_day events_count left_out_count next_title next_day next_other_year next_in_days_count why title what "
                 "title night_day other_year start_at end_at to_night from_before begun wait_hours_count wait_minutes_count "
                 "wait_days_count more_count over_count cancelled_title my_state my_position my_position_number my_start_at "
                 "my_end_at my_event_title title title what start_at end_at state leads line_up line_up_more_count about dress "
                 "name number_count price_cents for_two position_name position_number start_at end_at state leads overlap "
                 "overlap_title overlap_start_at overlap_end_at ");
    CHECK_EQ_STR(test, test_shown("night_plan", 0),
                 "night_day events_count left_out_count next_title next_day next_other_year next_in_days_count why title title "
                 "what night_day other_year start_at end_at state first line_up line_up_more_count about dress name number_count "
                 "price_cents for_two position_name position_number start_at end_at state overlap overlap_title overlap_start_at "
                 "overlap_end_at ");
}

static void t_waits_and_next_shift_show_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("waits", 0), "posts_count articles_count articles_more to_posts to_articles ");
    CHECK_EQ_STR(test, test_shown("next_shift", 0),
                 "state overlap event_title position_name position_number night_day start_at end_at near from_before overlap_title "
                 "overlap_start_at overlap_end_at to_night ");
}

static void t_coming_shows_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("coming", 0), "title_short night_day start_at near from_before week week_first state to_night ");
    CHECK_EQ_STR(test, test_shown("next_nights", 0), "title_short night_day start_at near from_before week state to_night ");
    CHECK_EQ_STR(test, test_shown("earlier_nights", 0), "title_short night_day other_year start_at to_night ");
    CHECK_EQ_STR(test, test_shown("month", 0),
                 "coming coming_cut due today_day chosen_day past title day at state due to title day at state due to ");
}

static void t_the_blocks_of_the_bar_show_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("categories", 0), "to_group name on_sale_count waits ");
    CHECK_EQ_STR(test, test_shown("products", 0), "waits ");
    CHECK_EQ_STR(test, test_shown("products", 1), "to_product name price_cents sale waits ");
    CHECK_EQ_STR(test, test_shown("product", 0), "price_cents sale waits ");
    CHECK_EQ_STR(test, test_shown("product", 1),
                 "stock recipe size_milli unit used_by_count more_users_count to_product role name amount_milli unit role name article_code "
                 "product_number amount_milli unit ");
    CHECK_EQ_STR(test, test_shown("till_changes", 0), "to_group name kind state till_words new_name old_name in_till ");
}

static void t_the_blocks_of_the_posts_show_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("posts_waiting", 0),
                 "to_post name_short event night_day other_year channel many_channels state said unsaid way_out pause_ends_at what ");
    CHECK_EQ_STR(test, test_shown("posts_planned", 0),
                 "to_post name_short event night_day other_year channel many_channels state leaves_at leaves_other_year way_out "
                 "pause_ends_at what ");
    CHECK_EQ_STR(test, test_shown("posts_not_sent", 0),
                 "to_post name_short event night_day other_year channel many_channels said unsaid what ");
    CHECK_EQ_STR(test, test_shown("post", 0),
                 "event channel state leaves_at leaves_other_year test said unsaid way_out pause_ends_at what service service_in_name "
                 "says says_unsaid left_there leaves leaves_said step step_said lacks call_by call_name call_day call_channel starts_at "
                 "starts_other_year ends_at ends_other_year event_at button text name price_cents for_two name channel state since_at "
                 "other_year says unsaid what text unsaid text more_count what ");
    CHECK_EQ_STR(test, test_shown("post_approval", 0),
                 "yes person person_gone yes_at other_year why ");
}

static uint64_t test_kept_of(const char *block) {
    screenweight weight = {0};
    const screendoc *doc = test_checked(block);
    if (doc == NULL) return UINT64_MAX;
    for (uint32_t part = 0; part < doc->part_count; part++) {
        if (!screenweight_add(&weight, doc->parts[part].value)) return UINT64_MAX;
    }
    return weight.kept;
}

static void t_ten_posts_of_each_list_fit_the_page_weight(ctest_t *test) {
    static const char *const lists[3] = {"posts_not_sent", "posts_waiting", "posts_planned"};
    static const char ten[] =
        "{\"posts\":{\"none\":[],\"rows\":["
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]},"
        "{\"looks\":[{}]}]}}";
    uint64_t total_kept = 0;
    for (uint32_t index = 0; index < 3; index++) {
        const json_value_t *data = NULL;
        const screendoc *doc = test_checked(lists[index]);
        CHECK(test, doc != NULL && json_parse(&test_arena, core_str_from_cstr(ten), NULL, &data, NULL) == JSON_OK);
        const screendoc_feed feed = {.data = data, .rows = {10, 10, 10}};
        CHECK(test, screendoc_drawn(&test_doc, &feed) <= SCREENDOC_DRAWN_MAX);
        total_kept += test_kept_of(lists[index]);
    }
    CHECK(test, total_kept <= SCREENFRAME_ROOM_KEPT);
}

static core_str_t test_text(invented_words words, uint32_t number, uint32_t most) {
    core_buf_t room;
    memset(test_words, 0, sizeof test_words);
    if (!core_buf_init(&room, test_words, sizeof test_words - 1)) return (core_str_t){0};
    return words == INVENTED_HOSTILE ? invented_hostile(number, most, &room) : invented_sentence(words, most, &room);
}

static void t_long_and_hostile_words_stay_words(ctest_t *test) {
    for (uint32_t number = 0; number <= INVENTED_HOSTILES; number++) {
        invented_words words = number == 0 ? INVENTED_LONG : INVENTED_HOSTILE;
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = face_day_kit_widths[number % DAY_KIT_WIDTHS];
        face_day_stage_call(STAGE_TOMORROW, test_text(words, number, VENUE_CALENDAR_TEXT));
        face_day_stage_position(STAGE_BAR, test_text(words, number, SHIFTS_NAME_BYTES));
        CHECK(test, face_day_kit_run(kit) && face_day_kit_bound(kit));
        CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-16T20:00\""));
        CHECK_EQ_U64(test, face_day_kit_count("\"componentId\":\"b1__first\""), 1);
        CHECK(test, !face_day_kit_says("could not be read"));
    }
}

static void t_hostile_names_of_events_stay_words(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan", "coming"};
    static const char *const lists[] = {"\"componentId\":\"b1__event\"", "\"componentId\":\"b1__event\"", "\"componentId\":\"b1__night\""};
    for (uint32_t index = 0; index < 3 * (INVENTED_HOSTILES + 1); index++) {
        uint32_t number = index / 3;
        invented_words words = number == 0 ? INVENTED_LONG : INVENTED_HOSTILE;
        face_day_kit *kit = face_day_kit_begin(blocks[index % 3]);
        kit->ask.wide = face_day_kit_widths[number % DAY_KIT_WIDTHS];
        face_day_stage_call(index % 3 == 2 ? STAGE_IN_A_WEEK : STAGE_TODAY, test_text(words, number, VENUE_CALENDAR_TEXT));
        face_day_stage_position(STAGE_BAR, test_text(words, number, SHIFTS_NAME_BYTES));
        CHECK(test, face_day_kit_run(kit) && face_day_kit_bound(kit));
        CHECK(test, face_day_kit_says("T22:00\"") && !face_day_kit_says("\"why\":\""));
        CHECK_EQ_U64(test, face_day_kit_count(lists[index % 3]), 1);
    }
}

static const face_look *const page_looks[] = {&club_look_calendar_upcoming,   &club_look_calendar_night,
                                              &club_look_calendar_line_up_due, &club_look_shifts_mine,
                                              &club_look_pos_list_categories, &club_look_pos_list_products, &club_look_pos_product,
                                              &club_look_pos_check_changes,   &club_look_recipes_get,
                                              &club_look_knowhow_list,        &club_look_knowhow_get,
                                              &club_look_posting_waiting_posts, &club_look_posting_planned_posts,
                                              &club_look_posting_not_sent_posts, &club_look_posting_one_post,
                                              &club_look_posting_one_yes, &club_look_money_night};

static const face_argument *look_takes(const face_look *look, const char *name) {
    for (uint32_t index = 0; index < look->argument_count; index++) {
        if (strcmp(look->arguments[index].name, name) == 0) return &look->arguments[index];
    }
    return NULL;
}

static const face_argument *look_argument(const char *read, const char *name) {
    for (uint32_t index = 0; index < sizeof page_looks / sizeof page_looks[0]; index++) {
        if (strcmp(page_looks[index]->read, read) == 0) return look_takes(page_looks[index], name);
    }
    return NULL;
}

static void t_a_page_may_ask_what_the_look_takes(ctest_t *test) {
    uint32_t compared = 0;
    for (uint32_t index = 0; index < club_documents.read_count; index++) {
        const screendoc_read *read = &club_documents.reads[index];
        for (uint32_t place = 0; place < read->argument_count; place++) {
            const screendoc_argument *asked = &read->arguments[place];
            const face_argument *taken = look_argument(read->name, asked->name);
            if (taken == NULL) continue;
            compared++;
            CHECK_EQ_U64(test, asked->kind, taken->kind);
            CHECK_EQ_I64(test, asked->most, taken->kind == FACE_ARGUMENT_PICK ? taken->byte_limit : taken->most);
        }
    }
    CHECK_EQ_U64(test, compared, 19);
}

typedef struct fday_row_ids {
    const char *block;
    const char *button;
    const char *row;
    const char *line;
    const char *icon;
} fday_row_ids;

static const fday_row_ids fday_night_rows[] = {
    {"coming", "night_open", "night_row", "night_line", "night_go"},
    {"next_nights", "night", "night_row", "night_line", "night_go"},
    {"earlier_nights", "past", "past_row", "past_line", "past_go"},
};

static bool fday_child_is(const json_value_t *parent, size_t place, const char *wanted) {
    core_str_t found = {0};
    if (!json_get_str(json_at(json_obj_get(parent, core_str_from_cstr("children")), place), &found)) return false;
    return core_str_eq(found, core_str_from_cstr(wanted));
}

static bool fday_weight_is_one(const json_value_t *part) {
    int64_t value = 0;
    return json_get_i64(json_obj_get(part, core_str_from_cstr("weight")), &value) && value == 1;
}

static void fday_check_icon_silent(ctest_t *test, const json_value_t *icon) {
    CHECK(test, test_is(icon, "component", "Icon"));
    CHECK(test, test_is(icon, "name", "arrowForward") && test_is(icon, "juiTone", "quiet"));
    CHECK(test, json_obj_get(icon, core_str_from_cstr("label")) == NULL);
    CHECK(test, json_obj_get(icon, core_str_from_cstr("description")) == NULL);
    CHECK(test, json_obj_get(icon, core_str_from_cstr("text")) == NULL);
    CHECK(test, json_obj_get(icon, core_str_from_cstr("@accessibility")) == NULL);
}

static void fday_check_row_name(ctest_t *test, const fday_row_ids *ids, bool narrow) {
    test_narrow = narrow;
    const screendoc *doc = test_checked(ids->block);
    const json_value_t *button = test_part(doc, ids->button);
    const json_value_t *row = test_part(doc, ids->row);
    const json_value_t *line = test_part(doc, ids->line);
    const json_value_t *icon = test_part(doc, ids->icon);
    CHECK(test, button != NULL && json_obj_get(button, core_str_from_cstr("@accessibility")) == NULL);
    CHECK(test, test_is(button, "child", ids->row) && test_is(row, "component", "Row") && test_is(row, "align", "center"));
    CHECK_EQ_U64(test, json_len(json_obj_get(row, core_str_from_cstr("children"))), 2);
    CHECK(test, fday_child_is(row, 0, ids->line) && fday_child_is(row, 1, ids->icon));
    CHECK(test, fday_weight_is_one(line));
    fday_check_icon_silent(test, icon);
    test_narrow = false;
}

static void t_the_name_of_a_row_is_as_before(ctest_t *test) {
    for (size_t index = 0; index < sizeof fday_night_rows / sizeof fday_night_rows[0]; index++) {
        fday_check_row_name(test, &fday_night_rows[index], false);
        fday_check_row_name(test, &fday_night_rows[index], true);
    }
    const screendoc *shifts = test_checked("my_shifts");
    const json_value_t *gone = test_part(shifts, "gone");
    CHECK(test, gone != NULL && test_is(gone, "component", "Column"));
    CHECK(test, fday_child_is(gone, 0, "gone_day") && fday_child_is(gone, 1, "gone_when") && fday_child_is(gone, 2, "gone_note"));
    CHECK(test, test_is(test_part(shifts, "gone_day"), "component", "Text") && test_is(test_part(shifts, "gone_when"), "component", "Text"));
    CHECK_EQ_U64(test, json_len(json_obj_get(gone, core_str_from_cstr("children"))), 3);
}

static char fday_long_name[200];
static char fday_long_payload[320];

static size_t fday_fill_long_name(char out[200]) {
    size_t pos = 0;
    for (size_t pair = 0; pair < 99; pair++) {
        out[pos] = (char)0xD0;
        out[pos + 1] = (char)0xB0;
        pos += 2;
    }
    out[pos] = 'b';
    out[pos + 1] = '\0';
    return pos + 1;
}

static void fday_check_long_name(ctest_t *test, const fday_row_ids *ids, bool narrow) {
    const json_value_t *data = NULL;
    CHECK_EQ_U64(test, fday_fill_long_name(fday_long_name), 199);
    (void)snprintf(fday_long_payload, sizeof fday_long_payload,
                   "{\"nights\":{\"none\":[],\"rows\":[{\"night_day\":\"2027-01-16\",\"title_short\":\"%s\",\"start_at\":\"2027-01-16T22:00\"}]}}",
                   fday_long_name);
    test_narrow = narrow;
    const screendoc *doc = test_checked(ids->block);
    CHECK(test, doc != NULL && json_parse(&test_arena, core_str_from_cstr(fday_long_payload), NULL, &data, NULL) == JSON_OK);
    const screendoc_feed feed = {.data = data, .rows = {1, 0, 0}};
    CHECK(test, screendoc_drawn(&test_doc, &feed) <= SCREENDOC_DRAWN_MAX);
    const json_value_t *row = test_part(doc, ids->row);
    CHECK(test, fday_child_is(row, 0, ids->line) && fday_child_is(row, 1, ids->icon));
    CHECK(test, fday_weight_is_one(test_part(doc, ids->line)));
    fday_check_icon_silent(test, test_part(doc, ids->icon));
    test_narrow = false;
}

static void t_a_long_name_does_not_push_the_arrow_away(ctest_t *test) {
    for (size_t index = 0; index < sizeof fday_night_rows / sizeof fday_night_rows[0]; index++) {
        fday_check_long_name(test, &fday_night_rows[index], false);
        fday_check_long_name(test, &fday_night_rows[index], true);
    }
}

CTEST_SUITE("face_day_blocks",
            {"a_page_may_ask_what_the_look_takes", t_a_page_may_ask_what_the_look_takes},
            {"every_document_is_accepted_and_small", t_every_document_is_accepted_and_small},
            {"rows_are_quiet_and_only_what_needs_somebody_has_a_colour", t_rows_are_quiet_and_only_what_needs_somebody_has_a_colour},
            {"a_narrow_row_has_its_name_above_and_a_dot_nobody_reads_aloud", t_a_narrow_row_has_its_name_above_and_a_dot_nobody_reads_aloud},
            {"the_name_of_a_row_is_as_before", t_the_name_of_a_row_is_as_before},
            {"a_long_name_does_not_push_the_arrow_away", t_a_long_name_does_not_push_the_arrow_away},
            {"the_blocks_of_every_page_fit_it_together", t_the_blocks_of_every_page_fit_it_together},
            {"my_shifts_shows_these_columns_and_no_other", t_my_shifts_shows_these_columns_and_no_other},
            {"a_night_shows_these_columns_and_no_other", t_a_night_shows_these_columns_and_no_other},
            {"waits_and_next_shift_show_these_columns_and_no_other", t_waits_and_next_shift_show_these_columns_and_no_other},
            {"coming_shows_these_columns_and_no_other", t_coming_shows_these_columns_and_no_other},
            {"the_blocks_of_the_bar_show_these_columns_and_no_other", t_the_blocks_of_the_bar_show_these_columns_and_no_other},
            {"the_blocks_of_the_posts_show_these_columns_and_no_other", t_the_blocks_of_the_posts_show_these_columns_and_no_other},
            {"ten_posts_of_each_list_fit_the_page_weight", t_ten_posts_of_each_list_fit_the_page_weight},
            {"long_and_hostile_words_stay_words", t_long_and_hostile_words_stay_words},
            {"hostile_names_of_events_stay_words", t_hostile_names_of_events_stay_words})
