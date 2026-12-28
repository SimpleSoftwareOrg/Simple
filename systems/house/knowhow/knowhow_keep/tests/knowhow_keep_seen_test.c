#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_world.h"

static knowhow_world link_world;
static unsigned char link_buf[ROWS_TAIL_MAX];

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

static void knowhow_seen_test_check_missing_in_list(ctest_t *test) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 13, 10);
    uint32_t bytes = 0;
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_contains(link_buf, bytes, "(text not available)"));
    CHECK(test, knowhow_keep_list_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, link_buf, bytes, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_world_cell_is(&data, place, "id", "10"));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, knowhow_world_cell_is(&data, place, "title", "(text not available)"));
}

static void knowhow_seen_test_an_archived_article_says_so(ctest_t *test) {
    uint32_t bytes = 0;
    knowhow_seen_test_seed_targets();
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 11, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_contains(link_buf, bytes, "Archived") && knowhow_world_contains(link_buf, bytes, "Old body."));
    knowhow_keep_article *archived = &link_world.book.articles[1];
    CHECK_EQ_U64(test, archived->article, 11);
    archived->marks.everyone = 1;
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes) && !knowhow_world_contains(link_buf, bytes, "Must read"));
}

static void knowhow_seen_test_targets_and_missing_text(ctest_t *test) {
    knowhow_keep_read read;
    uint32_t bytes = 0;
    rows_data data;
    knowhow_seen_test_seed_targets();
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 10, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, link_buf, bytes, &data));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "ZQ-ONLY-OWNER"));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "999"));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "Old"));
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_OWNER, 10, 10);
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_contains(link_buf, bytes, "ZQ-ONLY-OWNER"));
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
    rows_data data;
    rows_place place = {0};
    knowhow_world_reset(&link_world);
    (void)knowhow_world_add_article(&link_world, 55, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    knowhow_world_set_text(&link_world, &spec);
    read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 55, 10);
    read.line = 99;
    CHECK(test, knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes));
    CHECK(test, knowhow_world_open_clean(&knowhow_keep_page_table, link_buf, bytes, &data));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "From the beginning") && !knowhow_world_contains(link_buf, bytes, "Read on"));
    CHECK(test, !knowhow_keep_list_before(&read, core_str_from_cstr("55"), &before) && before == 0u);
    CHECK(test, !knowhow_keep_list_before(&read, core_str_from_cstr("999"), &before) && before == 0u);
}

static bool knowhow_seen_test_notes_are(uint32_t person, uint32_t article, bool owners_only, bool must_read) {
    knowhow_keep_read read = knowhow_world_read(&link_world, person, article, 10);
    uint32_t bytes = 0;
    if (!knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes) || bytes == 0u) return false;
    return knowhow_world_contains(link_buf, bytes, "Owners only") == owners_only &&
           knowhow_world_contains(link_buf, bytes, "Must read") == must_read;
}

static bool knowhow_seen_test_whom_is(const char *words) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 10, 10);
    uint32_t bytes = 0;
    if (!knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes) || !knowhow_world_contains(link_buf, bytes, words)) return false;
    return knowhow_keep_list_collect(&read, link_buf, sizeof link_buf, &bytes) && knowhow_world_contains(link_buf, bytes, words);
}

static void knowhow_seen_test_who_must_read_is_a_note(ctest_t *test) {
    knowhow_seen_test_seed_targets();
    knowhow_keep_article *article = &link_world.book.articles[0];
    CHECK_EQ_U64(test, article->article, 10);
    CHECK(test, !knowhow_seen_test_whom_is("Required for"));
    article->marks.roles = KNOWHOW_ROLE_BAR;
    CHECK(test, knowhow_seen_test_whom_is("Required for the bar"));
    article->marks.everyone = 1;
    CHECK(test, knowhow_seen_test_whom_is("Required for everyone, the bar"));
    article->marks.everyone = 0;
    article->marks.roles = 0;
    article->marks.reader_count = 1;
    article->marks.readers[0] = KNOWHOW_WORLD_OWNER;
    CHECK(test, !knowhow_seen_test_whom_is("Required for"));
    article->marks.readers[0] = KNOWHOW_WORLD_STAFF;
    CHECK(test, knowhow_seen_test_whom_is("Required for you"));
}

