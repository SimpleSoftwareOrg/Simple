#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_collect_knowhow.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_know_stage.h"
#include "ctest/ctest.h"
#include "lib/view/screenweight/screenweight.h"

enum { KNOW_KEPT_BYTES = 65536, KNOW_THING_BYTES = 33, KNOW_LINES = 200, KNOW_VISITS = 12, KNOW_LONG = 300, KNOW_WORDS_BYTES = 40 };

static const char know_lost[] = "There is no such page for you.";
static char know_kept[KNOW_KEPT_BYTES];
static char know_body[KNOW_KEPT_BYTES];
static char know_thing[KNOW_THING_BYTES];
static face_day_scratch know_scratch;

static face_day_kit *know_kit(const char *block, const char *thing, uint32_t person) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->thing = thing;
    kit->person = (may_person){.person = person, .flags = person == KNOW_STAGE_OWNER ? MAY_IS_ACTIVE | MAY_IS_OWNER : MAY_IS_ACTIVE};
    return kit;
}

static bool know_run(face_day_kit *kit) {
    return face_day_kit_run(kit) && face_day_kit_sound(kit) && !face_day_kit_says("could not be read");
}

static bool know_shows(const char *block, const char *thing, uint32_t person) {
    face_day_kit *kit = know_kit(block, thing, person);
    return face_know_stage_begin(kit->stage, INVENTED_SHORT) && know_run(kit);
}

static bool know_says_all(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!face_day_kit_says(words[index])) return false;
    }
    return true;
}

static bool know_says_any(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (face_day_kit_says(words[index])) return true;
    }
    return false;
}

static void t_a_person_sees_the_articles_for_them_and_no_trace_of_others(ctest_t *test) {
    static const char *const seen[] = {"\"title\":\"Venue handbook and Cyrillic guide\"", "\"to_article\":\"/knowhow/105\""};
    static const char *const unread[] = {"/knowhow/101", "/knowhow/102"};
    static const char *const hidden[] = {"MARKED_OWNERS", "/knowhow/103", "\"owners_only\":true", "Old door checklist"};
    CHECK(test, know_shows("articles", "", KNOW_STAGE_STAFF));
    CHECK(test, know_says_all(seen, 2) && !know_says_any(unread, 2) && !know_says_any(hidden, 4));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 1);
    CHECK(test, know_shows("articles", "", KNOW_STAGE_OWNER));
    CHECK(test, know_says_all(hidden, 3) && !know_says_any(&hidden[3], 1) && !know_says_any(unread, 2));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 2);
}

static bool know_unread_are(face_day_kit *kit, bool closing, bool barrel) {
    if (!know_run(kit)) return false;
    return face_day_kit_says("/knowhow/101") == closing && face_day_kit_says("/knowhow/102") == barrel && !face_day_kit_says("/knowhow/105");
}

static void t_what_must_be_read_leaves_the_list_once_it_is_confirmed(ctest_t *test) {
    face_day_kit *kit = know_kit("must_read", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && know_unread_are(kit, true, true));
    CHECK(test, face_day_kit_says("An article stays here until you have said that you read it.") && !face_day_kit_says("\"_seen\":[]"));
    CHECK(test, face_know_stage_read(INVENTED_ART_CLOSING, KNOW_STAGE_STAFF) && know_unread_are(kit, false, true));
    CHECK(test, face_know_stage_read(INVENTED_ART_BARREL, KNOW_STAGE_STAFF) && know_unread_are(kit, false, false));
    CHECK(test, face_day_kit_says("\"_seen\":[]"));
}

static void t_one_persons_reading_does_not_count_for_another(ctest_t *test) {
    CHECK(test, know_shows("must_read", "", KNOW_STAGE_READ));
    CHECK(test, !face_day_kit_says("/knowhow/101") && face_day_kit_says("/knowhow/102"));
    CHECK(test, know_shows("must_read", "", KNOW_STAGE_STAFF) && face_day_kit_says("/knowhow/101"));
}

