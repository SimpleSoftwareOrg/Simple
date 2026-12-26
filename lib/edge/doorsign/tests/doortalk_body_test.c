#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/doorsign/doortalk.h"

enum { FRAME_SIGNS = 10 };

static doortalk_work work;
static doortalk_field rows[2];

static bool reads(core_str_t body) {
    doortalk_fields fields = {rows, 2};
    rows[0] = (doortalk_field){.name = core_str_from_cstr("for")};
    rows[1] = (doortalk_field){.name = core_str_from_cstr("act"), .number = true};
    return doortalk_read(body, &fields, &work);
}

static bool field_is(size_t place, const char *wanted) {
    return rows[place].found && core_str_eq(rows[place].value, core_str_from_cstr(wanted));
}

static bool asks_for_seven(const char *body) {
    return reads(core_str_from_cstr(body)) && field_is(0, "act") && field_is(1, "7");
}

static void good_bodies_are_read(ctest_t *test) {
    CHECK(test, asks_for_seven("{\"for\":\"act\",\"act\":7}"));
    CHECK(test, asks_for_seven(" { \"act\" : 7 , \"for\" : \"act\" } "));
    CHECK(test, reads(core_str_from_cstr("{\"for\":\"\\u0061ct\"}")) && field_is(0, "act") && !rows[1].found);
    CHECK(test, reads(core_str_from_cstr("{}")) && !rows[0].found && !rows[1].found);
}

static void other_bodies_are_refused(ctest_t *test) {
    static const char *const bodies[] = {"", "{}x", "[]", "{\"for\":\"a\",\"for\":\"b\"}", "{\"four\":1}", "{\"for\":1}",
                                         "{\"act\":\"7\"}", "{\"for\":{}}", "{\"for\":null}", "{\"for\":\"a\"",
                                         "{\"for\":\"\xFF\"}"};
    static char large[DOORTALK_BODY_MOST + 1];
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reads(core_str_from_cstr(bodies[index])));
    }
    CHECK(test, !reads((core_str_t){NULL, 4}));
    memset(large, 'a', sizeof large);
    memcpy(large, "{\"for\":\"", 8);
    memcpy(large + sizeof large - 2, "\"}", 2);
    CHECK(test, !reads((core_str_t){large, sizeof large}));
    memcpy(large + sizeof large - 3, "\"}", 2);
    CHECK(test, reads((core_str_t){large, DOORTALK_BODY_MOST}));
    CHECK_EQ_U64(test, rows[0].value.len, DOORTALK_BODY_MOST - FRAME_SIGNS);
}

static void numbers_of_an_act(ctest_t *test) {
    static const char *const others[] = {"0", "01", "-1", "1.0", "1e3", "", "9223372036854775808", "10000000000000000000",
                                         "18446744073709551617"};
    uint64_t number = 0;
    CHECK(test, doortalk_number(core_str_from_cstr("1"), &number) && number == 1u);
    CHECK(test, doortalk_number(core_str_from_cstr("9223372036854775807"), &number) && number == INT64_MAX);
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        number = 5;
        CHECK(test, !doortalk_number(core_str_from_cstr(others[index]), &number));
        CHECK_EQ_U64(test, number, 0);
    }
}

static void one_text(ctest_t *test, const char *bytes, size_t size, const char *wanted) {
    uint8_t back[DOORTALK_RANDOM_BYTES] = {0};
    char text[DOORTALK_TOKEN_SIGNS + 1] = {0};
    size_t back_size = 0;
    CHECK_EQ_U64(test, doortalk_text((const uint8_t *)bytes, size, text), strlen(wanted));
    CHECK_EQ_STR(test, text, wanted);
    CHECK(test, doortalk_bytes(core_str_from_cstr(wanted), back, sizeof back, &back_size) && back_size == size);
    CHECK_EQ_MEM(test, back, back_size, bytes, size);
}

static void bytes_and_text(ctest_t *test) {
    static const char *const others[] = {"A", "AB", "__9", "AA=", "A A"};
    char full[DOORTALK_RANDOM_BYTES];
    uint8_t back[2];
    size_t size = 0;
    memset(full, 0xFF, sizeof full);
    one_text(test, "", 0, "");
    one_text(test, "\0", 1, "AA");
    one_text(test, "\xFF\xFF", 2, "__8");
    one_text(test, "\1\2\3", 3, "AQID");
    one_text(test, "\xFB\xEF\xBE", 3, "----");
    one_text(test, full, sizeof full, "__________________________________________8");
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, !doortalk_bytes(core_str_from_cstr(others[index]), back, sizeof back, &size));
    }
    CHECK(test, !doortalk_bytes(core_str_from_cstr("AQID"), back, sizeof back, &size));
}

static void a_person_in_four_bytes(ctest_t *test) {
    static const uint32_t people[] = {3, 4, UINT32_MAX};
    static const char *const wanted[] = {"AAAAAw", "AAAABA", "_____w"};
    for (size_t index = 0; index < 3; index++) {
        uint8_t bytes[DOORTALK_PERSON_BYTES];
        char text[DOORTALK_TOKEN_SIGNS + 1] = {0};
        doortalk_person(people[index], bytes);
        (void)doortalk_text(bytes, sizeof bytes, text);
        CHECK_EQ_STR(test, text, wanted[index]);
    }
}

CTEST_SUITE("doortalk_body", {"good_bodies_are_read", good_bodies_are_read},
    {"other_bodies_are_refused", other_bodies_are_refused}, {"numbers_of_an_act", numbers_of_an_act},
    {"bytes_and_text", bytes_and_text}, {"a_person_in_four_bytes", a_person_in_four_bytes})
