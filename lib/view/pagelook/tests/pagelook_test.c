#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pagelook/tests/pagelook_kit.h"

enum { LOOK_ROOM = 900000, LOOK_STEP = 4096, LOOK_LONG_TEXT = 60000 };

static char look_long[LOOK_LONG_TEXT + 1];

static const char *look_letters(const char *letter, size_t bytes) {
    size_t width = strlen(letter);
    for (size_t place = 0; place < bytes; place += width) memcpy(look_long + place, letter, width);
    look_long[bytes] = '\0';
    return look_long;
}

static void t_a_page_is_the_next_shift_the_nights_and_the_time_of_reading(ctest_t *test) {
    static const char first[] = "{\"at\":\"/\",\"title\":\"Friday 26 December\",\"how\":\"new\",\"surface\":\"page\"}\n{\"version\"";
    look_kit *kit = pagelook_look_kit_begin();
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, strncmp(pagelook_look_kit_lines(), first, sizeof first - 1) == 0);
    CHECK(test, look_kit_says("Your next shift: ${day_words}, ${time_words}, ${position}."));
    CHECK(test, look_kit_says("\"next\":{\"rows\":[{\"day_words\":\"Tomorrow, Sat 27 Dec\",\"time_words\":\"22:00 to 05:00\""));
    CHECK(test, look_kit_says("\"day_words\":\"Tonight, 22:00\"") && look_kit_says("As of 23:40") && look_kit_says("Signed in as Ash"));
    CHECK_EQ_U64(test, look_kit_count("\"title\":\"Lantern Night\""), 3);
    CHECK(test, !look_kit_says("could not be read") && !look_kit_says("deleteSurface"));
}

static void t_one_source_is_read_in_a_turn(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK_EQ_U64(test, kit->steps, 4);
    CHECK_EQ_U64(test, kit->most_calls, 1);
    CHECK(test, kit->reads[KIT_NEXT].calls == 1 && kit->reads[KIT_NIGHTS].calls == 1);
}

static void t_a_source_gets_its_own_question(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, kit->reads[KIT_NIGHTS].brand == 2 && kit->reads[KIT_NEXT].brand == 0);
    CHECK_EQ_U64(test, kit->reads[KIT_NEXT].asked, 1);
    CHECK_EQ_U64(test, kit->reads[KIT_NIGHTS].asked, 40);
}

static void t_a_failed_source_gives_its_words_and_the_rest_stays(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].state = PAGELOOK_FAILED;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("Your next shift could not be read just now. Load the page again."));
    CHECK(test, !look_kit_says("No shift is known for you.") && look_kit_says("Lantern Night"));
    kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].torn = true;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("The coming nights could not be read just now.") && look_kit_says("Bar 2"));
}

static void t_a_denied_source_names_who_can_give_it(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].state = PAGELOOK_DENIED;
    kit->reads[KIT_NIGHTS].state = PAGELOOK_DENIED;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("You do not have access to the rota. Linden can give it to you."));
    CHECK(test, !look_kit_says("could not be read") && !look_kit_says("No shift is known"));
}

static void t_the_words_of_the_page_stand_for_a_denied_source(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.closed = core_str_from_cstr("Not for this login: ");
    kit->reads[KIT_NEXT].state = PAGELOOK_DENIED;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("Not for this login: the rota."));
    CHECK(test, !look_kit_says("Linden"));
    CHECK(test, !look_kit_says("You do not have access"));
}

static void t_an_empty_source_says_its_calm_sentence(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].count = 0;
    kit->reads[KIT_NIGHTS].count = 0;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("No shift is known for you.") && look_kit_says("No nights are planned yet."));
    CHECK(test, !look_kit_says("could not be read"));
}

static void t_rows_left_out_are_told_and_never_called_none(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].count = 12;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE && look_kit_says("2 more nights. Ask Claude for the whole list."));
    kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].count = 41;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE && look_kit_says("More nights. Ask Claude for the whole list."));
    kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].count = 0;
    kit->reads[KIT_NIGHTS].rest = 1;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE && look_kit_says("The coming nights could not be read just now."));
    CHECK(test, !look_kit_says("No nights are planned"));
}

static void t_a_sentence_from_the_first_row_does_not_say_more(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].count = 14;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK_EQ_U64(test, look_kit_count("\"position\":\"Bar 2\""), 1);
    CHECK(test, !look_kit_says("more__next"));
    kit->reads[KIT_NEXT].count = 0;
    kit->reads[KIT_NEXT].rest = 1;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE && look_kit_says("Your next shift could not be read just now."));
}