static void knowhow_seen_test_notes_stand_where_they_belong(ctest_t *test) {
    knowhow_world_text_spec spec = {"Key safe", "Body.", "", "", 15, 1};
    knowhow_seen_test_seed_must_read();
    (void)knowhow_world_add_article(&link_world, 15, KNOWHOW_ACCESS_OWNERS, knowhow_world_time_us - 50);
    knowhow_world_set_text(&link_world, &spec);
    CHECK(test, knowhow_seen_test_notes_are(KNOWHOW_WORLD_STAFF, 11, false, true));
    CHECK(test, knowhow_seen_test_notes_are(KNOWHOW_WORLD_STAFF, 12, false, false));
    CHECK(test, knowhow_seen_test_notes_are(KNOWHOW_WORLD_STAFF, 13, false, true));
    CHECK(test, knowhow_seen_test_notes_are(KNOWHOW_WORLD_STAFF, 14, false, false));
    CHECK(test, knowhow_seen_test_notes_are(KNOWHOW_WORLD_OWNER, 15, true, false));
    CHECK(test, !knowhow_seen_test_notes_are(KNOWHOW_WORLD_STAFF, 15, true, false));
}

static bool knowhow_seen_test_confirms_with(const char *title, const char *words) {
    char wanted[160];
    knowhow_world_text_spec spec = {title, "Body.", "", "", 21, 1};
    knowhow_seen_test_seed_must_read();
    knowhow_world_add_article(&link_world, 21, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us)->marks.everyone = 1;
    knowhow_world_set_text(&link_world, &spec);
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 21, 10);
    uint32_t bytes = 0;
    if (!knowhow_keep_article_collect(&read, link_buf, sizeof link_buf, &bytes)) return false;
    if (!knowhow_world_contains(link_buf, bytes, title) || !knowhow_world_contains(link_buf, bytes, "Body.")) return false;
    (void)snprintf(wanted, sizeof wanted, "tell Claude: I have read %s, version 1.", words);
    return knowhow_world_contains(link_buf, bytes, wanted);
}

static void knowhow_seen_test_a_title_that_changes_on_a_page_gives_way_to_the_number(ctest_t *test) {
    static const char *const kept[] = {"Closing the bar", "Затваряне на бара", "Café, 2nd floor: what's next?"};
    static const char *const changed[] = {"The \"blue\" key", "Party \xf0\x9f\x8e\x89", "Two  blanks", "Soft\xc2\xadhyphen", "Zero\xe2\x80\x8bwidth",
                                          " Blank", "Blank "};
    char words[96];
    for (uint32_t index = 0; index < sizeof kept / sizeof kept[0]; index++) {
        (void)snprintf(words, sizeof words, "\"%s\"", kept[index]);
        CHECK(test, knowhow_seen_test_confirms_with(kept[index], words));
    }
    for (uint32_t index = 0; index < sizeof changed / sizeof changed[0]; index++) {
        CHECK(test, knowhow_seen_test_confirms_with(changed[index], "know-how article 21"));
    }
}

static bool knowhow_seen_test_press_bytes(knowhow_keep_read *read, uint32_t *out_bytes) {
    *out_bytes = 0;
    return knowhow_keep_article_collect(read, link_buf, sizeof link_buf, out_bytes);
}

static void knowhow_seen_test_check_press(ctest_t *test, uint32_t article, const char *present, const char *absent) {
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, article, 10);
    uint32_t bytes = 0;
    read.may_press = true;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK(test, knowhow_world_contains(link_buf, bytes, present));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, absent));
}

