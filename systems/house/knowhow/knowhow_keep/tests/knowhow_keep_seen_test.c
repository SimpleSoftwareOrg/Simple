#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_world.h"

static knowhow_world link_world;
static unsigned char link_buf[ROWS_TAIL_MAX];

static bool knowhow_seen_test_says(uint32_t bytes, const char *words) {
    return strstr(knowhow_world_row(&knowhow_keep_article_table, link_buf, bytes), words) != NULL;
}

static void knowhow_seen_test_seed_must_read(void) {
    knowhow_keep_article *unread = NULL;
    knowhow_keep_article *read_new = NULL;
    knowhow_keep_article *read_old = NULL;
    knowhow_world_text_spec specs[4] = {
        {"Unread", "Body.", "", "", 11, 1},
        {"Read new", "Body.", "", "", 12, 1},
        {"Read old", "Body.", "", "", 13, 2},
        {"Not asked", "Body.", "", "", 14, 1},
    };
    knowhow_world_reset(&link_world);
    unread = knowhow_world_add_article(&link_world, 11, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 10);
    read_new = knowhow_world_add_article(&link_world, 12, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 20);
    read_old = knowhow_world_add_article(&link_world, 13, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 30);
    (void)knowhow_world_add_article(&link_world, 14, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 40);
    unread->marks.everyone = 1;
    read_new->marks.everyone = 1;
    read_old->marks.everyone = 1;
    read_old->latest = 2;
    read_old->versions[0].number = 2;
    for (uint32_t index = 0; index < 4u; index++) knowhow_world_set_text(&link_world, &specs[index]);
    knowhow_world_add_receipt(&link_world, 12, 1, KNOWHOW_WORLD_STAFF);
    knowhow_world_add_receipt(&link_world, 13, 1, KNOWHOW_WORLD_STAFF);
}

static void knowhow_seen_test_must_read(ctest_t *test) {
    knowhow_keep_read read;
    uint32_t bytes = 0;
    rows_data data;
    rows_place place = {0};
    knowhow_seen_test_seed_must_read();
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 0, 10);
    read.to_read = KNOWHOW_KEEP_WANT_TO_READ;
    CHECK(test, knowhow_keep_list_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, link_buf, bytes, &data));
    CHECK(test, rows_data_next(&data, &place) && knowhow_world_cell_is(&data, place, "id", "11"));
    CHECK(test, rows_data_next(&data, &place) && knowhow_world_cell_is(&data, place, "id", "13"));
    CHECK(test, !rows_data_next(&data, &place));
}

static void knowhow_seen_test_check_list_fails(ctest_t *test, const knowhow_keep_read *bad) {
    uint32_t bytes = 99;
    bool ok_result = knowhow_keep_list_collect(bad, link_buf, sizeof link_buf, &bytes);
    CHECK(test, !ok_result);
    CHECK_EQ_U64(test, bytes, 0);
}

static void knowhow_seen_test_check_null_fields(ctest_t *test, const knowhow_keep_read *read) {
    knowhow_keep_read bad = *read;
    bad.roles = NULL;
    knowhow_seen_test_check_list_fails(test, &bad);
    bad = *read;
    bad.book = NULL;
    knowhow_seen_test_check_list_fails(test, &bad);
    bad = *read;
    bad.text = NULL;
    knowhow_seen_test_check_list_fails(test, &bad);
    bad = *read;
    bad.receipts = NULL;
    knowhow_seen_test_check_list_fails(test, &bad);
    bad = *read;
    bad.scratch = NULL;
    knowhow_seen_test_check_list_fails(test, &bad);
    bad = *read;
    bad.rows = 0;
    knowhow_seen_test_check_list_fails(test, &bad);
    bad.rows = 41;
    knowhow_seen_test_check_list_fails(test, &bad);
}