static void t_an_article_shows_its_lines_and_how_to_confirm_it(ctest_t *test) {
    static const char *const seen[] = {"1. Clear glasses", "6. Lock cellar door", "Close every till and check the cellar before leaving.",
                                       "\"for_everyone\":true", "\"say_title\":\"Closing the bar\"", "\"version_number\":2",
                                       "\"confirm\":\"tell\""};
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = know_kit("article", "101", KNOW_STAGE_STAFF);
        kit->ask.wide = face_day_kit_widths[index];
        CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && know_run(kit));
        CHECK(test, know_says_all(seen, sizeof seen / sizeof seen[0]));
    }
    CHECK(test, know_shows("article", "101", KNOW_STAGE_READ) && !face_day_kit_says("\"confirm\":\"tell\""));
}

static void t_links_lead_only_to_what_the_person_may_read(ctest_t *test) {
    CHECK(test, know_shows("article", "102", KNOW_STAGE_STAFF) && face_day_kit_says("\"to_article\":\"/knowhow/101\""));
    CHECK(test, !face_day_kit_says("/knowhow/103") && !face_day_kit_says("/knowhow/104") && !face_day_kit_says("MARKED_OWNERS"));
    CHECK(test, know_shows("article", "102", KNOW_STAGE_OWNER) && face_day_kit_says("\"to_article\":\"/knowhow/103\"") && !face_day_kit_says("/knowhow/104"));
}

static void t_see_also_stands_once_and_only_above_links(ctest_t *test) {
    CHECK(test, know_shows("article", "102", KNOW_STAGE_OWNER));
    CHECK_EQ_U64(test, face_day_kit_count("\"links\":[{"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 2);
    CHECK(test, know_shows("article", "101", KNOW_STAGE_STAFF) && face_day_kit_says("\"links\":[]"));
}

static void t_the_list_of_what_must_be_read_does_not_say_it_again(ctest_t *test) {
    CHECK(test, know_shows("must_read", "", KNOW_STAGE_STAFF) && !face_day_kit_says("Required for"));
    CHECK(test, !face_day_kit_says("Must read"));
    CHECK(test, know_shows("articles", "", KNOW_STAGE_STAFF) && !face_day_kit_says("Must read"));
}

static void t_a_hidden_article_looks_like_one_that_does_not_exist(ctest_t *test) {
    static const char *const strangers[] = {"103", "0", "x", "105.", "105.0", "4294967296", "103.2"};
    CHECK(test, know_shows("article", "999", KNOW_STAGE_STAFF) && face_day_kit_says(know_lost));
    (void)snprintf(know_kept, sizeof know_kept, "%s", face_day_kit_lines());
    for (size_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        CHECK(test, know_shows("article", strangers[index], KNOW_STAGE_STAFF));
        CHECK_EQ_STR(test, face_day_kit_lines(), know_kept);
    }
    CHECK(test, know_shows("article", "103", KNOW_STAGE_OWNER) && !face_day_kit_says(know_lost) && face_day_kit_says("MARKED_OWNERS"));
}

static void t_an_archived_article_says_so_and_asks_nothing(ctest_t *test) {
    face_day_kit *kit = know_kit("article", "101", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && face_know_stage_archive(INVENTED_ART_CLOSING) && know_run(kit));
    CHECK(test, face_day_kit_says("\"archived\":true") && !face_day_kit_says("\"confirm\":\"tell\""));
    kit = know_kit("must_read", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && face_know_stage_archive(INVENTED_ART_CLOSING) && know_run(kit));
    CHECK(test, !face_day_kit_says("/knowhow/101"));
}

static bool know_write_long(void) {
    size_t used = 0;
    for (uint32_t line = 0; line < KNOW_LINES; line++) {
        int written = snprintf(know_body + used, sizeof know_body - used, "Line %03u of the long manual, to the end.\n", (unsigned)line);
        if (written <= 0) return false;
        used += (size_t)written;
    }
    return face_know_stage_article(KNOW_LONG, "Long manual", know_body);
}

static bool know_follow(void) {
    static const char next[] = "\"to_next\":\"/knowhow/";
    const char *open = strstr(face_day_kit_lines(), next);
    if (open == NULL) return false;
    open += sizeof next - 1;
    size_t bytes = strcspn(open, "\"");
    if (bytes >= sizeof know_thing) return false;
    memcpy(know_thing, open, bytes);
    know_thing[bytes] = 0;
    return true;
}

static uint32_t know_lines_from(uint32_t first) {
    char words[KNOW_WORDS_BYTES];
    uint32_t line = first;
    for (; line < KNOW_LINES; line++) {
        (void)snprintf(words, sizeof words, "\"Line %03u of the long manual", (unsigned)line);
        if (face_day_kit_count(words) != 1) break;
    }
    return line;
}

static void t_a_long_article_can_be_read_to_its_end(ctest_t *test) {
    face_day_kit *kit = know_kit("article", know_thing, KNOW_STAGE_STAFF);
    uint32_t line = 0;
    uint32_t visits = 0;
    (void)snprintf(know_thing, sizeof know_thing, "%u", (unsigned)KNOW_LONG);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY) && know_write_long());
    for (bool more = true; more && visits < KNOW_VISITS; visits++) {
        CHECK(test, know_run(kit));
        CHECK_EQ_U64(test, face_day_kit_says("\"to_start\":\"/knowhow/"), visits > 0);
        uint32_t next = know_lines_from(line);
        CHECK(test, next > line);
        line = next;
        more = know_follow();
    }
    CHECK_EQ_U64(test, line, KNOW_LINES);
    CHECK(test, visits > 1 && visits < KNOW_VISITS);
}

