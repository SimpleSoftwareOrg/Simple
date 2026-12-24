#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenquestion/tests/screenquestion_kit.h"

static void t_the_old_surface_cannot_write_a_message(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.shown = ask_str("a\"}}\n{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"b");
    CHECK(test, ask_write(kit) && ask_says("\"surfaceId\":\"a\\\"}}\\u000a{"));
    CHECK(test, strstr(ask_lines, "\n{\"version\":\"1.0\",\"deleteSurface\"") == NULL);
}

static void t_a_whole_question_offers_yes_after_everything(ctest_t *test) {
    ask_kit *kit = ask_begin();
    CHECK(test, ask_write(kit));
    CHECK_EQ_U64(test, kit->asked.why, 0);
    CHECK(test, kit->asked.offers_yes && ask_has_yes());
}

static void t_the_parts_stand_in_their_order(ctest_t *test) {
    static const char *const order[] = {"\"says\"", "\"facts\"", "\"where\"", "\"picture0\"", "\"small\"", "\"text\"", "\"yes_0123", "\"_answers\"]"};
    size_t before = 0;
    ask_kit *kit = ask_begin();
    CHECK(test, ask_write(kit));
    for (size_t index = 0; index < sizeof order / sizeof *order; index++) {
        size_t place = ask_place("\"id\":\"body\"", order[index]);
        CHECK(test, place > before);
        before = place;
    }
    CHECK(test, ask_says("\"children\":[\"body\",\"no_0123456789abcdef0123456789abcdef\"]"));
}

static void t_the_page_says_what_yes_does_and_where_it_stands(ctest_t *test) {
    ask_kit *kit = ask_begin();
    CHECK(test, ask_write(kit));
    CHECK(test, ask_says("\"title\":\"Approve this post?\"") && ask_says("\"A new post goes out.\"") && ask_says("\"Not now\""));
    CHECK(test, ask_says("\"text\":\"\\\"Yes, approve\\\" stands at the end, after the whole text."));
}

static void t_yes_carries_the_hash_and_comes_with_the_text(ctest_t *test) {
    ask_kit *kit = ask_begin();
    CHECK(test, ask_write(kit));
    CHECK(test, ask_says("\"name\":\"_yes\",\"context\":{\"number\":{\"@path\":\"/_/number\"},\"hash\":{\"@path\":\"/_/hash\"}}"));
    CHECK_EQ_STR(test, page_kit_word(&kit->read, "hash"), ask_hash);
    CHECK_EQ_STR(test, page_kit_word(&kit->read, "number"), ask_number);
    CHECK(test, ask_says("\"pieces\":[{\"text\":\"Come early.\\u000aThe lanterns are lit at ten.\"}]"));
    CHECK_EQ_U64(test, kit->read.room.data_lines, 1);
    kit->asks.shown = ask_str("page");
    CHECK(test, ask_write(kit) && core_str_starts_with(ask_str(ask_lines), ask_str("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"page\"}}\n")));
}

static void t_without_the_right_there_is_no_yes(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.may = false;
    kit->asks.approvers = ask_str("Ash and Linden");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT, "\"title\":\"This post waits for a yes\""));
    CHECK_EQ_STR(test, page_kit_word(&kit->read, "waits"), "You can read it here. Ash and Linden can approve it.");
    CHECK(test, ask_says("\"children\":[\"says\",\"waits\",\"where\",\"facts\",") && ask_says("\"says\":[]"));
    CHECK(test, ask_says("\"Back\"") && ask_says("The lanterns are lit at ten.") && ask_says("\"Image\""));
    CHECK(test, !ask_says("cannot be approved") && !ask_says("You cannot"));
}

static void t_who_can_say_yes_is_never_made_up(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.may = false;
    kit->asks.approvers = (core_str_t){0};
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT, "You can read it here, but not approve it."));
    kit->asks.deed = SCREENQUESTION_DEED_SWITCH_OFF;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT, "\"title\":\"You cannot switch this channel off\""));
    CHECK_EQ_STR(test, page_kit_word(&kit->read, "waits"), "An owner can do it.");
    kit->asks.deed = SCREENQUESTION_DEED_CHANGE;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT, "This change waits for a yes"));
}

