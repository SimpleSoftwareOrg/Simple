#include "apps/club/face/keycard/keycard.h"

#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

enum { KEYCARD_TEST_BYTES = 16384, KEYCARD_TEST_WORDS = 512 };

static unsigned char keycard_test_out[KEYCARD_TEST_BYTES];
static char keycard_test_json[KEYCARD_TEST_BYTES];
static char keycard_test_words[KEYCARD_TEST_WORDS];
static uint32_t keycard_test_bytes;

static void keycard_test_fill(rows *builder, const void *subject) {
    keycard_fill(builder, subject);
}

static core_str_t keycard_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *keycard_test_write(void) {
    rows_data data;
    rows_place place = {0};
    rows_words words = {.place = keycard_test_words, .capacity = sizeof keycard_test_words,
                        .shown = keycard_test_shown, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    json_writer_t writer;
    memset(keycard_test_json, 0, sizeof keycard_test_json);
    if (!rows_data_open(&data, keycard_test_out, keycard_test_bytes, &keycard_table)) return "bad open";
    if (!core_buf_init(&out, keycard_test_json, sizeof keycard_test_json - 1u) || !json_w_init(&writer, &out)) return "bad buf";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer) ? keycard_test_json : "bad json";
}

static const char *keycard_test_run(const keycard_ask *ask) {
    rows_reply reply = {.fill = keycard_test_fill, .subject = ask};
    if (!rows_collect(&reply, keycard_test_out, sizeof keycard_test_out, &keycard_test_bytes)) return "bad out";
    return keycard_test_write();
}

static bool keycard_test_says(const keycard_ask *ask, const char *words) {
    return strstr(keycard_test_run(ask), words) != NULL;
}

static keycard_ask keycard_test_ask(keycard_state state, keycard_held held) {
    return (keycard_ask){.state = state, .held = {held, held, held}, .used = {false, true, false}, .linked = true};
}

static void t_keycard_table_is_sound(ctest_t *test) {
    CHECK(test, rows_table_sound(&keycard_table));
    CHECK(test, rows_table_told(&keycard_table));
    CHECK(test, rows_table_facts(&keycard_table));
}

static void t_keycard_no_picture_no_card(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_NOT_KNOWN, KEYCARD_HELD_NOT_KNOWN);
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_all_there_is_calm_and_never_on_the_evening(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    ask.show = KEYCARD_SHOW_FINE;
    CHECK_EQ_STR(test, keycard_test_run(&ask),
                 "[{\"id\":\"keys\",\"store\":\"open\",\"linked\":true,\"wanting_count\":0,\"missing_count\":0,\"unusable_count\":0,"
                 "\"refused_count\":0,\"there_count\":3,\"unseen_count\":0,\"posts_wait\":\"none\",\"waiting\":\"any\","
                 "\"test_state\":\"there\",\"channel_state\":\"there\",\"staff_state\":\"there\","
                 "\"first_state\":null,\"off\":null,\"late_count\":null,\"late_unit\":null}]");
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_KEYS);
    ask.held[0] = KEYCARD_HELD_NOT_KNOWN;
    CHECK(test, keycard_test_says(&ask, "\"there_count\":2,\"unseen_count\":1,") && keycard_test_says(&ask, "\"test_state\":\"unseen\""));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_NOWHERE);
}

static void t_keycard_one_missing_has_its_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[2] = KEYCARD_HELD_MISSING;
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":1,\"unusable_count\":0,\"refused_count\":0,\"there_count\":2,"));
    CHECK(test, keycard_test_says(&ask, "\"posts_wait\":\"none\",\"waiting\":\"staff\",\"first_state\":\"missing\","));
    CHECK(test, keycard_test_says(&ask, "\"staff_state\":\"missing\""));
    CHECK(test, keycard_adds(&ask, 2) && !keycard_adds(&ask, 1));
    CHECK(test, !keycard_adds(&ask, KEYCARD_KEYS));
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_NOWHERE);
    ask.show = KEYCARD_SHOW_FINE;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_the_evening_knows_only_keys_in_use(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[2] = KEYCARD_HELD_MISSING;
    ask.show = KEYCARD_SHOW_NOW;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    ask.used[2] = true;
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":1,") && keycard_test_says(&ask, "\"there_count\":1,"));
    CHECK(test, keycard_test_says(&ask, "\"test_state\":null"));
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_KEY + 2);
    ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.show = KEYCARD_SHOW_NOW;
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":1,") && keycard_test_says(&ask, "\"posts_wait\":\"channel\","));
    CHECK(test, keycard_test_says(&ask, "\"staff_state\":null"));
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_KEY + 1);
}

static void t_keycard_says_how_late_a_post_still_goes(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.late_limit_s = 21600u;
    CHECK(test, keycard_test_says(&ask, "\"late_count\":6,\"late_unit\":\"hours\","));
    ask.late_limit_s = 5400u;
    CHECK(test, keycard_test_says(&ask, "\"late_count\":90,\"late_unit\":\"minutes\","));
    ask.off[0] = KEYCARD_OFF_ALL;
    CHECK(test, keycard_test_says(&ask, "\"late_count\":90,"));
    ask.off[1] = KEYCARD_OFF_ALL;
    CHECK(test, keycard_test_says(&ask, "\"late_count\":null,\"late_unit\":null"));
}