static void knowhow_seen_test_check_null_calls(ctest_t *test, const knowhow_keep_read *read) {
    uint32_t bytes = 99;
    uint32_t before = 99;
    CHECK(test, !knowhow_keep_list_collect(NULL, link_buf, sizeof link_buf, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    bytes = 99;
    CHECK(test, !knowhow_keep_article_collect(NULL, link_buf, sizeof link_buf, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !knowhow_keep_list_before(NULL, core_str_from_cstr("1"), &before));
    CHECK_EQ_U64(test, before, 0);
    CHECK(test, !knowhow_keep_list_before(read, core_str_from_cstr("1"), NULL));
    bytes = 99;
    CHECK(test, !knowhow_keep_article_collect(read, NULL, sizeof link_buf, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !knowhow_keep_article_collect(read, link_buf, sizeof link_buf, NULL));
}

static void knowhow_seen_test_capacity_and_refusals(ctest_t *test) {
    knowhow_world_text_spec spec = {"One", "Body.", "", "", 1, 1};
    knowhow_keep_read read;
    uint32_t exact = 0;
    uint32_t bytes = 99;
    knowhow_world_reset(&link_world);
    (void)knowhow_world_add_article(&link_world, 1, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    knowhow_world_set_text(&link_world, &spec);
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 1, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &exact));
    CHECK(test, exact > 1u);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, exact, &bytes));
    CHECK_EQ_U64(test, bytes, exact);
    CHECK(test, !knowhow_keep_article_collect(&read, link_buf, exact - 1u, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    knowhow_seen_test_check_null_calls(test, &read);
    knowhow_seen_test_check_null_fields(test, &read);
}

static void knowhow_seen_test_seed_targets(void) {
    knowhow_keep_article *main_art = NULL;
    knowhow_keep_article *archived = NULL;
    knowhow_world_text_spec main_spec = {"Main", "Body.", "", "", 10, 1};
    knowhow_world_text_spec arch_spec = {"Old", "Old body.", "", "", 11, 1};
    knowhow_world_text_spec sec_spec = {"ZQ-ONLY-OWNER", "Secret.", "", "", 12, 1};
    knowhow_world_reset(&link_world);
    main_art = knowhow_world_add_article(&link_world, 10, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    archived = knowhow_world_add_article(&link_world, 11, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 10);
    archived->marks.archived = 1;
    (void)knowhow_world_add_article(&link_world, 12, KNOWHOW_ACCESS_OWNERS, knowhow_world_time_us - 20);
    (void)knowhow_world_add_article(&link_world, 13, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us - 30);
    knowhow_world_set_text(&link_world, &main_spec);
    knowhow_world_set_text(&link_world, &arch_spec);
    knowhow_world_set_text(&link_world, &sec_spec);
    main_art->marks.links[0] = 999;
    main_art->marks.links[1] = 11;
    main_art->marks.links[2] = 12;
    main_art->marks.link_count = 3;
}

static void knowhow_seen_test_check_missing_text(ctest_t *test) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 13, 10);
    uint32_t bytes = 0;
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"title\":null") && knowhow_seen_test_says(bytes, "\"say_title\":null"));
    CHECK(test, knowhow_seen_test_says(bytes, "\"article_number\":13") && knowhow_seen_test_says(bytes, "\"text\":[]"));
}

static void knowhow_seen_test_check_missing_in_list(ctest_t *test) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 13, 10);
    uint32_t bytes = 0;
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_keep_list_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, link_buf, bytes, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_world_cell_is(&data, place, "id", "10"));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_world_cell_is(&data, place, "id", "13") && !knowhow_world_cell_is(&data, place, "title", "Main"));
}

static void knowhow_seen_test_an_archived_article_says_so(ctest_t *test) {
    uint32_t bytes = 0;
    knowhow_seen_test_seed_targets();
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 11, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"archived\":true,\"asked\":false") && knowhow_seen_test_says(bytes, "{\"words\":\"Old body.\"}"));
    knowhow_keep_article *archived = &link_world.book.articles[1];
    CHECK_EQ_U64(test, archived->article, 11);
    archived->marks.everyone = 1;
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"asked\":true") && knowhow_seen_test_says(bytes, "\"confirm\":\"none\""));
}