static void t_only_the_last_page_of_a_long_article_has_the_button(ctest_t *test) {
    face_day_kit *kit = know_kit("article", know_thing, KNOW_STAGE_STAFF);
    uint32_t visits = 0;
    (void)snprintf(know_thing, sizeof know_thing, "%u", (unsigned)KNOW_LONG);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY) && know_write_long());
    kit->may_press = true;
    for (bool more = true; more && visits < KNOW_VISITS; visits++) {
        CHECK(test, know_run(kit));
        more = know_follow();
        CHECK_EQ_U64(test, face_day_kit_says("\"to_confirm\":true"), !more);
        CHECK_EQ_U64(test, face_day_kit_says("\"confirm\":\"open\""), !more);
        CHECK(test, !face_day_kit_says("\"confirm\":\"tell\"") && !face_day_kit_says("\"confirm\":\"again\""));
    }
    CHECK(test, visits > 1 && visits < KNOW_VISITS);
}

static void t_an_empty_know_how_is_calm(ctest_t *test) {
    face_day_kit *kit = know_kit("articles", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY) && know_run(kit) && face_day_kit_says("No article is written yet."));
    kit = know_kit("article", "101", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY) && know_run(kit) && face_day_kit_says(know_lost));
}

static void t_a_full_list_goes_on(ctest_t *test) {
    face_day_kit *kit = know_kit("articles", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_FULL) && know_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 40);
    CHECK(test, !face_day_kit_says("/knowhow/101\""));
    kit->ask.address = core_str_from_cstr("/?after=b1.102");
    CHECK(test, know_run(kit) && face_day_kit_says("/knowhow/101\"") && !face_day_kit_says("/knowhow/102\""));
}

static void t_long_and_hostile_words_stay_words(ctest_t *test) {
    static const char *const blocks[] = {"articles", "must_read", "article"};
    static const invented_words words[] = {INVENTED_LONG, INVENTED_HOSTILE};
    for (uint32_t index = 0; index < 6; index++) {
        face_day_kit *kit = know_kit(blocks[index % 3], "105", KNOW_STAGE_STAFF);
        CHECK(test, face_know_stage_begin(kit->stage, words[index / 3]) && know_run(kit));
        CHECK(test, face_day_kit_count("\"title\":") > 0);
    }
}

static void t_a_text_that_is_lost_is_said(ctest_t *test) {
    face_day_kit *kit = know_kit("article", "101", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT));
    face_know_stage_lose_text(INVENTED_ART_CLOSING);
    const face_day_from from = {.context = kit->stage, .state = face_day_stage_state, .scratch = &know_scratch};
    const face_day_ask ask = {.person = KNOW_STAGE_STAFF, .after = core_str_from_cstr("101")};
    CHECK(test, know_run(kit));
    CHECK(test, core_str_eq(face_knowhow_title(&from, &ask), core_str_from_cstr("(text not available)")));
}

