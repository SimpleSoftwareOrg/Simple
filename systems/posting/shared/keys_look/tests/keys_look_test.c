#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/keys_look/tests/keys_look_kit.h"
#include "systems/posting/shared/keys_look/tests/keys_look_pins.h"

static char look_full[65536];

static bool keys_look_holds(const char *part) {
    return strstr(keys_look_kit_line(1u), part) != NULL;
}

static bool keys_look_shape_holds(const char *part) {
    return strstr(keys_look_kit_line(2u), part) != NULL;
}

static size_t keys_look_count(const char *text, const char *part) {
    size_t found = 0;
    for (const char *at_part = strstr(text, part); at_part != NULL; at_part = strstr(at_part + 1, part)) {
        found++;
    }
    return found;
}

static void keys_look_make(keys_look_key *keys, size_t count, uint32_t account) {
    for (size_t index = 0; index < count; index++) {
        keys[index] = keys_look_kit_key((uint32_t)index + 1u, account);
    }
}

static void t_the_three_lines_stand_in_order(ctest_t *test) {
    static keys_look_key keys[2];
    keys_look_ask ask = keys_look_kit_ask(keys, 2u);
    keys_look_make(keys, 2u, KEYBOOK_ACCOUNT_TEST);
    keys[1].account = KEYBOOK_ACCOUNT_LIVE;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK_EQ_STR(test, keys_look_kit_line(0u), KEYS_LOOK_PIN_SURFACE);
    CHECK_EQ_STR(test, keys_look_kit_line(1u), KEYS_LOOK_PIN_UNSET);
    CHECK(test, strncmp(keys_look_kit_line(2u), "{\"version\":\"1.0\",\"updateComponents\":", 36u) == 0);
    CHECK_EQ_STR(test, keys_look_kit_line(3u), "");
}

static void t_the_components_are_pinned(ctest_t *test) {
    keys_look_ask ask = keys_look_kit_ask(NULL, 0u);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK_EQ_U64(test, strlen(keys_look_kit_line(2u)), KEYS_LOOK_PIN_PART_BYTES);
    CHECK_EQ_STR(test, keys_look_kit_digest(keys_look_kit_line(2u)), KEYS_LOOK_PIN_PART_DIGEST);
}

static void keys_look_fill(keys_look_key *key, uint64_t person, uint32_t source) {
    key->set = true;
    key->person = person;
    key->source = source;
    key->seconds = KEYS_LOOK_KIT_NOW;
    key->change = 3u;
    memcpy(key->fingerprint, "\x7c\x1e\x90\xab\xcd\xef\x01\x23", sizeof key->fingerprint);
}

static void t_set_by_you_by_another_owner_and_on_the_server(ctest_t *test) {
    static keys_look_key keys[3];
    keys_look_ask ask = keys_look_kit_ask(keys, 3u);
    keys_look_make(keys, 3u, KEYBOOK_ACCOUNT_TEST);
    keys_look_fill(&keys[0], KEYS_LOOK_KIT_OWNER, KEYBOOK_SOURCE_PERSON);
    keys_look_fill(&keys[1], 2u, KEYBOOK_SOURCE_PERSON);
    keys_look_fill(&keys[2], 0u, KEYBOOK_SOURCE_SERVER);
    CHECK_EQ_STR(test, keys_look_kit_digest(keys_look_kit_screen(&ask)), KEYS_LOOK_PIN_SET_DIGEST);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("\"when\":\"Set by you on 23 Dec, 11:00. Check code 7c1e90ab (not the key)\""));
    CHECK(test, keys_look_holds("\"when\":\"Set by another owner on 23 Dec, 11:00. Check code 7c1e90ab (not the key)\""));
    CHECK(test, keys_look_holds("\"when\":\"Set on the server. Check code 7c1e90ab (not the key)\""));
    CHECK(test, keys_look_holds("\"title\":\"Telegram bot token, test\",\"when\":\"Set by you"));
    CHECK(test, keys_look_holds("\"have\":[{\"id\":769,\"number\":1,"));
    CHECK(test, !keys_look_holds("\"missing\""));
    ask.has_zone = false;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("\"when\":\"Set by you on 23 Dec, 09:00 UTC. Check code 7c1e90ab (not the key)\""));
}

