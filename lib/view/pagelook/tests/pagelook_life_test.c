#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pagelook/tests/pagelook_kit.h"

enum { LIFE_LONG = 3000 };

static char life_long[LIFE_LONG + 1];

static pagelook_turn life_run(look_kit *kit) {
    return look_kit_run(kit, PAGELOOK_ARENA_BYTES);
}

static bool life_title(const char *title, const char *shown) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].title = title;
    return life_run(kit) == PAGELOOK_DONE && look_kit_says(shown);
}

static void t_nothing_of_a_look_stays_behind(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    CHECK(test, life_run(kit) == PAGELOOK_DONE && look_kit_clean(PAGELOOK_ARENA_BYTES));
    kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr("{}");
    CHECK(test, life_run(kit) == PAGELOOK_BROKEN && look_kit_clean(PAGELOOK_ARENA_BYTES));
}

static void t_a_dropped_look_leaves_nothing_and_gives_no_page(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    pagelook *look = look_kit_look(PAGELOOK_ARENA_BYTES);
    CHECK(test, core_buf_init(&kit->lines, (char[64]){0}, 64));
    CHECK(test, pagelook_begin(look, &kit->page, &kit->ask, &kit->asks));
    CHECK(test, pagelook_step(look, &kit->lines) == PAGELOOK_MORE && pagelook_step(look, &kit->lines) == PAGELOOK_MORE);
    CHECK(test, !look_kit_clean(PAGELOOK_ARENA_BYTES));
    pagelook_drop(look);
    CHECK(test, look_kit_clean(PAGELOOK_ARENA_BYTES) && pagelook_step(look, &kit->lines) == PAGELOOK_BROKEN);
    pagelook_drop(look);
    pagelook_drop(NULL);
}

static void t_a_new_look_takes_the_place_of_an_unfinished_one(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    pagelook *look = look_kit_look(PAGELOOK_ARENA_BYTES);
    static char lines[KIT_LINES_BYTES];
    CHECK(test, core_buf_init(&kit->lines, lines, sizeof lines));
    CHECK(test, pagelook_begin(look, &kit->page, &kit->ask, &kit->asks));
    CHECK(test, pagelook_step(look, &kit->lines) == PAGELOOK_MORE && pagelook_step(look, &kit->lines) == PAGELOOK_MORE);
    CHECK(test, pagelook_begin(look, &kit->page, &kit->ask, &kit->asks));
    for (uint32_t step = 0; step < 3; step++) CHECK(test, pagelook_step(look, &kit->lines) == PAGELOOK_MORE);
    CHECK(test, pagelook_step(look, &kit->lines) == PAGELOOK_DONE);
    CHECK_EQ_U64(test, kit->reads[KIT_NEXT].calls, 2);
}

static void t_lines_that_once_ran_over_make_no_page_until_begun_anew(ctest_t *test) {
    static char lines[KIT_LINES_BYTES];
    look_kit *kit = pagelook_look_kit_begin();
    for (uint32_t round = 0; round < 2; round++) {
        pagelook *look = look_kit_look(PAGELOOK_ARENA_BYTES);
        pagelook_turn turn = PAGELOOK_MORE;
        CHECK(test, core_buf_init(&kit->lines, lines, sizeof lines));
        if (round == 0) core_buf_put(&kit->lines, NULL, 1);
        CHECK(test, pagelook_begin(look, &kit->page, &kit->ask, &kit->asks));
        while (turn == PAGELOOK_MORE) turn = pagelook_step(look, &kit->lines);
        CHECK(test, turn == (round == 0 ? PAGELOOK_BROKEN : PAGELOOK_DONE));
    }
}

static void t_an_incomplete_question_does_not_begin(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    pagelook *look = look_kit_look(PAGELOOK_ARENA_BYTES);
    pagelook_ask ask = kit->ask;
    ask.person = (core_str_t){0};
    CHECK(test, !pagelook_begin(look, &kit->page, &ask, &kit->asks));
    ask = kit->ask;
    ask.title = (core_str_t){0};
    CHECK(test, !pagelook_begin(look, &kit->page, &ask, &kit->asks));
    ask = kit->ask;
    ask.route = (core_str_t){0};
    CHECK(test, !pagelook_begin(look, &kit->page, &ask, &kit->asks));
    CHECK(test, !pagelook_begin(look, &kit->page, &kit->ask, &(pagelook_asks){0}));
    CHECK(test, !pagelook_begin(NULL, &kit->page, &kit->ask, &kit->asks) && !pagelook_open(NULL, life_long, 1));
    kit->page.rules = NULL;
    CHECK(test, !pagelook_begin(look, &kit->page, &kit->ask, &kit->asks));
    CHECK(test, pagelook_step(look, &kit->lines) == PAGELOOK_BROKEN);
}

