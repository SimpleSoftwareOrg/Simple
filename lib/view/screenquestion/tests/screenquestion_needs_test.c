#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenquestion/tests/screenquestion_kit.h"

static void t_the_table_names_what_every_action_needs(ctest_t *test) {
    static const uint32_t post[] = {SCREENQUESTION_GOES_TO, SCREENQUESTION_GOES_OUT, SCREENQUESTION_EVENT, SCREENQUESTION_DAY,     SCREENQUESTION_STARTS,
                                    SCREENQUESTION_PRICES,  SCREENQUESTION_BUTTON,   SCREENQUESTION_TEXT,  SCREENQUESTION_PICTURES};
    uint32_t all = 0;
    for (size_t index = 0; index < sizeof post / sizeof *post; index++) all |= 1U << post[index];
    CHECK_EQ_U64(test, screenquestion_needs(SCREENQUESTION_DEED_NEW_POST), all);
    CHECK_EQ_U64(test, screenquestion_needs(SCREENQUESTION_DEED_CHANGE), all);
    CHECK_EQ_U64(test, screenquestion_needs(SCREENQUESTION_DEED_AFTER_OLD), all);
    CHECK_EQ_U64(test, screenquestion_needs(SCREENQUESTION_DEED_SWITCH_OFF), 1U << SCREENQUESTION_CHANNEL);
    CHECK_EQ_U64(test, screenquestion_needs(SCREENQUESTION_DEED_UNKNOWN), 0);
    CHECK_EQ_U64(test, screenquestion_needs(SCREENQUESTION_DEED_COUNT), 0);
}

static void t_nothing_needed_may_be_left_out(ctest_t *test) {
    for (uint8_t deed = SCREENQUESTION_DEED_NEW_POST; deed < SCREENQUESTION_DEED_COUNT; deed++) {
        ask_kit *kit = ask_for(deed);
        CHECK(test, ask_write(kit) && kit->asked.offers_yes && ask_has_yes());
        for (uint32_t item = 0; item < SCREENQUESTION_ITEMS; item++) {
            if (!ask_needs_item(deed, item)) continue;
            kit = ask_for(deed);
            ask_leave_out(kit, item);
            CHECK(test, ask_silent(kit));
        }
    }
}

static void t_nothing_needed_may_be_blank(ctest_t *test) {
    static const char *const blank[] = {"", " ", "\n", "\xC2\xA0", "\xE3\x80\x80", "\xE2\x80\x83", "\xE2\x80\x8B", "\t", " \xC2\xA0\n "};
    for (uint32_t place = 0; place < ASK_PLACES; place++) {
        uint8_t deed = (place / SCREENQUESTION_ITEMS) & UINT8_MAX;
        uint32_t item = place % SCREENQUESTION_ITEMS;
        for (size_t index = 0; ask_needs_item(deed, item) && index < sizeof blank / sizeof *blank; index++) {
            ask_kit *kit = ask_for(deed);
            ask_set(kit, item, blank[index]);
            CHECK(test, ask_silent(kit));
        }
    }
}

static void t_what_the_page_does_not_show_may_not_be_given(ctest_t *test) {
    for (uint32_t place = 0; place < ASK_PLACES; place++) {
        uint8_t deed = (place / SCREENQUESTION_ITEMS) & UINT8_MAX;
        uint32_t item = place % SCREENQUESTION_ITEMS;
        if (deed == SCREENQUESTION_DEED_UNKNOWN || ask_needs_item(deed, item)) continue;
        ask_kit *kit = ask_for(deed);
        ask_set(kit, item, item == SCREENQUESTION_PICTURES ? ask_picture : "Lantern Night");
        CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_DEED, "something that does not belong to this question"));
        ask_leave_out(kit, item);
        CHECK(test, ask_write(kit) && kit->asked.offers_yes);
    }
}

static void t_only_prices_button_and_picture_may_be_none(ctest_t *test) {
    for (uint32_t item = 0; item < SCREENQUESTION_FACTS_MAX; item++) {
        bool may = item == SCREENQUESTION_PRICES || item == SCREENQUESTION_BUTTON;
        ask_kit *kit = ask_for(item == SCREENQUESTION_CHANNEL ? SCREENQUESTION_DEED_SWITCH_OFF : SCREENQUESTION_DEED_NEW_POST);
        kit->asks.facts[item] = (screenquestion_fact){.state = SCREENQUESTION_NONE};
        CHECK(test, may ? ask_write(kit) && kit->asked.offers_yes : ask_silent(kit));
    }
    ask_kit *kit = ask_begin();
    kit->asks.picture_count = 0;
    kit->asks.pictures_state = SCREENQUESTION_NONE;
    CHECK(test, ask_write(kit) && kit->asked.offers_yes && ask_says("\"This post has no picture.\""));
}