static size_t keys_look_nameless(const char *line, const char *start) {
    size_t found = 0;
    for (const char *item = strstr(line, start); item != NULL; item = strstr(item + 1, start)) {
        found += strncmp(item + strlen(start), "\"id\":", 5u) != 0 ? 1u : 0u;
    }
    return found;
}

static void t_every_item_of_a_list_is_named_by_its_key(ctest_t *test) {
    static keys_look_key keys[2];
    keys_look_ask ask = keys_look_kit_ask(keys, 2u);
    keys_look_make(keys, 2u, KEYBOOK_ACCOUNT_TEST);
    keys_look_fill(&keys[1], KEYS_LOOK_KIT_OWNER, KEYBOOK_SOURCE_PERSON);
    keys[1].has_previous = true;
    keys[1].used_by = core_str_from_cstr("telegram_weekly (on)");
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK_EQ_U64(test, keys_look_nameless(keys_look_kit_line(1u), "[{"), 0u);
    CHECK_EQ_U64(test, keys_look_nameless(keys_look_kit_line(1u), "},{"), 0u);
    CHECK(test, keys_look_holds("\"keys\":[{\"id\":1,"));
    CHECK(test, keys_look_holds("},{\"id\":770,"));
    CHECK(test, keys_look_holds("\"missing\":[{\"id\":1,\"number\":1,"));
    CHECK(test, keys_look_holds("\"have\":[{\"id\":770,\"number\":2,"));
    CHECK(test, keys_look_holds("\"back\":[{\"id\":770,"));
}

static void t_a_removed_key_and_one_with_a_previous(ctest_t *test) {
    static keys_look_key keys[2];
    keys_look_ask ask = keys_look_kit_ask(keys, 2u);
    keys_look_make(keys, 2u, KEYBOOK_ACCOUNT_TEST);
    keys[1].account = KEYBOOK_ACCOUNT_LIVE;
    keys[0].removed = true;
    keys_look_fill(&keys[1], KEYS_LOOK_KIT_OWNER, KEYBOOK_SOURCE_PERSON);
    keys[1].has_previous = true;
    keys[1].used_by = core_str_from_cstr("telegram_weekly (on)");
    CHECK_EQ_STR(test, keys_look_kit_digest(keys_look_kit_screen(&ask)), KEYS_LOOK_PIN_USED_DIGEST);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("\"alarm\":[{\"id\":\"alarm\",\"text\":\"Removed\"}],\"when\":\"From @BotFather\",\"missing\":[{"));
    CHECK(test, keys_look_holds("\"back\":[{\"id\":770,\"title\":\"Telegram bot token, live\",\"number\":2,\"change\":3}]}]}"));
    CHECK(test, keys_look_holds("\"use\":[{\"id\":\"use\",\"text\":\"Used by: telegram_weekly (on)\"}]"));
    CHECK(test, keys_look_count(keys_look_kit_line(1u), "\"have\":[{") == 1u);
}

static void t_test_keys_come_first_then_live_then_the_rest(ctest_t *test) {
    static keys_look_key keys[4];
    keys_look_ask ask = keys_look_kit_ask(keys, 4u);
    keys_look_make(keys, 4u, KEYBOOK_ACCOUNT_LIVE);
    keys[0] = keys_look_kit_key(9u, KEYBOOK_ACCOUNT_NONE);
    keys[1] = keys_look_kit_key(8u, KEYBOOK_ACCOUNT_LIVE);
    keys[2] = keys_look_kit_key(7u, KEYBOOK_ACCOUNT_TEST);
    keys[3] = keys_look_kit_key(3u, KEYBOOK_ACCOUNT_LIVE);
    const char *line;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    line = keys_look_kit_line(1u);
    CHECK(test, strstr(line, "\"number\":7,") < strstr(line, "\"number\":3,"));
    CHECK(test, strstr(line, "\"number\":3,") < strstr(line, "\"number\":8,"));
    CHECK(test, strstr(line, "\"number\":8,") < strstr(line, "\"number\":9,"));
}

static void t_the_staff_key_says_where_it_writes(ctest_t *test) {
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    keys[0] = keys_look_kit_key(3u, KEYBOOK_ACCOUNT_STAFF);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("This key writes to your staff group only."));
    CHECK(test, keys_look_holds("Telegram bot token, staff group only"));
    CHECK(test, !keys_look_holds("real posts") && !keys_look_holds("next post"));
}