static void t_a_page_the_phone_holds_is_taken_away_first(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->ask.held = true;
    CHECK(test, life_run(kit) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("\"surface\":\"page\"}\n{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"page\"}}\n"));
    CHECK(test, look_kit_count("\"createSurface\"") == 1 && look_kit_count("\"deleteSurface\"") == 1);
}

static void t_a_page_of_words_needs_no_document(ctest_t *test) {
    static const screenframe_note note = {.name = {"unknown", 7}, .words = {"There is no such page for you.", 30},
                                          .button = {"To Tonight", 10}, .action = {"_go./", 5}};
    look_kit *kit = pagelook_look_kit_begin();
    kit->page = (pagelook_page){.screen = core_str_from_cstr("unknown"), .notes = &note, .note_count = 1};
    CHECK(test, life_run(kit) == PAGELOOK_DONE);
    CHECK_EQ_U64(test, kit->steps, 2);
    CHECK(test, look_kit_says("There is no such page for you.") && look_kit_says("\"name\":\"_go./\"") && look_kit_says("To Tonight"));
    CHECK(test, kit->reads[KIT_NEXT].calls == 0 && !look_kit_says("Lantern Night") && !look_kit_says("nothing more here"));
}

static void t_links_come_from_the_caller(ctest_t *test) {
    static const screenframe_link link = {.words = {"Staff app", 9}, .address = {"https://staff.example/", 22}};
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.links = &link;
    kit->page.link_count = 1;
    CHECK(test, life_run(kit) == PAGELOOK_DONE && look_kit_says("\"url\":\"https://staff.example/\""));
}

static void t_words_lose_hidden_marks_and_line_ends(ctest_t *test) {
    CHECK(test, life_title("Lantern\nNight\tand\x7Fmore", "\"title\":\"Lantern Night and more\""));
    CHECK(test, life_title("Lan\xE2\x80\xAEtern\xE2\x80\x8B Night", "\"title\":\"Lantern Night\""));
    CHECK(test, life_title("Love \xE2\x9D\xA4\xEF\xB8\x8F Night", "\"title\":\"Love \xE2\x9D\xA4\xEF\xB8\x8F Night\""));
    CHECK(test, life_title("Lantern \xFF Night", "\"title\":\"(not readable)\""));
    CHECK(test, life_title("a\"}],\"none\":[{\"text\":\"b", "\"title\":\"a\\\"}],\\\"none\\\":[{\\\"text\\\":\\\"b\""));
}

static void t_words_past_1020_bytes_end_with_a_sign_for_more(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    memset(life_long, 'm', 1020);
    kit->reads[KIT_NIGHTS].title = life_long;
    kit->reads[KIT_NIGHTS].count = 1;
    CHECK(test, life_run(kit) == PAGELOOK_DONE && look_kit_says(life_long) && !look_kit_says("m\xE2\x80\xA6\""));
    memset(life_long, 'm', 1021);
    CHECK(test, life_run(kit) == PAGELOOK_DONE && look_kit_says("m\xE2\x80\xA6\"") && !look_kit_says(life_long));
}

static void t_the_advice_of_an_empty_page_comes_from_the_caller(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].count = 0;
    kit->reads[KIT_NIGHTS].count = 0;
    kit->page.advice = core_str_from_cstr("Ask the harbour.");
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("There is nothing more here for you now. Ask the harbour."));
}

CTEST_SUITE("pagelook_life", {"nothing_of_a_look_stays_behind", t_nothing_of_a_look_stays_behind},
            {"a_dropped_look_leaves_nothing_and_gives_no_page", t_a_dropped_look_leaves_nothing_and_gives_no_page},
            {"a_new_look_takes_the_place_of_an_unfinished_one", t_a_new_look_takes_the_place_of_an_unfinished_one},
            {"lines_that_once_ran_over_make_no_page_until_begun_anew", t_lines_that_once_ran_over_make_no_page_until_begun_anew},
            {"an_incomplete_question_does_not_begin", t_an_incomplete_question_does_not_begin},
            {"a_page_the_phone_holds_is_taken_away_first", t_a_page_the_phone_holds_is_taken_away_first},
            {"a_page_of_words_needs_no_document", t_a_page_of_words_needs_no_document},
            {"links_come_from_the_caller", t_links_come_from_the_caller},
            {"words_lose_hidden_marks_and_line_ends", t_words_lose_hidden_marks_and_line_ends},
            {"words_past_1020_bytes_end_with_a_sign_for_more", t_words_past_1020_bytes_end_with_a_sign_for_more},
            {"the_advice_of_an_empty_page_comes_from_the_caller", t_the_advice_of_an_empty_page_comes_from_the_caller})