static void knowhow_seen_test_targets_and_missing_text(ctest_t *test) {
    knowhow_keep_read read;
    uint32_t bytes = 0;
    rows_data data;
    knowhow_seen_test_seed_targets();
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 10, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_article_table, link_buf, bytes, &data) && knowhow_seen_test_says(bytes, "\"links\":[]"));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "ZQ-ONLY-OWNER"));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "999"));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "Old"));
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_OWNER, 10, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"links\":[{\"id\":\"12\",\"to_article\":\"article:12\",\"title\":\"ZQ-ONLY-OWNER\"}]"));
    knowhow_seen_test_check_missing_text(test);
    knowhow_seen_test_check_missing_in_list(test);
}

static void knowhow_seen_test_check_text(ctest_t *test, const char *text, const uint32_t numbers[3]) {
    knowhow_keep_read read = {.article = 99, .line = 99, .begun = 99};
    CHECK_EQ_U64(test, knowhow_keep_from_text(core_str_from_cstr(text), &read), numbers[0] != 0u);
    CHECK_EQ_U64(test, read.article, numbers[0]);
    CHECK_EQ_U64(test, read.line, numbers[1]);
    CHECK_EQ_U64(test, read.begun, numbers[2]);
}

static void knowhow_seen_test_from_text(ctest_t *test) {
    static const char *const bad[] = {
        "", "0", "105.", ".17", "105.0", "105..2", "+105", "-105", " 105", "105 ", "105. 1", "0105", "105.01", "abc", "105a",
        "4294967296", "105.4294967296", "105.17.", "105.17.0", "105.17.02", "105..17.2", "105.17.2.3", "105.17.2.", "105.17.4294967296",
    };
    static const uint32_t none[3] = {0};
    knowhow_seen_test_check_text(test, "105", (const uint32_t[3]){105, 0, 0});
    knowhow_seen_test_check_text(test, "105.17", (const uint32_t[3]){105, 17, 0});
    knowhow_seen_test_check_text(test, "105.17.2", (const uint32_t[3]){105, 17, 2});
    knowhow_seen_test_check_text(test, "4294967295.4294967295.4294967295", (const uint32_t[3]){UINT32_MAX, UINT32_MAX, UINT32_MAX});
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) knowhow_seen_test_check_text(test, bad[index], none);
    CHECK(test, !knowhow_keep_from_text(core_str_from_cstr("105"), NULL));
}

static void knowhow_seen_test_piece_past_end_and_before(ctest_t *test) {
    knowhow_world_text_spec spec = {"Short", "One line.", "", "", 55, 1};
    knowhow_keep_read read;
    uint32_t bytes = 0;
    uint32_t before = 0;
    knowhow_world_reset(&link_world);
    (void)knowhow_world_add_article(&link_world, 55, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    knowhow_world_set_text(&link_world, &spec);
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 55, 10);
    read.line = 99;
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"to_next\":null") && knowhow_seen_test_says(bytes, "\"to_start\":null"));
    CHECK(test, !knowhow_keep_list_before(&read, core_str_from_cstr("55"), &before) && before == 0u);
    CHECK(test, !knowhow_keep_list_before(&read, core_str_from_cstr("999"), &before) && before == 0u);
}

static bool knowhow_seen_test_article_says(uint32_t person, uint32_t article, const char *words) {
    knowhow_keep_read read = knowhow_world_read(&link_world, person, article, 10);
    uint32_t bytes = 0;
    return knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes) && knowhow_seen_test_says(bytes, words);
}

static bool knowhow_seen_test_whom_is(const char *words) {
    return knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 10, words);
}