static void t_two_full_lists_of_the_longest_names_need_less_than_900000_bytes(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    pagelook_words words[KIT_READS] = {look_kit_words[KIT_NEXT], look_kit_words[KIT_NIGHTS]};
    words[KIT_NEXT].one = "shift";
    words[KIT_NEXT].many = "shifts";
    kit->page.words = words;
    kit->page.document = core_str_from_cstr(look_kit_edited(look_kit_document("\"rows\":1}", "\"rows\":40}"), "${position}", "${position} ${title}"));
    kit->reads[KIT_NEXT] = (look_kit_read){.title = look_letters("\xD0\xA9", KIT_LONG_NAME), .hidden = "", .count = 40, .state = PAGELOOK_READ};
    kit->reads[KIT_NIGHTS] = (look_kit_read){.title = look_long, .hidden = "", .count = 40, .state = PAGELOOK_READ};
    size_t least = LOOK_ROOM - LOOK_STEP;
    CHECK(test, look_kit_run(kit, least) == PAGELOOK_DONE && !look_kit_says("could not be read"));
    while (least > LOOK_STEP && look_kit_run(kit, least - LOOK_STEP) == PAGELOOK_DONE) least -= LOOK_STEP;
    printf("two full lists: %zu bytes of the arena\n", least);
    CHECK(test, least > PAGELOOK_ARENA_BYTES / 4);
}

static void t_too_much_text_is_cut_between_two_rows(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS] = (look_kit_read){.title = look_letters("\"", 1500), .hidden = "", .count = 40, .state = PAGELOOK_READ};
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("More nights. Ask Claude for the whole list.") && look_kit_says("Bar 2"));
}

static void t_a_page_that_cannot_be_made_gives_no_line(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    CHECK(test, look_kit_run(kit, LOOK_ROOM / 3) == PAGELOOK_BROKEN && pagelook_look_kit_lines()[0] == '\0');
    kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr("{}");
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_BROKEN && pagelook_look_kit_lines()[0] == '\0');
}

static pagelook_turn look_with(const char *setting) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr(look_kit_document("\"rows\":10", setting));
    return look_kit_run(kit, PAGELOOK_ARENA_BYTES);
}

static void t_a_document_that_hides_or_picks_rows_is_refused(ctest_t *test) {
    CHECK(test, look_with("\"rows\":9") == PAGELOOK_DONE);
    CHECK(test, look_with("\"rows\":10,\"hide\":{\"title\":[\"Lantern Night\"]}") == PAGELOOK_BROKEN);
    CHECK(test, look_with("\"rows\":10,\"only\":{\"title\":[\"Lantern Night\"]}") == PAGELOOK_BROKEN);
}

static pagelook_turn look_without_many(const char *setting) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr(look_kit_document(",\"rows\":1}", setting));
    return look_kit_run(kit, PAGELOOK_ARENA_BYTES);
}

static void t_a_source_without_a_word_for_many_shows_one_row_only(ctest_t *test) {
    CHECK(test, look_without_many(",\"rows\":1}") == PAGELOOK_DONE);
    CHECK(test, look_without_many(",\"rows\":2}") == PAGELOOK_BROKEN && pagelook_look_kit_lines()[0] == '\0');
    CHECK(test, look_without_many("}") == PAGELOOK_BROKEN);
}

static void t_a_route_or_a_title_with_half_a_letter_makes_no_page(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->ask.route = core_str_from_cstr("/\xD0");
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_BROKEN && core_buf_len(&kit->lines) == 0);
    kit = pagelook_look_kit_begin();
    kit->ask.title = core_str_from_cstr("Friday \xD0");
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_BROKEN && core_buf_len(&kit->lines) == 0);
}

static void t_a_source_without_words_is_refused_before_any_read(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.word_count = 1;
    CHECK(test, look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_BROKEN);
    CHECK_EQ_U64(test, kit->reads[KIT_NEXT].calls, 0);
}

CTEST_SUITE("pagelook", {"a_page_is_the_next_shift_the_nights_and_the_time_of_reading", t_a_page_is_the_next_shift_the_nights_and_the_time_of_reading},
            {"one_source_is_read_in_a_turn", t_one_source_is_read_in_a_turn},
            {"a_source_gets_its_own_question", t_a_source_gets_its_own_question},
            {"a_failed_source_gives_its_words_and_the_rest_stays", t_a_failed_source_gives_its_words_and_the_rest_stays},
            {"a_denied_source_names_who_can_give_it", t_a_denied_source_names_who_can_give_it},
            {"the_words_of_the_page_stand_for_a_denied_source", t_the_words_of_the_page_stand_for_a_denied_source},
            {"an_empty_source_says_its_calm_sentence", t_an_empty_source_says_its_calm_sentence},
            {"rows_left_out_are_told_and_never_called_none", t_rows_left_out_are_told_and_never_called_none},
            {"a_sentence_from_the_first_row_does_not_say_more", t_a_sentence_from_the_first_row_does_not_say_more},
            {"two_full_lists_of_the_longest_names_need_less_than_900000_bytes", t_two_full_lists_of_the_longest_names_need_less_than_900000_bytes},
            {"too_much_text_is_cut_between_two_rows", t_too_much_text_is_cut_between_two_rows},
            {"a_page_that_cannot_be_made_gives_no_line", t_a_page_that_cannot_be_made_gives_no_line},
            {"a_document_that_hides_or_picks_rows_is_refused", t_a_document_that_hides_or_picks_rows_is_refused},
            {"a_source_without_a_word_for_many_shows_one_row_only", t_a_source_without_a_word_for_many_shows_one_row_only},
            {"a_route_or_a_title_with_half_a_letter_makes_no_page", t_a_route_or_a_title_with_half_a_letter_makes_no_page},
            {"a_source_without_words_is_refused_before_any_read", t_a_source_without_words_is_refused_before_any_read})