static void t_keycard_knows_which_posts_wait_and_what_is_off(ctest_t *test) {
    static const char *const words[] = {"none", "some", "all"};
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    CHECK(test, keycard_test_says(&ask, "\"posts_wait\":\"both\",\"waiting\":\"posts\",\"off\":\"none\","));
    for (uint8_t first = 0; first < 3; first++) {
        for (uint8_t second = 0; second < 3; second++) {
            ask.off[0] = first;
            ask.off[1] = second;
            char wanted[32];
            CHECK(test, snprintf(wanted, sizeof wanted, "\"off\":\"%s\"", words[first == second ? first : 1]) > 0 && keycard_test_says(&ask, wanted));
        }
    }
    ask.held[1] = KEYCARD_HELD_THERE;
    ask.off[0] = KEYCARD_OFF_ALL;
    ask.off[1] = KEYCARD_OFF_NONE;
    CHECK(test, keycard_test_says(&ask, "\"posts_wait\":\"test\",\"waiting\":\"posts\",\"off\":\"all\","));
}

static void t_keycard_all_missing_are_counted(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":3,\"unusable_count\":0,\"refused_count\":0,\"there_count\":0,\"unseen_count\":0,"));
}

static void t_keycard_unusable_is_apart_from_missing(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[1] = KEYCARD_HELD_UNUSABLE;
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":0,\"unusable_count\":1,"));
    CHECK(test, keycard_test_says(&ask, "\"first_state\":\"unusable\",") && keycard_test_says(&ask, "\"channel_state\":\"unusable\""));
    CHECK(test, keycard_adds(&ask, 1));
}

static void t_keycard_locked_leads_to_unlock_and_knows_no_key(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_LOCKED, KEYCARD_HELD_NOT_KNOWN);
    CHECK(test, keycard_test_says(&ask, "\"store\":\"locked\",\"linked\":true,") && keycard_go(&ask) == KEYCARD_GO_UNLOCK);
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":null,") && keycard_test_says(&ask, "\"there_count\":null,"));
    CHECK(test, keycard_test_says(&ask, "\"waiting\":\"any\",") && keycard_test_says(&ask, "\"wanting_count\":null,"));
    CHECK(test, keycard_test_says(&ask, "\"posts_wait\":null,") && keycard_test_says(&ask, "\"channel_state\":null"));
}

static void t_keycard_locked_without_an_address_or_a_key_in_use(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_LOCKED, KEYCARD_HELD_NOT_KNOWN);
    ask.linked = false;
    CHECK(test, keycard_test_says(&ask, "\"linked\":false,") && keycard_go(&ask) == KEYCARD_GO_NOWHERE);
    ask.show = KEYCARD_SHOW_NOW;
    ask.used[1] = false;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_away_and_unclear_lead_nowhere(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_AWAY, KEYCARD_HELD_NOT_KNOWN);
    CHECK(test, keycard_test_says(&ask, "\"store\":\"away\",") && keycard_go(&ask) == KEYCARD_GO_NOWHERE);
    ask.state = KEYCARD_REFUSES;
    CHECK(test, keycard_test_says(&ask, "\"store\":\"unclear\",") && keycard_go(&ask) == KEYCARD_GO_NOWHERE);
}

static void t_keycard_without_an_address_nothing_is_added(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.linked = false;
    CHECK(test, keycard_test_says(&ask, "\"linked\":false,") && !keycard_adds(&ask, 1));
}

static void t_keycard_a_refused_name_is_counted_apart(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[1] = KEYCARD_HELD_REFUSED;
    CHECK(test, keycard_test_says(&ask, "\"missing_count\":0,\"unusable_count\":0,\"refused_count\":1,\"there_count\":2,"));
    CHECK(test, keycard_test_says(&ask, "\"channel_state\":\"refused\"") && !keycard_adds(&ask, 1));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK(test, keycard_test_says(&ask, "\"refused_count\":1,"));
}

CTEST_SUITE("keycard",
            {"table_is_sound", t_keycard_table_is_sound},
            {"no_picture_no_card", t_keycard_no_picture_no_card},
            {"all_there_is_calm", t_keycard_all_there_is_calm_and_never_on_the_evening},
            {"one_missing_has_its_button", t_keycard_one_missing_has_its_button},
            {"the_evening_knows_only_keys_in_use", t_keycard_the_evening_knows_only_keys_in_use},
            {"says_how_late_a_post_still_goes", t_keycard_says_how_late_a_post_still_goes},
            {"knows_which_posts_wait_and_what_is_off", t_keycard_knows_which_posts_wait_and_what_is_off},
            {"all_missing_are_counted", t_keycard_all_missing_are_counted},
            {"unusable_is_apart_from_missing", t_keycard_unusable_is_apart_from_missing},
            {"locked_leads_to_unlock", t_keycard_locked_leads_to_unlock_and_knows_no_key},
            {"locked_without_an_address", t_keycard_locked_without_an_address_or_a_key_in_use},
            {"away_and_unclear_lead_nowhere", t_keycard_away_and_unclear_lead_nowhere},
            {"without_an_address", t_keycard_without_an_address_nothing_is_added},
            {"a_refused_name_is_counted_apart", t_keycard_a_refused_name_is_counted_apart})