static void t_a_removed_and_an_unknown_person_read_nothing(ctest_t *test) {
    static const uint32_t people[] = {KNOW_STAGE_REMOVED, KNOW_STAGE_UNKNOWN};
    static const char *const blocks[] = {"articles", "must_read", "article"};
    for (uint32_t index = 0; index < 6; index++) {
        face_day_kit *kit = know_kit(blocks[index % 3], "101", people[index / 3]);
        CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("could not be read") && !face_day_kit_says("Closing the bar") && !face_day_kit_says("/knowhow/1"));
    }
}

static bool know_run_press(uint32_t person) {
    face_day_kit *kit = know_kit("article", "101", person);
    kit->may_press = true;
    return face_know_stage_begin(kit->stage, INVENTED_SHORT) && know_run(kit);
}

static void t_an_article_shows_the_read_button_only_when_allowed(ctest_t *test) {
    CHECK(test, know_run_press(KNOW_STAGE_STAFF));
    CHECK(test, face_day_kit_says("\"confirm\":\"asked\""));
    CHECK(test, face_day_kit_says("\"_press\"") && face_day_kit_says("\"tap\":\"knowhow.read\"") && face_day_kit_says("\"to_confirm\":true"));
    CHECK(test, !face_day_kit_says("\"confirm\":\"tell\""));
}

static void t_a_read_article_says_done(ctest_t *test) {
    CHECK(test, know_run_press(KNOW_STAGE_READ));
    CHECK(test, face_day_kit_says("\"confirm\":\"read\"") && face_day_kit_says("\"to_confirm\":false"));
}

static void t_nothing_to_read_leaves_no_card_and_no_headline(ctest_t *test) {
    face_day_kit *kit = know_kit("must_read", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT));
    CHECK(test, face_know_stage_read(INVENTED_ART_CLOSING, KNOW_STAGE_STAFF));
    CHECK(test, face_know_stage_read(INVENTED_ART_BARREL, KNOW_STAGE_STAFF));
    CHECK(test, know_run(kit) && face_day_kit_says("\"_seen\":[]"));
    CHECK(test, !face_day_kit_says("\"to_read_count\":"));
}

static void t_a_failed_read_is_never_calm(ctest_t *test) {
    face_day_kit *kit = know_kit("must_read", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT));
    kit->stage->without = "knowhow.book";
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("could not be read"));
    CHECK(test, !face_day_kit_says("\"to_read_count\":") && !face_day_kit_says("You have read everything"));
    kit->stage->without = "";
}

static void know_check_articles_next(ctest_t *test) {
    face_day_kit *kit = know_kit("articles", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_FULL));
    CHECK(test, know_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 40);
    kit->ask.address = core_str_from_cstr("/?after=b1.102");
    CHECK(test, know_run(kit));
    CHECK(test, face_day_kit_says("/knowhow/101\""));
    CHECK(test, !face_day_kit_says("/knowhow/102\""));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 1);
}

static void t_the_headline_takes_the_count_and_not_the_rows(ctest_t *test) {
    static const char count[] = "{\"@call\":\"juiLargest\",\"args\":{\"values\":{\"@path\":\"/unread/rows\"},\"field\":\"to_read_count\"}}";
    const screenfile_block *found = face_day_kit_read("must_read", SCREENFILE_WIDE);
    CHECK(test, found != NULL && strstr(found->drawn.document, count) != NULL);
    CHECK(test, found != NULL && strstr(found->drawn.document, "juiCount") == NULL);
}