static void t_what_cannot_be_read_is_not_called_readable(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.may = false;
    kit->asks.text = ask_str("Come \t early.");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT | SCREENQUESTION_NO_SIGNS, "\"title\":\"This post cannot be approved here\""));
    CHECK(test, ask_says("Only Ash or Linden can do this.") && !ask_says("You can read it here") && !ask_says("Approve it in Claude"));
}

static void t_a_long_text_waits_on_every_part(ctest_t *test) {
    ask_kit *kit = ask_begin_long();
    kit->asks.may = false;
    CHECK(test, ask_write(kit) && ask_says("This post waits for a yes") && ask_says("\"_more\""));
    kit->asks.part = kit->asked.parts;
    CHECK(test, ask_write(kit) && ask_says("This post waits for a yes") && !ask_has_yes());
}

static void t_a_page_that_does_not_know_its_line_has_no_yes(ctest_t *test) {
    static const uint32_t lines[] = {0, 5, 81};
    for (size_t index = 0; index < sizeof lines / sizeof *lines; index++) {
        ask_kit *kit = ask_begin();
        kit->asks.line = lines[index];
        CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_LINE, "The letters are too large for this window."));
    }
    ask_kit *kit = ask_begin();
    kit->asks.line = 6;
    CHECK(test, ask_write(kit) && kit->asked.offers_yes);
}

static void t_only_the_bundle_of_the_server_gets_a_yes(ctest_t *test) {
    const char *said = "This page is out of date. Load it again. Nothing was sent.";
    ask_kit *kit = ask_begin();
    kit->asks.letters.of_this_page = false;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_BUNDLE, said));
    CHECK(test, !ask_says("lanterns are lit"));
    kit = ask_begin();
    kit->asks.letters.as_they_stand = false;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_BUNDLE, said));
    kit = ask_begin();
    kit->asks.letters.weight = ask_str("heavy");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_BUNDLE, said));
}

static void t_the_first_part_of_a_long_text_has_no_yes(ctest_t *test) {
    ask_kit *kit = ask_begin_long();
    CHECK(test, ask_write(kit) && !kit->asked.offers_yes && ask_says("\"_more\""));
    CHECK(test, kit->asked.why == SCREENQUESTION_NO_LAST_PART && kit->asked.parts > 2);
    CHECK(test, !ask_says("\"_yes\"") && ask_says("\"Image\""));
    CHECK(test, ask_says("stands at the end of the last part.") && ask_says("The text of the post, part 1 of "));
}

static void t_a_long_text_has_yes_only_on_its_last_part(ctest_t *test) {
    ask_kit *kit = ask_begin_long();
    CHECK(test, ask_write(kit));
    kit->asks.part = kit->asked.parts - 1;
    CHECK(test, ask_write(kit) && !kit->asked.offers_yes && !ask_says("\"_yes\""));
    kit->asks.part = kit->asked.parts;
    CHECK(test, ask_write(kit) && kit->asked.offers_yes);
    CHECK(test, ask_says("\"_yes\"") && !ask_says("\"_more\"") && ask_says("\"Image\""));
}

static void t_a_part_that_does_not_exist_has_no_yes(ctest_t *test) {
    ask_kit *kit = ask_begin_long();
    CHECK(test, ask_write(kit));
    kit->asks.part = kit->asked.parts + 1;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_SAME_TEXT, "The text does not fit on this page letter by letter."));
    kit->asks.part = 0;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_SAME_TEXT, "The text does not fit on this page letter by letter."));
}

static void t_what_does_not_fit_is_said(ctest_t *test) {
    static char title[ASK_LONG];
    ask_kit *kit = ask_begin();
    for (uint32_t index = 0; index < ASK_LIST; index++) {
        kit->warnings[index] = ask_str("Look twice.");
        kit->pictures[index] = kit->pictures[0];
    }
    kit->asks.warning_count = SCREENQUESTION_WARNINGS_MAX;
    kit->asks.picture_count = SCREENQUESTION_PICTURES_MAX;
    CHECK(test, ask_write(kit) && kit->asked.offers_yes);
    kit->asks.warning_count++;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_ROOM, "There are more warnings than fit here."));
    kit->asks.warning_count--;
    kit->asks.picture_count++;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_WHOLE, "This post has more pictures than fit here."));
    memset(title, 'a', sizeof title);
    kit = ask_begin();
    kit->asks.facts[SCREENQUESTION_EVENT].words = (core_str_t){.ptr = title, .len = 900};
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_ROOM, "There are more words in Event than fit here."));
}

