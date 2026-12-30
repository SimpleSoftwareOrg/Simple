#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_screens.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "systems/venue/people/people/people.h"

enum { HOLD_ADDRESS_BYTES = 160, HOLD_BODY_BYTES = 256, HOLD_CALL_BYTES = 2048, HOLD_DIGIT = 7 };

static const char hold_ended[] = "\"ended\":\"This try is not here any more, or it is not yours. You see what everybody has now.\"";
static const char hold_drop_1[] = "{\"tap\":\"screens.drop\",\"fields\":{\"number\":\"1\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
static const char hold_drop_2[] = "{\"tap\":\"screens.drop\",\"fields\":{\"number\":\"2\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
static const char hold_keep_1[] = "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"1\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
static const char hold_keep_2[] = "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"2\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
static const char hold_times[] = "{\"name\":\"shifts\",\"title\":\"Working times\",\"address\":\"/shifts\",\"need\":[\"basic\"],"
                                 "\"menu\":{\"place\":3,\"icon\":\"person\"},\"blocks\":[{\"block\":\"earlier_nights\"}]}";
static const char hold_later[] = "{\"name\":\"shifts\",\"title\":\"Later\",\"address\":\"/shifts\",\"need\":[\"basic\"],"
                                 "\"menu\":{\"place\":3,\"icon\":\"person\"},\"blocks\":[{\"block\":\"my_shifts\"}]}";
static const char hold_secret[] = "{\"name\":\"knowhow\",\"title\":\"Secret rules\",\"address\":\"/knowhow\",\"need\":[\"owner\"],"
                                  "\"menu\":{\"place\":5,\"icon\":\"help\"},\"blocks\":[{\"block\":\"articles\"}]}";
static const char hold_knowhow[] = "{\"name\":\"knowhow\",\"title\":\"Know-how\",\"address\":\"/knowhow\",\"need\":[\"owner\"],"
                                   "\"menu\":{\"place\":5,\"icon\":\"help\"},\"blocks\":[{\"block\":\"articles\"}]}";
static const char hold_stock[] = "{\"name\":\"shifts\",\"title\":\"Working times\",\"address\":\"/shifts\",\"need\":[\"stock 1\"],"
                                 "\"menu\":{\"place\":3,\"icon\":\"person\"},\"blocks\":[{\"block\":\"earlier_nights\"}]}";

static void *hold_state(uint16_t system, const char *name) {
    uint32_t bytes = 0;
    const unsigned char *state = hostsim_state(&clubd_kit_sim, system, name, &bytes);
    unsigned char *area = clubd_kit_sim.memory.host.area;
    return state == NULL ? NULL : area + (state - area);
}

static bool hold_tried_by(uint32_t number, uint32_t person) {
    screenbook_book *book = hold_state(CLUB_SCREENS, screenbook_state_name);
    for (uint32_t place = 0; book != NULL && place < SCREENBOOK_VERSIONS; place++) {
        if (book->versions[place].number != number) continue;
        book->versions[place].person = person;
        return true;
    }
    return false;
}

static people_owners *hold_owners(void) {
    people_owners *owners = hold_state(CLUB_VENUE, "people.owners");
    return owners != NULL && owners->count == 1 && owners->email[0][HOLD_DIGIT] == '1' ? owners : NULL;
}

static bool hold_asked(const char *press, const char *token) {
    return page_ask_send(press, token) == 200 && page_ask_read_number(page_ask_number);
}

static const char *hold_tried(bool tried) {
    return tried ? "tried" : keys_kit_reply;
}

static void t_a_title_writes_no_line_of_a_question(ctest_t *test) {
    static const char document[] = "{\"name\":\"to_order\",\"title\":\"To\\u202e order\\nOnly owners may open it.\\n\",\"address\":\"/to-order\","
                                   "\"need\":[\"basic\"],\"menu\":{\"place\":8,\"icon\":\"localBar\"},\"blocks\":[{\"block\":\"categories\"}]}";
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, hold_tried(page_screens_try("page", "to_order", document)), "tried");
    CHECK(test, hold_asked(hold_keep_1, "page01"));
    CHECK_EQ_STR(test, page_kit_says("[\"The page \\\"To order Only owners may open it.\\\" is new.\",\"Everybody on the list") ? "" : page_kit_reply, "");
    CHECK(test, hold_asked(hold_drop_1, "page01"));
    CHECK_EQ_STR(test, page_kit_says("\"This try of the page \\\"To order Only owners may open it.\\\" goes away for good.") ? "" : page_kit_reply, "");
}

static bool hold_reason(void) {
    static char arguments[HOLD_CALL_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"try\",\"kind\":\"page\",\"name\":\"shifts\",\"made_from\":0,\"document\":%s,"
                                                        "\"reason\":\"One \\u202etwo\\u2028three\"", hold_times);
    return written > 0 && page_screens_call(arguments);
}