static void t_forty_one_to_read_are_all_counted(ctest_t *test) {
    face_day_kit *kit = know_kit("must_read", "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_FULL));
    for (uint32_t article = 101; article <= 141; article++) CHECK(test, face_know_stage_require_all(article));
    CHECK(test, know_run(kit));
    CHECK(test, face_day_kit_count("\"to_read_count\":41") == 40);
    CHECK_EQ_U64(test, face_day_kit_count("\"to_article\":\"/knowhow/"), 40);
    know_check_articles_next(test);
}

static void know_check_empty_cards(ctest_t *test) {
    face_day_kit *kit = know_kit("article", "301", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY));
    CHECK(test, face_know_stage_set_plain_empty(301));
    CHECK(test, know_run(kit));
    CHECK(test, face_day_kit_says("\"text\":[]"));
    CHECK(test, face_day_kit_says("\"links\":[]"));
    CHECK(test, face_day_kit_says("\"confirm\":\"none\""));
}

static void t_an_article_without_text_or_links_draws_no_empty_card(ctest_t *test) {
    know_check_empty_cards(test);
    face_day_kit *kit = know_kit("article", "101", KNOW_STAGE_STAFF);
    kit->may_press = true;
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT));
    CHECK(test, know_run(kit));
    CHECK(test, face_day_kit_says("\"confirm\":\"asked\""));
}

static void know_check_list_long_title(ctest_t *test, const char *block, const char *long_title, bool required) {
    face_day_kit *kit = know_kit(block, "", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY));
    CHECK(test, face_know_stage_article(302, long_title, "Body line."));
    if (required) CHECK(test, face_know_stage_require_all(302));
    CHECK(test, know_run(kit));
    CHECK(test, face_day_kit_says(long_title));
}

static void t_a_title_of_70_letters_stays_whole(ctest_t *test) {
    static const char long_title[] = "Closing procedure for the upstairs lounge after a late Friday evening.";
    CHECK_EQ_U64(test, strlen(long_title), 70);
    face_day_kit *kit = know_kit("article", "302", KNOW_STAGE_STAFF);
    CHECK(test, face_know_stage_begin(kit->stage, INVENTED_EMPTY));
    CHECK(test, face_know_stage_article(302, long_title, "Body line."));
    CHECK(test, know_run(kit));
    const face_day_from from = {.context = kit->stage, .state = face_day_stage_state, .scratch = &know_scratch};
    const face_day_ask ask = {.person = KNOW_STAGE_STAFF, .after = core_str_from_cstr("302")};
    CHECK(test, core_str_eq(face_knowhow_title(&from, &ask), core_str_from_cstr(long_title)));
    know_check_list_long_title(test, "articles", long_title, false);
    know_check_list_long_title(test, "must_read", long_title, true);
}

static void t_widths_and_button_action_stay_exact(ctest_t *test) {
    static const char want_action[] =
        "\"action\":{\"event\":{\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},"
        "\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"},\"named\":true}}}";
    static const uint32_t widths[2] = {390, 1200};
    static const uint32_t people[2] = {KNOW_STAGE_STAFF, KNOW_STAGE_OWNER};
    const screenfile_block *found = face_day_kit_read("article", SCREENFILE_WIDE);
    CHECK(test, found != NULL && strstr(found->drawn.document, want_action) != NULL);
    for (uint32_t wide_idx = 0; wide_idx < 2; wide_idx++) {
        for (uint32_t who_idx = 0; who_idx < 2; who_idx++) {
            face_day_kit *kit = know_kit("article", "101", people[who_idx]);
            kit->ask.wide = widths[wide_idx];
            kit->may_press = true;
            CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && know_run(kit));
            kit = know_kit("articles", "", people[who_idx]);
            kit->ask.wide = widths[wide_idx];
            CHECK(test, face_know_stage_begin(kit->stage, INVENTED_SHORT) && know_run(kit));
        }
    }
}

static bool know_article_checked(core_arena_t *arena, screendoc *doc) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[262144];
    static char reasons[SCREENDOC_REASONS_BYTES];
    core_buf_t out;
    const screenfile_block *found = face_day_kit_read("article", SCREENFILE_WIDE);
    if (found == NULL || !core_arena_init(arena, bytes, sizeof bytes) || !core_buf_init(&out, reasons, sizeof reasons)) return false;
    const screendoc_input input = {.text = core_str_from_cstr(found->drawn.document), .screen = core_str_from_cstr("article"),
                                   .rules = &club_documents, .arena = arena};
    return screendoc_check(doc, &input, &out);
}