static void t_a_page_over_the_room_is_bare_and_has_no_yes(ctest_t *test) {
    static char words[ASK_LONG];
    ask_kit *kit = ask_begin();
    memset(words, 'i', sizeof words);
    for (uint32_t index = 0; index < SCREENQUESTION_WARNINGS_MAX; index++) kit->warnings[index] = (core_str_t){.ptr = words, .len = 1200};
    kit->asks.warning_count = SCREENQUESTION_WARNINGS_MAX;
    kit->asks.line = SCREENFRAME_LINE_MOST;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_ROOM, "This does not fit on the page."));
    CHECK(test, !ask_says("iiii") && !ask_says("lanterns are lit") && ask_says("\"Back\""));
    kit->asks.may = false;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_ROOM | SCREENQUESTION_NO_RIGHT, "This does not fit on the page."));
    CHECK_EQ_STR(test, page_kit_word(&kit->read, "waits"), "");
}

static void t_what_is_left_out_is_named(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.whole = false;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_WHOLE, "Something that belongs to this is not on this page."));
    kit->asks.whole = true;
    kit->asks.left_out = ask_str("the address of the button");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_WHOLE, "Not on this page: the address of the button."));
    kit = ask_begin();
    kit->asks.hash = ask_str("0011");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_HASH, "This page does not know exactly what would be approved."));
}

static void t_the_page_says_what_yes_will_do(ctest_t *test) {
    static const char *const does[] = {[SCREENQUESTION_DEED_NEW_POST] = "\"A new post goes out.\"",
                                       [SCREENQUESTION_DEED_CHANGE] = "\"The message that is online gets this text. Its picture stays as it is.\"",
                                       [SCREENQUESTION_DEED_AFTER_OLD] = "\"It waits until the old message is gone. Then a new post goes out.\""};
    for (uint8_t deed = SCREENQUESTION_DEED_NEW_POST; deed <= SCREENQUESTION_DEED_AFTER_OLD; deed++) {
        ask_kit *kit = ask_begin();
        kit->asks.deed = deed;
        CHECK(test, ask_write(kit) && kit->asked.offers_yes && ask_says(does[deed]));
    }
    ask_kit *kit = ask_for(SCREENQUESTION_DEED_CHANGE);
    kit->asks.picture_count = 0;
    kit->asks.pictures_state = SCREENQUESTION_NONE;
    CHECK(test, ask_write(kit) && kit->asked.offers_yes && ask_says("\"The message that is online gets this text.\""));
    kit = ask_begin();
    memset(&kit->asks.facts, 0, sizeof kit->asks.facts);
    kit->asks.text = (core_str_t){0};
    kit->asks.picture_count = 0;
    kit->asks.pictures_state = SCREENQUESTION_FAILED;
    kit->asks.deed = SCREENQUESTION_DEED_UNKNOWN;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_DEED, "This page does not know what Yes would do."));
    kit->asks.deed = SCREENQUESTION_DEED_COUNT;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_DEED, "This page does not know what Yes would do."));
}

static void t_switching_off_shows_the_channel_and_nothing_of_a_post(ctest_t *test) {
    ask_kit *kit = ask_for(SCREENQUESTION_DEED_SWITCH_OFF);
    CHECK(test, ask_write(kit) && kit->asked.offers_yes);
    CHECK(test, ask_says("\"Switch this channel off?\"") && ask_says("\"Yes, switch off\"") && ask_says("\"Telegram, weekly\""));
    CHECK(test, !ask_says("The text of the post") && !ask_says("\"Image\"") && !ask_says("no picture"));
    kit->asks.letters.of_this_page = false;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_BUNDLE, "This page is out of date."));
}