static void knowhow_seen_test_who_must_read_is_told(ctest_t *test) {
    knowhow_seen_test_seed_targets();
    knowhow_keep_article *article = &link_world.book.articles[0];
    CHECK_EQ_U64(test, article->article, 10);
    CHECK(test, knowhow_seen_test_whom_is("\"for_everyone\":false,\"for_you\":false,\"for_bar\":false,\"for_door\":false,\"for_positions\":false"));
    article->marks.roles = KNOWHOW_ROLE_BAR;
    CHECK(test, knowhow_seen_test_whom_is("\"for_you\":false,\"for_bar\":true,\"for_door\":false"));
    article->marks.everyone = 1;
    article->marks.positions = 1;
    article->marks.roles = KNOWHOW_ROLE_DOOR;
    CHECK(test, knowhow_seen_test_whom_is("\"for_everyone\":true,\"for_you\":false,\"for_bar\":false,\"for_door\":true,\"for_positions\":true"));
    article->marks.everyone = 0;
    article->marks.roles = 0;
    article->marks.reader_count = 1;
    article->marks.readers[0] = KNOWHOW_WORLD_OWNER;
    CHECK(test, knowhow_seen_test_whom_is("\"for_everyone\":false,\"for_you\":false"));
    article->marks.readers[0] = KNOWHOW_WORLD_STAFF;
    CHECK(test, knowhow_seen_test_whom_is("\"for_you\":true"));
}

static void knowhow_seen_test_the_marks_stand_where_they_belong(ctest_t *test) {
    knowhow_world_text_spec spec = {"Key safe", "Body.", "", "", 15, 1};
    knowhow_seen_test_seed_must_read();
    (void)knowhow_world_add_article(&link_world, 15, KNOWHOW_ACCESS_OWNERS, knowhow_world_time_us - 50);
    knowhow_world_set_text(&link_world, &spec);
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 11, "\"confirm\":\"tell\""));
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 12, "\"confirm\":\"none\""));
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 12, "\"asked\":true,\"has_read\":true"));
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 13, "\"confirm\":\"tell\""));
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 14, "\"confirm\":\"none\""));
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 14, "\"owners_only\":false"));
    CHECK(test, knowhow_seen_test_article_says(KNOWHOW_WORLD_OWNER, 15, "\"owners_only\":true"));
    CHECK(test, !knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 15, "\"id\""));
}

static const char *knowhow_seen_test_article(uint32_t article) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, article, 10);
    uint32_t bytes = 0;
    if (!knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes)) return "";
    return knowhow_world_row(&knowhow_keep_article_table, link_buf, bytes);
}

static bool knowhow_seen_test_say_title(const char *title, bool sayable) {
    static const char key[] = "\"say_title\":\"";
    knowhow_world_text_spec spec = {title, "Body.", "", "", 21, 1};
    knowhow_seen_test_seed_must_read();
    knowhow_world_add_article(&link_world, 21, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us)->marks.everyone = 1;
    knowhow_world_set_text(&link_world, &spec);
    if (!knowhow_seen_test_article_says(KNOWHOW_WORLD_STAFF, 21, "\"article_number\":21")) return false;
    const char *row = strstr(knowhow_seen_test_article(21), key);
    if (!sayable) return row == NULL;
    return row != NULL && strncmp(row + sizeof key - 1u, title, strlen(title)) == 0 && row[sizeof key - 1u + strlen(title)] == '"';
}

static void knowhow_seen_test_a_title_that_changes_on_a_page_gives_way_to_the_number(ctest_t *test) {
    static const char *const kept[] = {"Closing the bar", "Затваряне на бара", "Café, 2nd floor: what's next?"};
    static const char *const changed[] = {"The \"blue\" key", "Party \xf0\x9f\x8e\x89", "Two  blanks", "Soft\xc2\xadhyphen", "Zero\xe2\x80\x8bwidth",
                                          " Blank", "Blank "};
    for (uint32_t index = 0; index < sizeof kept / sizeof kept[0]; index++) CHECK(test, knowhow_seen_test_say_title(kept[index], true));
    for (uint32_t index = 0; index < sizeof changed / sizeof changed[0]; index++) CHECK(test, knowhow_seen_test_say_title(changed[index], false));
}

static bool knowhow_seen_test_press_bytes(knowhow_keep_read *read, uint32_t *out_bytes) {
    *out_bytes = 0;
    return knowhow_keep_article_collect(read, link_buf, sizeof link_buf, out_bytes);
}