static void t_a_reason_stays_one_line_wherever_it_is_shown(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, hold_tried(hold_reason()), "tried");
    CHECK(test, page_screens_shows("/shifts?try=1", "page01", "\"text\":\"Why: One two three\""));
    CHECK(test, hold_asked(hold_keep_1, "page01"));
    CHECK(test, page_kit_says("\"Why: One two three\""));
    CHECK(test, hold_asked(hold_drop_1, "page01"));
    CHECK(test, page_kit_says("\"Why: One two three\""));
}

static void t_the_title_of_a_way_stays_one_line(ctest_t *test) {
    static const char document[] = "{\"name\":\"shifts\",\"title\":\"Working\\u2028 \\u202etimes\",\"address\":\"/shifts\",\"need\":[\"basic\"],"
                                   "\"menu\":{\"place\":3,\"icon\":\"person\"},\"blocks\":[{\"block\":\"earlier_nights\"}]}";
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, hold_tried(page_screens_try("page", "shifts", document)), "tried");
    CHECK(test, page_screens_shows("/nights?try=1", "page01", "\"_try__way0\""));
    CHECK(test, page_kit_says("Working times"));
    CHECK(test, !page_kit_says("\u202e") && !page_kit_says("\u2028") && !page_kit_says("\\u202e") && !page_kit_says("\\u2028"));
}

static void t_a_number_that_cannot_be_read_ends_the_mode(ctest_t *test) {
    static const char *const odd[] = {"abc", "0", "1x", "99999999999", "1.", "1.after", "7.", "7.before", "1.before.x",
                                      "11111111111111111111111111111111111111111111111111111111111111111",
                                      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"};
    CHECK(test, page_screens_start() && page_screens_try("page", "shifts", hold_times));
    for (size_t index = 0; index < sizeof odd / sizeof odd[0]; index++) {
        char address[HOLD_ADDRESS_BYTES];
        (void)snprintf(address, sizeof address, "/nights?try=%s", odd[index]);
        CHECK_EQ_STR(test, page_screens_shows(address, "page01", hold_ended) ? "" : odd[index], "");
        CHECK_EQ_STR(test, page_kit_says("Earlier nights") && !page_kit_says("There is no such page") ? "" : odd[index], "");
        CHECK(test, page_screens_shows(address, "page02", hold_ended) && !page_kit_says("\"_try"));
    }
}

static void hold_former_owner(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/nights?try=2", "page02", hold_ended, "Secret rules"}, {"/nights?try=2", "page02", "Earlier nights", "Know-how"},
        {"/nights?try=2.before", "page02", hold_ended, "Secret rules"},
        {"/nights?try=9", "page02", hold_ended, "\"_try"},
        {"/nights?try=2", "page02", "\"ended\"", "\"_try"}, {"/knowhow?try=2", "page02", "There is no such page", "Secret rules"},
        {"/knowhow?try=2.before", "page02", "There is no such page", "Secret rules"}};
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_who_made_a_try_and_is_no_owner_learns_nothing_of_it(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try("page", "knowhow", hold_secret) && page_screens_keep(1));
    CHECK_EQ_STR(test, hold_tried(page_screens_change("page", "knowhow", hold_knowhow, 1)), "tried");
    CHECK(test, hold_tried_by(2, 2));
    hold_former_owner(test);
    CHECK(test, !hold_asked(hold_keep_2, "page02"));
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK(test, !hold_asked(hold_drop_2, "page02"));
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
}

static bool hold_both_buttons(const char *token) {
    return page_screens_shows("/shifts?try=1", token, "\"screens.drop\"") && page_kit_says("\"screens.keep\"");
}

static bool hold_owner_is_the_second(void) {
    people_owners *owners = hold_owners();
    if (owners != NULL) owners->email[0][HOLD_DIGIT] = '2';
    return owners != NULL;
}

static void t_the_strip_goes_with_the_owners(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try("page", "shifts", hold_times));
    CHECK(test, hold_both_buttons("page01"));
    CHECK(test, hold_asked(hold_drop_1, "page01"));
    CHECK(test, hold_owner_is_the_second());
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("only an owner can do this"));
    CHECK(test, hold_both_buttons("page02"));
    CHECK(test, page_screens_shows("/shifts?try=1", "page01", "\"ended\""));
    CHECK(test, !page_kit_says("\"_try"));
}