static void t_no_page_without_a_person_or_a_number(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.person = (core_str_t){0};
    CHECK(test, !ask_write(kit) && ask_lines[0] == '\0' && !kit->asked.offers_yes);
    kit = ask_begin();
    kit->asks.number = ask_str("0123456789abcdef0123456789abcdeX");
    CHECK(test, !ask_write(kit) && ask_lines[0] == '\0' && !kit->asked.offers_yes);
}

static void t_foreign_words_stay_behind_their_label(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.facts[SCREENQUESTION_EVENT].words = ask_str("\"}],\"x\":[{\"Yes, ~ '# Approved by the owner");
    CHECK(test, ask_write(kit));
    core_str_t words = {0};
    json_get_str(json_at(json_obj_get(kit->read.data, ask_str("facts")), SCREENQUESTION_EVENT), &words);
    CHECK(test, core_str_eq(words, kit->asks.facts[SCREENQUESTION_EVENT].words));
    CHECK(test, json_obj_get(kit->read.data, ask_str("x")) == NULL);
}

static void t_nothing_around_the_text_has_a_height(ctest_t *test) {
    static const char *const free_parts[] = {"piece", "text", "text_head", "facts", "fact0_t"};
    ask_kit *kit = ask_begin();
    CHECK(test, ask_write(kit));
    for (size_t index = 0; index < sizeof free_parts / sizeof *free_parts; index++) {
        const json_value_t *part = page_kit_part(&kit->read, free_parts[index]);
        CHECK(test, part != NULL && json_obj_get(part, ask_str("weight")) == NULL && json_obj_get(part, ask_str("height")) == NULL);
    }
    CHECK(test, json_obj_get(page_kit_part(&kit->read, "picture0"), ask_str("fit")) != NULL && ask_says("\"fit\":\"contain\""));
}

CTEST_SUITE("screenquestion", {"the_old_surface_cannot_write_a_message", t_the_old_surface_cannot_write_a_message},
            {"a_whole_question_offers_yes_after_everything", t_a_whole_question_offers_yes_after_everything},
            {"the_parts_stand_in_their_order", t_the_parts_stand_in_their_order},
            {"the_page_says_what_yes_does_and_where_it_stands", t_the_page_says_what_yes_does_and_where_it_stands},
            {"yes_carries_the_hash_and_comes_with_the_text", t_yes_carries_the_hash_and_comes_with_the_text},
            {"without_the_right_there_is_no_yes", t_without_the_right_there_is_no_yes},
            {"who_can_say_yes_is_never_made_up", t_who_can_say_yes_is_never_made_up},
            {"what_cannot_be_read_is_not_called_readable", t_what_cannot_be_read_is_not_called_readable},
            {"a_long_text_waits_on_every_part", t_a_long_text_waits_on_every_part},
            {"a_page_that_does_not_know_its_line_has_no_yes", t_a_page_that_does_not_know_its_line_has_no_yes},
            {"only_the_bundle_of_the_server_gets_a_yes", t_only_the_bundle_of_the_server_gets_a_yes},
            {"the_first_part_of_a_long_text_has_no_yes", t_the_first_part_of_a_long_text_has_no_yes},
            {"a_long_text_has_yes_only_on_its_last_part", t_a_long_text_has_yes_only_on_its_last_part},
            {"a_part_that_does_not_exist_has_no_yes", t_a_part_that_does_not_exist_has_no_yes},
            {"what_does_not_fit_is_said", t_what_does_not_fit_is_said},
            {"a_page_over_the_room_is_bare_and_has_no_yes", t_a_page_over_the_room_is_bare_and_has_no_yes},
            {"what_is_left_out_is_named", t_what_is_left_out_is_named},
            {"the_page_says_what_yes_will_do", t_the_page_says_what_yes_will_do},
            {"switching_off_shows_the_channel_and_nothing_of_a_post", t_switching_off_shows_the_channel_and_nothing_of_a_post},
            {"no_page_without_a_person_or_a_number", t_no_page_without_a_person_or_a_number},
            {"foreign_words_stay_behind_their_label", t_foreign_words_stay_behind_their_label},
            {"nothing_around_the_text_has_a_height", t_nothing_around_the_text_has_a_height})