static void t_the_staff_key_has_questions_of_its_own(ctest_t *test) {
    static keys_look_key keys[2];
    keys_look_ask ask = keys_look_kit_ask(keys, 2u);
    keys_look_make(keys, 2u, KEYBOOK_ACCOUNT_STAFF);
    keys_look_fill(&keys[0], KEYS_LOOK_KIT_OWNER, KEYBOOK_SOURCE_PERSON);
    keys[0].has_previous = true;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_count(keys_look_kit_line(1u), "\"staff\":[{\"id\":769,\"number\":1,\"change\":3,") == 1u);
    CHECK(test, keys_look_holds("\"back\":[{\"id\":769,\"title\":\"Telegram bot token, staff group only\",\"number\":1,\"change\":3}]"));
    CHECK(test, keys_look_holds("\"missing\":[{\"id\":2,\"number\":2,") && !keys_look_holds("\"have\":[{"));
    CHECK(test, keys_look_shape_holds("{\"path\":\"staff\",\"componentId\":\"s\"}"));
    CHECK(test, keys_look_shape_holds("${title}. Staff messages stop until you set a new key and switch them on again"));
    CHECK(test, keys_look_shape_holds("${title}: the next staff message uses it."));
    CHECK_EQ_U64(test, keys_look_count(keys_look_kit_line(2u), "Posts go on."), 1u);
}

static void t_the_list_is_last_and_nothing_stands_below_it(ctest_t *test) {
    keys_look_ask ask = keys_look_kit_ask(NULL, 0u);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_shape_holds("{\"id\":\"page\",\"component\":\"Column\",\"children\":"
                                      "[\"head\",\"who\",\"answers\",\"list\",\"ask\"]}"));
    CHECK(test, keys_look_shape_holds("{\"id\":\"ask\",\"component\":\"Dialog\""));
}

static void t_questions_stand_in_the_components_not_in_the_data(ctest_t *test) {
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    keys_look_make(keys, 1u, KEYBOOK_ACCOUNT_LIVE);
    keys_look_fill(&keys[0], KEYS_LOOK_KIT_OWNER, KEYBOOK_SOURCE_PERSON);
    keys[0].has_previous = true;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_shape_holds("Go back to the previous key?"));
    CHECK(test, keys_look_shape_holds("Posts stop until a new key is set"));
    CHECK(test, !keys_look_holds("previous key?"));
    CHECK(test, !keys_look_holds("Posts stop"));
}

static bool keys_look_is_fixed(const char *name) {
    static const char *const fixed[] = {"/run", "number", "change", "title", "form", "note", "/ask/run", "/ask/number", "/ask/change", "/ask/deed"};
    size_t length = strcspn(name, "\"}");
    for (size_t index = 0; index < sizeof fixed / sizeof fixed[0]; index++) {
        if (strlen(fixed[index]) == length && strncmp(name, fixed[index], length) == 0) return true;
    }
    return false;
}

static size_t keys_look_unfixed(const char *start, const char *end, const char *before) {
    size_t found = 0;
    for (const char *name = strstr(start, before); name != NULL && name < end; name = strstr(name + 1, before)) {
        found += keys_look_is_fixed(name + strlen(before)) ? 0u : 1u;
    }
    return found;
}

static void t_a_button_carries_nothing_that_changes_by_itself(ctest_t *test) {
    static const char context[] = "\"context\":{";
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    size_t buttons = 0;
    keys_look_make(keys, 1u, KEYBOOK_ACCOUNT_LIVE);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    for (const char *start = strstr(keys_look_kit_line(2u), context); start != NULL; start = strstr(start + 1, context)) {
        const char *end = strstr(start, "}}}");
        CHECK_EQ_U64(test, keys_look_unfixed(start, end, "\"@path\":\""), 0u);
        CHECK_EQ_U64(test, keys_look_unfixed(start, end, "${"), 0u);
        buttons++;
    }
    CHECK_EQ_U64(test, buttons, 10u);
}