static void t_the_second_owner_is_an_owner_too(ctest_t *test) {
    CHECK(test, page_screens_start() && page_screens_try("page", "shifts", hold_times));
    people_owners *owners = hold_owners();
    CHECK(test, owners != NULL);
    if (owners == NULL) return;
    memcpy(owners->email[1], owners->email[0], sizeof owners->email[0]);
    owners->email_bytes[1] = owners->email_bytes[0];
    owners->email[1][HOLD_DIGIT] = '2';
    owners->count = 2;
    for (uint32_t place = 0; place < 2; place++) {
        const char *token = place == 0 ? "page01" : "page02";
        CHECK(test, hold_both_buttons(token));
        CHECK(test, hold_asked(hold_keep_1, token));
    }
}

static void t_the_look_only_sign_in_learns_nothing(ctest_t *test) {
    static const char *const known[] = {"/nights?try=1", "/shifts?try=1", "/shifts?try=1.before", "/?try=1", "/nights?try=9", "/nights?try=abc"};
    CHECK(test, page_ask_start_with_viewer("PAGE_BLOCKS=on\nPAGE_PRESS=screens\n"));
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("page_audience");
    CHECK_EQ_STR(test, hold_tried(page_screens_try("page", "shifts", hold_times)), "tried");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK_EQ_U64(test, page_kit_get("/look?mark", "service_reader"), 403);
    for (size_t index = 0; index < sizeof known / sizeof known[0]; index++) {
        CHECK_EQ_STR(test, page_screens_shows(known[index], "service_reader", "Viewer, look only") ? "" : page_kit_reply, "");
        CHECK(test, !page_kit_says("Working times") && !page_kit_says("\"_try") && !page_kit_says("\"ended\""));
    }
}

static void t_the_strip_leads_only_to_pages_that_open(ctest_t *test) {
    static const page_screens_look_case page[] = {{"/nights?try=1", "page01", "\"_try__in\"", "/shifts?try=1"},
                                                  {"/nights?try=1", "page01", "\"_try__in\"", "\"_try__way0\""}};
    static const page_screens_look_case block[] = {{"/bar?try=2", "page01", "\"context\":{\"to\":\"/nights?try=2\"}", "/shifts?try=2"}};
    static const page_screens_look_case open[] = {{"/bar?try=2", "page01", "\"context\":{\"to\":\"/shifts?try=2\"}", "\"ended\""}};
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, hold_tried(page_screens_try("page", "shifts", hold_stock)), "tried");
    page_screens_all(test, page, sizeof page / sizeof page[0]);
    CHECK_EQ_STR(test, page_screens_keep(1) ? "kept" : keys_kit_reply, "kept");
    CHECK_EQ_STR(test, hold_tried(page_screens_try_nights("earlier_nights", "Earlier nights", "basic")), "tried");
    page_screens_all(test, block, sizeof block / sizeof block[0]);
    CHECK(test, page_screens_start() && page_screens_try("page", "shifts", hold_times) && page_screens_keep(1));
    CHECK_EQ_STR(test, hold_tried(page_screens_try_nights("earlier_nights", "Earlier nights", "basic")), "tried");
    page_screens_all(test, open, sizeof open / sizeof open[0]);
}

static void t_a_question_never_reaches_what_was_kept(ctest_t *test) {
    const screenbook_book *book;
    screenbook_found found;
    CHECK(test, page_screens_start() && page_screens_try("page", "shifts", hold_times));
    CHECK(test, hold_asked(hold_drop_1, "page01"));
    CHECK(test, page_screens_keep(1) && page_screens_change("page", "shifts", hold_later, 1));
    CHECK(test, page_screens_call("\"action\":\"keep\",\"number\":2,\"confirm\":true,\"seen\":1"));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("This try does not wait any more"));
    book = hold_state(CLUB_SCREENS, screenbook_state_name);
    CHECK(test, book != NULL && screenbook_a_version(book, 1, &found));
}

static uint32_t hold_stands(void) {
    const screenbook_name name = {.kind = SCREENBOOK_PAGE, .name = core_str_from_cstr("shifts"), .whose = SCREENBOOK_THE_CLUB};
    const screenbook_book *book = hold_state(CLUB_SCREENS, screenbook_state_name);
    screenbook_found stands = {0};
    return book != NULL && screenbook_now(book, &name, &stands) ? stands.number : 0;
}

static void t_a_question_about_an_older_try_keeps_nothing(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try("page", "shifts", hold_times));
    CHECK(test, page_screens_try("page", "shifts", hold_later));
    CHECK(test, hold_asked(hold_keep_1, "page01"));
    CHECK(test, page_screens_keep(2));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("Something newer stands meanwhile"));
    CHECK_EQ_U64(test, hold_stands(), 2);
    CHECK(test, !hold_asked(hold_keep_1, "page01"));
    CHECK(test, page_kit_says("Something newer stands meanwhile"));
}