static bool know_article_weighed(const screendoc *doc, screenweight *weight) {
    for (uint32_t part = 0; part < doc->part_count; part++) {
        if (!screenweight_add(weight, doc->parts[part].value)) return false;
    }
    return true;
}

static void t_the_article_block_fits_a_page(ctest_t *test) {
    static const char sample[] = "{\"article\":{\"none\":[],\"rows\":[{\"text\":[{},{},{}],\"links\":[{},{}]}]}}";
    static screendoc doc;
    core_arena_t arena;
    screenweight weight = {0};
    const json_value_t *data = NULL;
    CHECK(test, know_article_checked(&arena, &doc) && know_article_weighed(&doc, &weight));
    CHECK(test, json_parse(&arena, core_str_from_cstr(sample), NULL, (json_output_t){&data, NULL}) == JSON_OK);
    const screendoc_feed feed = {.data = data, .rows = {1}};
    CHECK(test, doc.part_count <= SCREENFRAME_ROOM_COMPONENTS && weight.kept <= SCREENFRAME_ROOM_KEPT);
    CHECK(test, screendoc_drawn(&doc, &feed) <= SCREENDOC_DRAWN_MAX);
}

CTEST_SUITE("face_know_blocks",
            {"nothing_to_read_leaves_no_card_and_no_headline", t_nothing_to_read_leaves_no_card_and_no_headline},
            {"a_failed_read_is_never_calm", t_a_failed_read_is_never_calm},
            {"the_headline_takes_the_count_and_not_the_rows", t_the_headline_takes_the_count_and_not_the_rows},
            {"forty_one_to_read_are_all_counted", t_forty_one_to_read_are_all_counted},
            {"an_article_without_text_or_links_draws_no_empty_card", t_an_article_without_text_or_links_draws_no_empty_card},
            {"a_title_of_70_letters_stays_whole", t_a_title_of_70_letters_stays_whole},
            {"widths_and_button_action_stay_exact", t_widths_and_button_action_stay_exact},
            {"the_article_block_fits_a_page", t_the_article_block_fits_a_page},
            {"a_read_article_says_done", t_a_read_article_says_done},
            {"an_article_shows_the_read_button_only_when_allowed", t_an_article_shows_the_read_button_only_when_allowed},
            {"a_person_sees_the_articles_for_them_and_no_trace_of_others", t_a_person_sees_the_articles_for_them_and_no_trace_of_others},
            {"what_must_be_read_leaves_the_list_once_it_is_confirmed", t_what_must_be_read_leaves_the_list_once_it_is_confirmed},
            {"one_persons_reading_does_not_count_for_another", t_one_persons_reading_does_not_count_for_another},
            {"an_article_shows_its_lines_and_how_to_confirm_it", t_an_article_shows_its_lines_and_how_to_confirm_it},
            {"see_also_stands_once_and_only_above_links", t_see_also_stands_once_and_only_above_links},
            {"the_list_of_what_must_be_read_does_not_say_it_again", t_the_list_of_what_must_be_read_does_not_say_it_again},
            {"links_lead_only_to_what_the_person_may_read", t_links_lead_only_to_what_the_person_may_read},
            {"a_hidden_article_looks_like_one_that_does_not_exist", t_a_hidden_article_looks_like_one_that_does_not_exist},
            {"an_archived_article_says_so_and_asks_nothing", t_an_archived_article_says_so_and_asks_nothing},
            {"a_long_article_can_be_read_to_its_end", t_a_long_article_can_be_read_to_its_end},
            {"only_the_last_page_of_a_long_article_has_the_button", t_only_the_last_page_of_a_long_article_has_the_button},
            {"an_empty_know_how_is_calm", t_an_empty_know_how_is_calm},
            {"a_full_list_goes_on", t_a_full_list_goes_on},
            {"long_and_hostile_words_stay_words", t_long_and_hostile_words_stay_words},
            {"a_text_that_is_lost_is_said", t_a_text_that_is_lost_is_said},
            {"a_removed_and_an_unknown_person_read_nothing", t_a_removed_and_an_unknown_person_read_nothing})