static void t_only_a_missing_key_has_a_strong_button(ctest_t *test) {
    static keys_look_key keys[2];
    keys_look_ask ask = keys_look_kit_ask(keys, 2u);
    keys_look_make(keys, 2u, KEYBOOK_ACCOUNT_TEST);
    keys_look_fill(&keys[1], KEYS_LOOK_KIT_OWNER, KEYBOOK_SOURCE_PERSON);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("\"alarm\":[{\"id\":\"alarm\",\"text\":\"Not set\"}]"));
    CHECK(test, keys_look_holds("\"missing\":[{\"id\":1,\"number\":1,\"change\":0,"));
    CHECK(test, keys_look_shape_holds("{\"id\":\"paste\",\"component\":\"Button\",\"child\":\"paste_t\""));
    CHECK_EQ_U64(test, keys_look_count(keys_look_kit_line(2u), "\"variant\":\"primary\""), 2u);
    CHECK(test, keys_look_shape_holds("\"children\":[\"replace\",\"remove\"]"));
}

static void t_a_stopped_channel_is_marked(ctest_t *test) {
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    keys_look_make(keys, 1u, KEYBOOK_ACCOUNT_LIVE);
    keys[0].used_by = core_str_from_cstr("telegram_weekly (stopped: no key)");
    keys[0].used_stopped = true;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("\"halt\":[{\"id\":\"halt\",\"text\":\"Used by: telegram_weekly (stopped: no key)\"}]"));
    CHECK(test, keys_look_shape_holds("\"text\":\"Channel stopped\""));
}

static void t_no_component_hides_text_as_typed(ctest_t *test) {
    keys_look_ask ask = keys_look_kit_ask(NULL, 0u);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, !keys_look_shape_holds("obscured"));
    CHECK(test, !keys_look_shape_holds("TextField"));
}

static void t_again_is_the_same_without_the_first_line(ctest_t *test) {
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    keys_look_make(keys, 1u, KEYBOOK_ACCOUNT_TEST);
    (void)snprintf(look_full, sizeof look_full, "%s", keys_look_kit_screen(&ask));
    ask.again = true;
    CHECK(test, strchr(look_full, '\n') != NULL);
    CHECK_EQ_STR(test, keys_look_kit_screen(&ask), strchr(look_full, '\n') + 1);
}

static void keys_look_long(keys_look_key *keys, const char *word) {
    for (uint32_t index = 0; index < KEYS_LOOK_KEYS; index++) {
        keys[index] = keys_look_kit_key(index + 1u, index % 2u == 0u ? KEYBOOK_ACCOUNT_TEST : KEYBOOK_ACCOUNT_LIVE);
        keys[index].service = core_str_from_cstr(word);
        keys[index].title = core_str_from_cstr(word);
        keys[index].hint = core_str_from_cstr(word);
        keys_look_fill(&keys[index], 2u, KEYBOOK_SOURCE_PERSON);
        keys[index].has_previous = true;
        keys[index].change = UINT32_MAX;
    }
}

static void t_32_keys_with_long_names_fit_and_stay_small(ctest_t *test) {
    static const char name[] = "Twelve word service name of the longest kind that a key rule may hold here okay.";
    static keys_look_key keys[KEYS_LOOK_KEYS];
    keys_look_ask ask = keys_look_kit_ask(keys, KEYS_LOOK_KEYS);
    keys_look_long(keys, name);
    CHECK_EQ_STR(test, keys_look_kit_digest(keys_look_kit_screen(&ask)), KEYS_LOOK_PIN_LONG_DIGEST);
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK_EQ_U64(test, strlen(name), 80u);
    CHECK(test, keys_look_kit_length() <= 40960u);
    CHECK_EQ_U64(test, keys_look_count(keys_look_kit_line(1u), "\"have\":[{"), 32u);
    CHECK(test, keys_look_count(keys_look_kit_line(1u), "\":") <= 40u * 32u);
}

static void t_one_byte_too_little_room_gives_nothing(ctest_t *test) {
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    keys_look_make(keys, 1u, KEYBOOK_ACCOUNT_TEST);
    static char room[65536];
    core_buf_t text;
    size_t need;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    need = keys_look_kit_length();
    CHECK(test, core_buf_init(&text, room, need + 1u));
    CHECK(test, keys_look_write(&ask, keys_look_kit_room(), &text));
    CHECK_EQ_U64(test, core_buf_len(&text), need);
    CHECK(test, core_buf_init(&text, room, need));
    CHECK(test, !keys_look_write(&ask, keys_look_kit_room(), &text));
    CHECK_EQ_U64(test, core_buf_len(&text), 0u);
}