static void t_no_document_places_the_strip(ctest_t *test) {
    static const char *const actions[] = {
        "\"name\":\"screens.drop\",\"context\":{\"number\":\"1\"}", "\"name\":\"screens.keep\",\"context\":{\"number\":\"1\"}",
        "\"name\":\"_try\",\"context\":{\"open\":true}", "\"name\":\"_go\",\"context\":{\"to\":\"/nights\",\"turn\":true}",
        "\"name\":\"note.press\",\"context\":{\"press\":\"screens.keep.1\"}"};
    CHECK(test, page_screens_start());
    for (size_t index = 0; index < sizeof actions / sizeof actions[0]; index++) {
        static char document[HOLD_CALL_BYTES / 2];
        (void)snprintf(document, sizeof document,
                       "{\"name\":\"bad\",\"title\":\"Bad\",\"need\":[\"basic\"],\"sources\":[],"
                       "\"document\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"t\","
                       "\"action\":{\"event\":{%s}}},{\"id\":\"t\",\"component\":\"Text\",\"text\":\"Keep\"}]}", actions[index]);
        CHECK(test, !page_screens_try("block", "bad", document));
        CHECK_EQ_STR(test, strstr(keys_kit_reply, "Nothing changed") != NULL ? "" : keys_kit_reply, "");
    }
}

static bool hold_full(const char *address, const char *wide) {
    char target[HOLD_BODY_BYTES];
    clubd_kit_sim.client_count = 0;
    hostsim_advance(&clubd_kit_sim, 5000);
    return snprintf(target, sizeof target, "/look?at=%s%s", address, wide) > 0 && page_kit_get(target, "page01") == 200 && page_kit_says("\"_try__in\"");
}

static void t_every_page_carries_a_full_strip(ctest_t *test) {
    static const char *const pages[] = {"/", "/nights", "/money", "/bar", "/shifts", "/knowhow",
                                        "/posts", "/menu", "/night/2026-10-03", "/night/2026-10-03/money", "/nowhere"};
    static const char *const wides[] = {"&wide=320&line=29", "&wide=390&line=35", "&wide=700&line=63", "&wide=1280&line=80"};
    static const char full[] =
        "{\"name\":\"shifts\",\"title\":\"Working times\",\"address\":\"/shifts\",\"need\":[\"owner\"],\"menu\":{\"place\":1,\"icon\":\"person\"},"
        "\"blocks\":[{\"block\":\"earlier_nights\",\"title\":\"One and a rather long title\"},{\"block\":\"coming\",\"title\":\"Two\"},"
        "{\"block\":\"articles\",\"title\":\"Three\"},{\"block\":\"categories\",\"title\":\"Four\"},{\"block\":\"month\",\"title\":\"Five\"},"
        "{\"block\":\"my_shifts\",\"title\":\"Six\",\"width\":\"half\"}]}";
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, hold_tried(page_screens_try("page", "shifts", full)), "tried");
    CHECK_EQ_STR(test, hold_tried(page_screens_try_nights("earlier_nights", "Earlier nights", "basic")), "tried");
    for (size_t index = 0; index < sizeof pages / sizeof pages[0] * 8; index++) {
        char address[HOLD_ADDRESS_BYTES];
        (void)snprintf(address, sizeof address, "%s?try=%d", pages[index / 8], index % 2 == 0 ? 1 : 2);
        CHECK_EQ_STR(test, hold_full(address, wides[index / 2 % 4]) ? "" : address, "");
    }
}

CTEST_SUITE("page_try_hold", {"a_title_writes_no_line_of_a_question", t_a_title_writes_no_line_of_a_question},
            {"a_reason_stays_one_line_wherever_it_is_shown", t_a_reason_stays_one_line_wherever_it_is_shown},
            {"the_title_of_a_way_stays_one_line", t_the_title_of_a_way_stays_one_line},
            {"a_number_that_cannot_be_read_ends_the_mode", t_a_number_that_cannot_be_read_ends_the_mode},
            {"who_made_a_try_and_is_no_owner_learns_nothing_of_it", t_who_made_a_try_and_is_no_owner_learns_nothing_of_it},
            {"the_strip_goes_with_the_owners", t_the_strip_goes_with_the_owners},
            {"the_second_owner_is_an_owner_too", t_the_second_owner_is_an_owner_too},
            {"the_look_only_sign_in_learns_nothing", t_the_look_only_sign_in_learns_nothing},
            {"the_strip_leads_only_to_pages_that_open", t_the_strip_leads_only_to_pages_that_open},
            {"a_question_never_reaches_what_was_kept", t_a_question_never_reaches_what_was_kept},
            {"a_question_about_an_older_try_keeps_nothing", t_a_question_about_an_older_try_keeps_nothing},
            {"no_document_places_the_strip", t_no_document_places_the_strip},
            {"every_page_carries_a_full_strip", t_every_page_carries_a_full_strip})