static void knowhow_seen_test_check_press(ctest_t *test, uint32_t article, const char *words) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, article, 10);
    uint32_t bytes = 0;
    read.may_press = true;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, words));
}

static void knowhow_seen_test_press_states(ctest_t *test) {
    knowhow_seen_test_seed_must_read();
    knowhow_seen_test_check_press(test, 11, "\"confirm\":\"asked\",\"to_confirm\":true,\"tap\":\"knowhow.read\",\"thing\":\"11\",\"seen\":\"1\"");
    knowhow_seen_test_check_press(test, 12, "\"confirm\":\"read\",\"to_confirm\":false,\"tap\":\"knowhow.read\",\"thing\":\"12\",\"seen\":\"1\"");
    knowhow_seen_test_check_press(test, 13, "\"confirm\":\"asked\",\"to_confirm\":true,\"tap\":\"knowhow.read\",\"thing\":\"13\",\"seen\":\"2\"");
    knowhow_seen_test_check_press(test, 14, "\"confirm\":\"open\",\"to_confirm\":true,\"tap\":\"knowhow.read\",\"thing\":\"14\",\"seen\":\"1\"");
}

static uint32_t knowhow_seen_test_second_page(uint32_t article, uint32_t begun, bool may_press) {
    char body[] = "Line one.\nLine two.";
    knowhow_world_text_spec spec = {"Two pages", body, "", "", article, article == 13u ? 2 : 1};
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, article, 10);
    uint32_t bytes = 0;
    link_world.text.count = 0;
    knowhow_world_set_text(&link_world, &spec);
    read.line = 1;
    read.begun = begun;
    read.may_press = may_press;
    return knowhow_seen_test_press_bytes(&read, &bytes) ? bytes : 0;
}

static void knowhow_seen_test_the_last_page_confirms_the_version_that_was_begun(ctest_t *test) {
    static const uint32_t others[] = {1, 3, UINT32_MAX};
    knowhow_seen_test_seed_must_read();
    uint32_t bytes = knowhow_seen_test_second_page(13, 2, true);
    CHECK(test, knowhow_seen_test_says(bytes, "\"changed_since\":false,\"confirm\":\"asked\",\"to_confirm\":true"));
    CHECK(test, knowhow_seen_test_says(bytes, "\"to_start\":\"article:13\"") && knowhow_seen_test_says(bytes, "\"seen\":\"2\""));
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        bytes = knowhow_seen_test_second_page(13, others[index], true);
        CHECK(test, knowhow_seen_test_says(bytes, "\"changed_since\":true,\"confirm\":\"again\""));
        CHECK(test, knowhow_seen_test_says(bytes, "\"to_confirm\":null,\"tap\":null,\"thing\":null,\"seen\":null"));
    }
    bytes = knowhow_seen_test_second_page(13, 1, false);
    CHECK(test, knowhow_seen_test_says(bytes, "\"changed_since\":true,\"confirm\":\"tell\""));
}

static void knowhow_seen_test_what_is_read_stays_read_on_the_last_page(ctest_t *test) {
    knowhow_seen_test_seed_must_read();
    for (uint32_t begun = 0; begun < 3u; begun++) {
        uint32_t bytes = knowhow_seen_test_second_page(12, begun, true);
        CHECK(test, knowhow_seen_test_says(bytes, "\"changed_since\":false,\"confirm\":\"read\",\"to_confirm\":false"));
    }
}

static void knowhow_seen_test_an_address_without_a_version_takes_no_yes(ctest_t *test) {
    knowhow_seen_test_seed_must_read();
    uint32_t bytes = knowhow_seen_test_second_page(11, 0, true);
    CHECK(test, knowhow_seen_test_says(bytes, "\"changed_since\":false,\"confirm\":\"again\""));
    CHECK(test, knowhow_seen_test_says(bytes, "\"tap\":null"));
}