static void t_text_from_outside_stays_data(ctest_t *test) {
    static keys_look_key keys[1];
    keys_look_ask ask = keys_look_kit_ask(keys, 1u);
    keys_look_make(keys, 1u, KEYBOOK_ACCOUNT_TEST);
    ask.email = (core_str_t){.ptr = "a\"b${/run}\x01\xff\x7f@example.org", .len = 25u};
    keys[0].used_by = core_str_from_cstr("\"${x}\n (on)");
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("\"who\":\"Signed in as a\\\"b${/run}???@example.org. A saved key can never be read again.\""));
    CHECK(test, keys_look_holds("\"use\":[{\"id\":\"use\",\"text\":\"Used by: \\\"${x}? (on)\"}]"));
    CHECK(test, !keys_look_shape_holds("example.org"));
    ask.email = core_str_from_cstr("abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz@example.org");
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    CHECK(test, keys_look_holds("Signed in as abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz@example.org."));
}

static void t_more_keys_than_a_book_or_an_unknown_kind_are_refused(ctest_t *test) {
    static keys_look_key keys[KEYS_LOOK_KEYS + 1];
    keys_look_ask ask = keys_look_kit_ask(keys, KEYS_LOOK_KEYS + 1u);
    for (uint32_t index = 0; index <= KEYS_LOOK_KEYS; index++) {
        keys[index] = keys_look_kit_key(index + 1u, KEYBOOK_ACCOUNT_TEST);
    }
    CHECK(test, keys_look_kit_screen(&ask)[0] == '\0');
    ask.key_count = 1u;
    keys[0].form = 5u;
    CHECK(test, keys_look_kit_screen(&ask)[0] == '\0');
    keys[0].form = KEYBOOK_FORM_NUMBER;
    keys[0].account = KEYBOOK_ACCOUNT_STAFF;
    CHECK(test, keys_look_kit_screen(&ask)[0] != '\0');
    keys[0].account = KEYBOOK_ACCOUNT_STAFF + 1u;
    CHECK(test, keys_look_kit_screen(&ask)[0] == '\0');
    ask.keys = NULL;
    CHECK(test, keys_look_kit_screen(&ask)[0] == '\0');
}

CTEST_SUITE("keys_look",
            {"every_item_of_a_list_is_named_by_its_key", t_every_item_of_a_list_is_named_by_its_key},
            {"the_three_lines_stand_in_order", t_the_three_lines_stand_in_order},
            {"the_components_are_pinned", t_the_components_are_pinned},
            {"set_by_you_by_another_owner_and_on_the_server", t_set_by_you_by_another_owner_and_on_the_server},
            {"a_removed_key_and_one_with_a_previous", t_a_removed_key_and_one_with_a_previous},
            {"test_keys_come_first_then_live_then_the_rest", t_test_keys_come_first_then_live_then_the_rest},
            {"the_staff_key_has_questions_of_its_own", t_the_staff_key_has_questions_of_its_own},
            {"the_staff_key_says_where_it_writes", t_the_staff_key_says_where_it_writes},
            {"the_list_is_last_and_nothing_stands_below_it", t_the_list_is_last_and_nothing_stands_below_it},
            {"questions_stand_in_the_components_not_in_the_data", t_questions_stand_in_the_components_not_in_the_data},
            {"a_button_carries_nothing_that_changes_by_itself", t_a_button_carries_nothing_that_changes_by_itself},
            {"only_a_missing_key_has_a_strong_button", t_only_a_missing_key_has_a_strong_button},
            {"a_stopped_channel_is_marked", t_a_stopped_channel_is_marked},
            {"no_component_hides_text_as_typed", t_no_component_hides_text_as_typed},
            {"again_is_the_same_without_the_first_line", t_again_is_the_same_without_the_first_line},
            {"32_keys_with_long_names_fit_and_stay_small", t_32_keys_with_long_names_fit_and_stay_small},
            {"one_byte_too_little_room_gives_nothing", t_one_byte_too_little_room_gives_nothing},
            {"text_from_outside_stays_data", t_text_from_outside_stays_data},
            {"more_keys_than_a_book_or_an_unknown_kind_are_refused", t_more_keys_than_a_book_or_an_unknown_kind_are_refused})