static void t_every_needed_fact_stands_on_the_page(ctest_t *test) {
    static const char *const parts[] = {"fact0_t", "fact1_t", "fact2_t", "fact3_t", "fact4_t", "fact5_t", "fact6_t", "fact7_t"};
    for (uint32_t place = SCREENQUESTION_FACTS_MAX; place < ASK_FACT_PLACES; place++) {
        uint8_t deed = (place / SCREENQUESTION_FACTS_MAX) & UINT8_MAX;
        uint32_t item = place % SCREENQUESTION_FACTS_MAX;
        ask_kit *kit = ask_for(deed);
        core_str_t words = {0};
        CHECK(test, ask_write(kit) && (page_kit_part(&kit->read, parts[item]) != NULL) == ask_needs_item(deed, item));
        json_get_str(json_at(json_obj_get(kit->read.data, ask_str("facts")), item), &words);
        CHECK(test, core_str_eq(words, ask_str(ask_needs_item(deed, item) ? ask_facts[item] : "")));
    }
}

static void t_names_follow_the_rule_of_the_text(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.person = ask_str("Ash\xE2\x80\xAE");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_HIDDEN, "There are hidden signs in your name."));
    kit = ask_begin();
    kit->asks.may = false;
    kit->asks.approvers = ask_str("Ash\xE2\x80\xAE and Linden");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT, "You can read it here, but not approve it."));
    CHECK(test, !ask_says("\xE2\x80\xAE"));
    kit->asks.approvers = ask_str("Ash\nLinden");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_RIGHT, "You can read it here, but not approve it."));
    kit = ask_begin();
    kit->asks.left_out = ask_str("a \xE2\x80\xAE thing");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_WHOLE, "Something that belongs to this is not on this page."));
}

static void t_a_fact_or_a_warning_is_one_line(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.facts[SCREENQUESTION_EVENT] = ask_there("Lantern Night\nPrices: 5");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_SIGNS, "There is more than one line in Event."));
    kit = ask_begin();
    kit->warnings[0] = ask_str("Look twice.\nAll is well.");
    kit->asks.warning_count = 1;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_SIGNS, "There is more than one line in a warning."));
    kit->warnings[0] = ask_str(" \xC2\xA0");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_FACT, "A warning could not be read just now.") && ask_says("\"text\":\"A warning"));
}

static void t_nobody_is_sent_to_approve_what_nobody_knows(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.text = ask_str("Co\xE2\x80\x8Bme");
    CHECK(test, ask_silent(kit) && ask_says("Ask Claude to look at it.") && !ask_says("Approve it in Claude."));
    kit->asks.text = ask_str("Come \xF0\x9F\x8E\x89");
    CHECK(test, ask_silent(kit) && ask_says("Approve it in Claude.") && !ask_says("look at it"));
    kit = ask_begin();
    kit->asks.hash = ask_str("0011");
    CHECK(test, ask_silent(kit) && ask_says("Ask Claude to look at it."));
}

static void t_a_fact_that_was_not_read_is_never_a_missing_one(ctest_t *test) {
    ask_kit *kit = ask_begin();
    screenquestion_fact *prices = &kit->asks.facts[SCREENQUESTION_PRICES];
    *prices = (screenquestion_fact){.state = SCREENQUESTION_NONE};
    CHECK(test, ask_write(kit) && kit->asked.offers_yes && ask_says("\"no prices in the calendar\""));
    prices->words = ask_str("20");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_FACT, "Prices could not be read just now."));
    CHECK(test, ask_says("\"could not be read\"") && !ask_says("no prices") && ask_says("Ask Claude to look at it."));
    *prices = (screenquestion_fact){.words = ask_str("20"), .state = SCREENQUESTION_THERE + 1};
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_FACT, "Prices could not be read just now."));
}