static void knowhow_seen_test_press_off_and_edges(ctest_t *test) {
    uint32_t bytes = 0;
    knowhow_seen_test_seed_must_read();
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 11, 10);
    read.may_press = true;
    read.looks = true;
    read.person = 0;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"asked\":false,\"has_read\":false"));
    CHECK(test, knowhow_seen_test_says(bytes, "\"confirm\":\"none\"") && knowhow_seen_test_says(bytes, "\"tap\":null"));
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_OWNER, 15, 10);
    (void)knowhow_world_add_article(&link_world, 15, KNOWHOW_ACCESS_OWNERS, knowhow_world_time_us - 50);
    read.person = KNOWHOW_WORLD_STAFF;
    read.may_press = true;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes) && bytes == 0u);
}

static void knowhow_seen_test_press_full_receipts(ctest_t *test) {
    static unsigned char plain_buf[ROWS_TAIL_MAX];
    uint32_t plain_bytes = 0;
    uint32_t bytes = 0;
    knowhow_seen_test_seed_must_read();
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 11, 10);
    CHECK(test, knowhow_seen_test_press_bytes(&read, &plain_bytes));
    memcpy(plain_buf, link_buf, plain_bytes);
    link_world.receipts.reader_count = 64;
    for (uint32_t index = 0; index < 64u; index++) link_world.receipts.readers[index] = 100u + index;
    read.may_press = true;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK_EQ_MEM(test, link_buf, bytes, plain_buf, plain_bytes);
    link_world.receipts.reader_count = 1;
    link_world.receipts.readers[0] = KNOWHOW_WORLD_STAFF;
    link_world.receipts.count = 512;
    for (uint32_t index = 0; index < 512u; index++) link_world.receipts.receipts[index].article = 1000u + index;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK_EQ_MEM(test, link_buf, bytes, plain_buf, plain_bytes);
}

static void knowhow_seen_test_press_full_existing(ctest_t *test) {
    uint32_t bytes = 0;
    knowhow_seen_test_seed_must_read();
    link_world.receipts.reader_count = 64;
    for (uint32_t index = 0; index < 64u; index++) link_world.receipts.readers[index] = 100u + index;
    link_world.receipts.readers[0] = KNOWHOW_WORLD_STAFF;
    link_world.receipts.count = 512;
    link_world.receipts.receipts[0] = (knowhow_receipt){.article = 11, .version = 1, .readers = 0};
    for (uint32_t index = 1; index < 512u; index++) link_world.receipts.receipts[index].article = 1000u + index;
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 11, 10);
    read.may_press = true;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK(test, knowhow_seen_test_says(bytes, "\"to_confirm\":true"));
}

CTEST_SUITE("knowhow_keep_seen",
            {"press_states", knowhow_seen_test_press_states},
            {"the_last_page_confirms_the_version_that_was_begun", knowhow_seen_test_the_last_page_confirms_the_version_that_was_begun},
            {"what_is_read_stays_read_on_the_last_page", knowhow_seen_test_what_is_read_stays_read_on_the_last_page},
            {"an_address_without_a_version_takes_no_yes", knowhow_seen_test_an_address_without_a_version_takes_no_yes},
            {"press_off_and_edges", knowhow_seen_test_press_off_and_edges},
            {"press_full_receipts", knowhow_seen_test_press_full_receipts},
            {"press_full_existing", knowhow_seen_test_press_full_existing},
            {"a_title_that_changes_on_a_page_gives_way_to_the_number", knowhow_seen_test_a_title_that_changes_on_a_page_gives_way_to_the_number},
            {"who_must_read_is_told", knowhow_seen_test_who_must_read_is_told},
            {"must_read", knowhow_seen_test_must_read},
            {"the_marks_stand_where_they_belong", knowhow_seen_test_the_marks_stand_where_they_belong},
            {"capacity_and_refusals", knowhow_seen_test_capacity_and_refusals},
            {"an_archived_article_says_so", knowhow_seen_test_an_archived_article_says_so},
            {"targets_and_missing_text", knowhow_seen_test_targets_and_missing_text},
            {"from_text", knowhow_seen_test_from_text},
            {"piece_past_end_and_before", knowhow_seen_test_piece_past_end_and_before})