static void knowhow_seen_test_press_states(ctest_t *test) {
    knowhow_seen_test_seed_must_read();
    knowhow_seen_test_check_press(test, 11, "You are asked to read this.", "tell Claude");
    knowhow_seen_test_check_press(test, 11, "I have read this", "You have read this version.");
    knowhow_seen_test_check_press(test, 11, "knowhow.read", "tell Claude");
    knowhow_seen_test_check_press(test, 14, "I have read this", "You are asked to read this.");
    knowhow_seen_test_check_press(test, 12, "You have read this version.", "I have read this");
    knowhow_seen_test_check_press(test, 12, "Done", "You have not marked this as read.");
    knowhow_seen_test_check_press(test, 14, "You have not marked this as read.", "Done");
    knowhow_seen_test_check_press(test, 13, "13.2", "You have read this version.");
    knowhow_seen_test_check_press(test, 13, "I have read this", "tell Claude");
}

static const char seen_again[] = "To mark it as read, start again from the beginning.";
static const char seen_changed[] = "This article has changed since you began to read it. Read it again from the beginning.";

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

static void knowhow_seen_test_check_words(ctest_t *test, uint32_t bytes, const char *present, const char *absent) {
    CHECK(test, knowhow_world_contains(link_buf, bytes, present));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, absent));
}

static void knowhow_seen_test_the_last_page_confirms_the_version_that_was_begun(ctest_t *test) {
    static const uint32_t others[] = {1, 3, UINT32_MAX};
    knowhow_seen_test_seed_must_read();
    uint32_t bytes = knowhow_seen_test_second_page(13, 2, true);
    knowhow_seen_test_check_words(test, bytes, "I have read this", seen_changed);
    knowhow_seen_test_check_words(test, bytes, "13.2", seen_again);
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        bytes = knowhow_seen_test_second_page(13, others[index], true);
        knowhow_seen_test_check_words(test, bytes, seen_changed, "I have read this");
        knowhow_seen_test_check_words(test, bytes, seen_again, "knowhow.read");
    }
    bytes = knowhow_seen_test_second_page(13, 1, false);
    knowhow_seen_test_check_words(test, bytes, seen_changed, seen_again);
    knowhow_seen_test_check_words(test, bytes, "tell Claude", "I have read this");
}

static void knowhow_seen_test_what_is_read_stays_read_on_the_last_page(ctest_t *test) {
    knowhow_seen_test_seed_must_read();
    for (uint32_t begun = 0; begun < 3u; begun++) {
        uint32_t bytes = knowhow_seen_test_second_page(12, begun, true);
        knowhow_seen_test_check_words(test, bytes, "You have read this version.", seen_changed);
        knowhow_seen_test_check_words(test, bytes, "Done", seen_again);
    }
}

static void knowhow_seen_test_an_address_without_a_version_takes_no_yes(ctest_t *test) {
    knowhow_seen_test_seed_must_read();
    uint32_t bytes = knowhow_seen_test_second_page(11, 0, true);
    knowhow_seen_test_check_words(test, bytes, seen_again, "I have read this");
    knowhow_seen_test_check_words(test, bytes, seen_again, seen_changed);
    knowhow_seen_test_check_words(test, bytes, seen_again, "tell Claude");
}

static void knowhow_seen_test_press_off_and_edges(ctest_t *test) {
    uint32_t bytes = 0;
    knowhow_seen_test_seed_must_read();
    knowhow_keep_read read = knowhow_world_read(&link_world, KNOWHOW_WORLD_STAFF, 11, 10);
    read.may_press = true;
    read.looks = true;
    read.person = 0;
    CHECK(test, knowhow_seen_test_press_bytes(&read, &bytes));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "I have read this"));
    CHECK(test, !knowhow_world_contains(link_buf, bytes, "You are asked to read this."));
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
    CHECK(test, knowhow_world_contains(link_buf, bytes, "I have read this"));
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
            {"who_must_read_is_a_note", knowhow_seen_test_who_must_read_is_a_note},
            {"must_read", knowhow_seen_test_must_read},
            {"notes_stand_where_they_belong", knowhow_seen_test_notes_stand_where_they_belong},
            {"capacity_and_refusals", knowhow_seen_test_capacity_and_refusals},
            {"an_archived_article_says_so", knowhow_seen_test_an_archived_article_says_so},
            {"targets_and_missing_text", knowhow_seen_test_targets_and_missing_text},
            {"from_text", knowhow_seen_test_from_text},
            {"piece_past_end_and_before", knowhow_seen_test_piece_past_end_and_before})