static void t_a_picture_that_is_not_shown_takes_yes_away(ctest_t *test) {
    ask_kit *kit = ask_begin();
    const char *said = "This post has a picture that cannot be shown here.";
    kit->asks.pictures_state = SCREENQUESTION_FAILED;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_PICTURE, said));
    CHECK(test, !ask_says("\"Image\""));
    kit->asks.pictures_state = SCREENQUESTION_NONE;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_PICTURE, said));
    kit->asks.picture_count = 0;
    CHECK(test, ask_write(kit) && kit->asked.offers_yes);
    kit->asks.pictures_state = SCREENQUESTION_THERE;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_PICTURE, said));
}

static void t_a_picture_needs_its_proof(ctest_t *test) {
    static const char *const wrong[] = {
        "/screens/pictures/0123456789abcdef0123456789abcde/posters/night.webp",
        "/screens/pictures/0123456789abcdef0123456789abcdeg/posters/night.webp",
        "/screens/pictures/0123456789ABCDEF0123456789abcdef/posters/night.webp",
        "/screens/pictures/0123456789abcdef0123456789abcdef/",
        "/screens/pictures/0123456789abcdef0123456789abcdef-posters/night.webp",
        "/screens/pictures/0123456789abcdef0123456789abcdef/../night.webp",
        "/screens/pictures/0123456789abcdef0123456789abcdef/night.webp?x",
        "https://evil.example/0123456789abcdef0123456789abcdef/night.webp",
        "",
    };
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        ask_kit *kit = ask_begin();
        kit->pictures[1] = ask_str(wrong[index]);
        kit->asks.picture_count = 2;
        CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_PROOF, "The address of a picture is not one of ours."));
        CHECK(test, !ask_says("\"Image\""));
    }
}

static void t_a_post_without_text_is_not_approved(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.text = ask_str("");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_TEXT, "This post has no text."));
    kit->asks.text = ask_str(" \n ");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_TEXT, "This post has no text."));
}

static void t_a_sign_that_cannot_be_shown_is_told_with_its_place(ctest_t *test) {
    ask_kit *kit = ask_begin();
    kit->asks.text = ask_str("Come \xF0\x9F\x8E\x89");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_SIGNS, "There are signs in the text that cannot be shown here yet."));
    CHECK(test, ask_says("You cannot say yes on this page. Approve it in Claude.") && !ask_says("\"piece\""));
    kit = ask_begin();
    kit->asks.text = ask_str("Co\xE2\x80\x8Bme");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_HIDDEN, "There are hidden signs in the text."));
    kit = ask_begin();
    kit->asks.facts[SCREENQUESTION_EVENT].words = ask_str("Lan\xE2\x80\x8Btern");
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_HIDDEN, "There are hidden signs in Event."));
    kit = ask_begin();
    kit->warnings[0] = ask_str("Tab\there");
    kit->asks.warning_count = 1;
    CHECK(test, ask_refuses(kit, SCREENQUESTION_NO_SIGNS, "There are signs in a warning that cannot be shown here yet."));
}

CTEST_SUITE("screenquestion_needs", {"the_table_names_what_every_action_needs", t_the_table_names_what_every_action_needs},
            {"nothing_needed_may_be_left_out", t_nothing_needed_may_be_left_out},
            {"nothing_needed_may_be_blank", t_nothing_needed_may_be_blank},
            {"what_the_page_does_not_show_may_not_be_given", t_what_the_page_does_not_show_may_not_be_given},
            {"only_prices_button_and_picture_may_be_none", t_only_prices_button_and_picture_may_be_none},
            {"every_needed_fact_stands_on_the_page", t_every_needed_fact_stands_on_the_page},
            {"names_follow_the_rule_of_the_text", t_names_follow_the_rule_of_the_text},
            {"a_fact_or_a_warning_is_one_line", t_a_fact_or_a_warning_is_one_line},
            {"nobody_is_sent_to_approve_what_nobody_knows", t_nobody_is_sent_to_approve_what_nobody_knows},
            {"a_fact_that_was_not_read_is_never_a_missing_one", t_a_fact_that_was_not_read_is_never_a_missing_one},
            {"a_picture_that_is_not_shown_takes_yes_away", t_a_picture_that_is_not_shown_takes_yes_away},
            {"a_picture_needs_its_proof", t_a_picture_needs_its_proof},
            {"a_post_without_text_is_not_approved", t_a_post_without_text_is_not_approved},
            {"a_sign_that_cannot_be_shown_is_told_with_its_place", t_a_sign_that_cannot_be_shown_is_told_with_its_place})
