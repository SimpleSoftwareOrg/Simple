#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/appwire/tests/appwire_kit.h"

enum { POISON = 0x5A };

static void refuses(ctest_t *test, appwire_side side, core_str_t text, appwire_reason reason) {
    appwire_line nothing = {0};
    appwire_line line;
    memset(&line, POISON, sizeof line);
    CHECK_EQ_U64(test, appwire_read(text, side, &line), reason);
    CHECK(test, appwire_kit_same(&line, &nothing));
}

static void order(ctest_t *test, const char *text, appwire_reason reason) {
    refuses(test, APPWIRE_TO_APP, core_str_from_cstr(text), reason);
}

static void answer(ctest_t *test, const char *text, appwire_reason reason) {
    refuses(test, APPWIRE_FROM_APP, core_str_from_cstr(text), reason);
}

static void t_a_missing_line_feed_is_refused(ctest_t *test) {
    order(test, NULL, APPWIRE_NO_LINE_FEED);
    order(test, "", APPWIRE_NO_LINE_FEED);
    order(test, "start", APPWIRE_NO_LINE_FEED);
    answer(test, "done 1", APPWIRE_NO_LINE_FEED);
}

static void t_an_unknown_word_is_refused(ctest_t *test) {
    order(test, "stop\n", APPWIRE_UNKNOWN_WORD);
    order(test, "Start\n", APPWIRE_UNKNOWN_WORD);
    order(test, " start\n", APPWIRE_UNKNOWN_WORD);
    order(test, "\n", APPWIRE_UNKNOWN_WORD);
    answer(test, "ready 1\n", APPWIRE_UNKNOWN_WORD);
}

static void t_a_missing_argument_is_refused(ctest_t *test) {
    static const char *const orders[] = {"user\n", "user \n", "user  1\n", "say 1\n", "say 1 \n", "open\n",
                                         "load  a\n", "crash \n", "crash  1\n", "outside late 1\n", "outside late  1 0\n"};
    static const char *const answers[] = {"seen order\n", "found a.r1 record.1\n", "found a.r1 record.1 \n", "found a.r1  x\n",
                                          "judged a.r1\n", "stopped\n", "stopped \n", "done\n"};
    for (uint32_t place = 0; place < sizeof orders / sizeof orders[0]; place++) order(test, orders[place], APPWIRE_MISSING);
    for (uint32_t place = 0; place < sizeof answers / sizeof answers[0]; place++) answer(test, answers[place], APPWIRE_MISSING);
}

static void t_too_many_arguments_are_refused(ctest_t *test) {
    static const char *const orders[] = {"start \n", "start now\n", "user 1 \n", "user 1 2\n", "crash 1 2\n", "load a b\n", "outside late 1 0 0\n"};
    for (uint32_t place = 0; place < sizeof orders / sizeof orders[0]; place++) order(test, orders[place], APPWIRE_TOO_MANY);
    answer(test, "done 1 1\n", APPWIRE_TOO_MANY);
    answer(test, "judged a.r1 unchecked 1\n", APPWIRE_TOO_MANY);
}

static void t_what_is_no_number_is_refused(ctest_t *test) {
    static const char *const orders[] = {"user 01\n", "user +1\n", "user x\n", "open 00\n", "open -1\n", "say x\n"};
    for (uint32_t place = 0; place < sizeof orders / sizeof orders[0]; place++) order(test, orders[place], APPWIRE_BAD_NUMBER);
    answer(test, "judged a.r1 Unchecked\n", APPWIRE_BAD_NUMBER);
    answer(test, "seen order x\n", APPWIRE_BAD_NUMBER);
    answer(test, "seen order unchecked\n", APPWIRE_BAD_NUMBER);
}

static void t_a_number_out_of_range_is_refused(ctest_t *test) {
    static const char *const orders[] = {
        "user 0\n", "user 5\n", "leave 5\n", "say 5 x\n", "open 9007199254740992\n", "open 99999999999999999999999\n",
        "user 99999999999999999999999\n", "wait 86400001\n", "crash 0\n", "crash 9007199254740992\n", "wall 253402300800\n",
        "outside late 0 0\n", "outside late 1025 0\n", "outside late 1 86400001\n",
    };
    static const char *const answers[] = {"out 0 x\n", "out 5 x\n", "seen a 9007199254740992\n", "judged a 9007199254740992\n",
                                          "done 9007199254740992\n"};
    for (uint32_t place = 0; place < sizeof orders / sizeof orders[0]; place++) order(test, orders[place], APPWIRE_OUT_OF_RANGE);
    for (uint32_t place = 0; place < sizeof answers / sizeof answers[0]; place++) answer(test, answers[place], APPWIRE_OUT_OF_RANGE);
}

static void t_a_bad_word_is_refused(ctest_t *test) {
    order(test, "outside Late 1 0\n", APPWIRE_BAD_WORD);
    order(test, "outside 1 1 0\n", APPWIRE_BAD_WORD);
    answer(test, "found a.r1 4711 x\n", APPWIRE_BAD_WORD);
    answer(test, "seen a-b 1\n", APPWIRE_BAD_WORD);
}

static void t_a_control_character_is_refused(ctest_t *test) {
    static const char with_zero[] = {'s', 'a', 'y', ' ', '1', ' ', 'a', '\0', 'b', '\n'};
    order(test, "say 1 a\tb\n", APPWIRE_BAD_BYTE);
    order(test, "say 1 a\nb\n", APPWIRE_BAD_BYTE);
    order(test, "say 1 a\037b\n", APPWIRE_BAD_BYTE);
    refuses(test, APPWIRE_TO_APP, (core_str_t){with_zero, sizeof with_zero}, APPWIRE_BAD_BYTE);
    order(test, "start\r\n", APPWIRE_BAD_BYTE);
    order(test, "start\n\n", APPWIRE_BAD_BYTE);
    order(test, "start\nend\n", APPWIRE_BAD_BYTE);
    order(test, "load /w/a\x7F\n", APPWIRE_BAD_BYTE);
    answer(test, "stopped a\x7F\n", APPWIRE_BAD_BYTE);
    answer(test, "found a.r1 record.1 a\x7F\n", APPWIRE_BAD_BYTE);
}

static void t_every_reason_has_its_text(ctest_t *test) {
    CHECK_EQ_STR(test, appwire_reason_text(APPWIRE_FINE), "");
    CHECK_EQ_STR(test, appwire_reason_text(APPWIRE_REASONS), "");
    for (uint32_t reason = 1; reason < APPWIRE_REASONS; reason++) {
        const char *text = appwire_reason_text((appwire_reason)reason);
        CHECK(test, text[0] != '\0');
        for (uint32_t other = 1; other < reason; other++) CHECK(test, strcmp(text, appwire_reason_text((appwire_reason)other)) != 0);
    }
}

CTEST_SUITE("appwire_refusal",
            {"a_missing_line_feed_is_refused", t_a_missing_line_feed_is_refused},
            {"an_unknown_word_is_refused", t_an_unknown_word_is_refused},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused},
            {"too_many_arguments_are_refused", t_too_many_arguments_are_refused},
            {"what_is_no_number_is_refused", t_what_is_no_number_is_refused},
            {"a_number_out_of_range_is_refused", t_a_number_out_of_range_is_refused},
            {"a_bad_word_is_refused", t_a_bad_word_is_refused},
            {"a_control_character_is_refused", t_a_control_character_is_refused},
            {"every_reason_has_its_text", t_every_reason_has_its_text})
