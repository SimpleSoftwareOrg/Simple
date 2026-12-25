#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_checks.h"

enum { START = 2, NEWS = 0, QUESTION = 7, PERSON = 12, HELD = 40, OTHER = 46, VERSION = 1 };

static uint64_t conn_of(uint64_t start, uint32_t counter) {
    return start << CALLER_START_PLACE | counter;
}

static caller_ask_sealed bare_ask(void) {
    return (caller_ask_sealed){.conn = conn_of(START, QUESTION), .address_digest = {1}, .digest_key = 1, .key_sort = CALLER_KEY_OF_WAITING,
                               .caller = CALLER_IS_PERSON};
}

static caller_ask_sealed full_ask(void) {
    caller_ask_sealed ask = bare_ask();
    ask.waiting = HELD;
    ask.address_bytes = 52;
    ask.name_bytes = 40;
    ask.seal_version = VERSION;
    return ask;
}

static caller_known_sealed bare_known(void) {
    return (caller_known_sealed){.conn = conn_of(START, NEWS), .address_digest = {1}, .person = PERSON, .digest_key = 1,
                                 .key_sort = CALLER_KEY_OF_PERSON};
}

static caller_known_sealed full_known(void) {
    caller_known_sealed known = bare_known();
    known.address_bytes = 52;
    known.name_bytes = 40;
    known.seal_version = VERSION;
    return known;
}

static caller_refused_sealed bare_refused(void) {
    return (caller_refused_sealed){.conn = conn_of(START, QUESTION), .address_digest = {1}, .digest_key = 1, .reason = CALLER_NOT_ADDED};
}

static bool ask_with(uint16_t address_bytes, uint16_t name_bytes, uint8_t seal_version, uint32_t waiting) {
    caller_ask_sealed ask = bare_ask();
    ask.address_bytes = address_bytes;
    ask.name_bytes = name_bytes;
    ask.seal_version = seal_version;
    ask.waiting = waiting;
    return caller_ask_sealed_sound(&ask);
}

static bool known_with(uint16_t address_bytes, uint16_t name_bytes, uint8_t seal_version) {
    caller_known_sealed known = bare_known();
    known.address_bytes = address_bytes;
    known.name_bytes = name_bytes;
    known.seal_version = seal_version;
    return caller_known_sealed_sound(&known);
}

static bool known_under(uint8_t key_sort, uint32_t waiting, uint32_t waiting_free) {
    caller_known_sealed bare = bare_known();
    caller_known_sealed full = full_known();
    bare.key_sort = key_sort;
    bare.waiting = waiting;
    bare.waiting_free = waiting_free;
    full.key_sort = key_sort;
    full.waiting = waiting;
    full.waiting_free = waiting_free;
    return caller_known_sealed_sound(&bare) && caller_known_sealed_sound(&full);
}

static bool any_under(uint8_t key_sort, uint32_t waiting) {
    caller_known_sealed bare = bare_known();
    caller_known_sealed full = full_known();
    bare.key_sort = key_sort;
    bare.waiting = waiting;
    full.key_sort = key_sort;
    full.waiting = waiting;
    return caller_known_sealed_sound(&bare) || caller_known_sealed_sound(&full);
}

static void t_a_text_that_is_not_sealed_is_refused(ctest_t *test) {
    CHECK(test, ask_with(52, 40, VERSION, HELD));
    CHECK(test, !ask_with(52, 40, 0, HELD));
    CHECK(test, !ask_with(52, 0, 0, HELD));
    CHECK(test, known_with(52, 40, VERSION));
    CHECK(test, !known_with(52, 40, 0));
    CHECK(test, !known_with(52, 0, 0));
    CHECK(test, !known_with(0, 40, 0));
}

static void t_a_text_shorter_than_its_seal_is_refused(ctest_t *test) {
    for (uint16_t bytes = 1; bytes <= CALLER_SEAL_ADDS; bytes++) {
        CHECK(test, !ask_with(bytes, 0, VERSION, HELD));
        CHECK(test, !ask_with(52, bytes, VERSION, HELD));
        CHECK(test, !known_with(bytes, 0, VERSION));
        CHECK(test, !known_with(0, bytes, VERSION));
    }
    CHECK(test, ask_with(29, 29, VERSION, HELD));
    CHECK(test, known_with(29, 29, VERSION));
}

static void t_a_version_without_a_text_is_refused(ctest_t *test) {
    CHECK(test, !ask_with(0, 0, VERSION, 0));
    CHECK(test, !known_with(0, 0, VERSION));
    CHECK(test, known_with(0, 0, 0));
}

static void t_a_question_without_a_text_is_good(ctest_t *test) {
    CHECK(test, ask_with(0, 0, 0, 0));
    CHECK(test, !ask_with(0, 0, 0, HELD));
    CHECK(test, !ask_with(52, 40, VERSION, 0));
    CHECK(test, !ask_with(52, 0, VERSION, 0));
}

static void t_a_name_alone_is_good_in_the_answer_and_not_in_the_question(ctest_t *test) {
    CHECK(test, known_with(0, 40, VERSION));
    CHECK(test, known_with(52, 0, VERSION));
    CHECK(test, ask_with(52, 0, VERSION, HELD));
    CHECK(test, !ask_with(0, 40, VERSION, HELD));
    CHECK(test, !ask_with(0, 40, VERSION, 0));
}

static void t_a_waiting_key_is_named_without_a_text(ctest_t *test) {
    CHECK(test, known_under(CALLER_KEY_OF_WAITING, HELD, 0));
    CHECK(test, known_under(CALLER_KEY_OF_PERSON, 0, 0));
    CHECK(test, !any_under(CALLER_KEY_OF_PERSON, HELD));
    CHECK(test, !any_under(CALLER_KEY_OF_WAITING, 0));
}

static void t_only_two_sorts_of_keys_are_good(ctest_t *test) {
    static const uint8_t others[] = {0, 2, 4, UINT8_MAX};
    for (size_t index = 0; index < sizeof others; index++) {
        CHECK(test, !any_under(others[index], 0));
        CHECK(test, !any_under(others[index], HELD));
    }
}

static void t_two_keys_in_one_answer(ctest_t *test) {
    CHECK(test, known_under(CALLER_KEY_OF_WAITING, HELD, OTHER));
    CHECK(test, known_under(CALLER_KEY_OF_PERSON, 0, HELD));
    caller_known_sealed known = bare_known();
    known.key_sort = CALLER_KEY_OF_WAITING;
    known.waiting = HELD;
    known.waiting_free = HELD;
    CHECK(test, !caller_known_sealed_sound(&known));
}

static void t_a_caller_who_is_only_claimed_asks_nothing(ctest_t *test) {
    for (uint8_t number = CALLER_IS_PERSON; number <= CALLER_IS_PROGRAM; number++) {
        caller_ask_sealed bare = bare_ask();
        caller_ask_sealed full = full_ask();
        bare.caller = number;
        full.caller = number;
        CHECK_EQ_I64(test, caller_ask_sealed_sound(&bare), number != CALLER_IS_CLAIMED);
        CHECK_EQ_I64(test, caller_ask_sealed_sound(&full), number != CALLER_IS_CLAIMED);
    }
}

static void t_news_names_its_start(ctest_t *test) {
    caller_ask_sealed ask = bare_ask();
    caller_known_sealed known = bare_known();
    caller_refused_sealed refused = bare_refused();
    CHECK(test, caller_ask_sealed_sound(&ask) && caller_known_sealed_sound(&known) && caller_refused_sealed_sound(&refused));
    ask.conn = conn_of(START, NEWS);
    known.conn = conn_of(START, QUESTION);
    refused.conn = conn_of(START, NEWS);
    CHECK(test, !caller_ask_sealed_sound(&ask));
    CHECK(test, caller_known_sealed_sound(&known));
    CHECK(test, !caller_refused_sealed_sound(&refused));
}

static void t_a_digest_of_zeros_is_refused(ctest_t *test) {
    for (size_t place = 0; place <= CALLER_DIGEST_BYTES; place++) {
        caller_ask_sealed ask = bare_ask();
        caller_known_sealed known = bare_known();
        caller_refused_sealed refused = bare_refused();
        uint8_t digest[CALLER_DIGEST_BYTES] = {0};
        bool good = place < CALLER_DIGEST_BYTES;
        if (good) digest[place] = 0x80;
        memcpy(ask.address_digest, digest, sizeof digest);
        memcpy(known.address_digest, digest, sizeof digest);
        memcpy(refused.address_digest, digest, sizeof digest);
        CHECK_EQ_I64(test, caller_ask_sealed_sound(&ask), good);
        CHECK_EQ_I64(test, caller_known_sealed_sound(&known), good);
        CHECK_EQ_I64(test, caller_refused_sealed_sound(&refused), good);
    }
}

static void t_a_line_of_another_start_is_seen(ctest_t *test) {
    CHECK(test, caller_is_of_start(conn_of(START, NEWS), START));
    CHECK(test, caller_is_of_start(conn_of(START, UINT32_MAX), START));
    CHECK(test, !caller_is_of_start(conn_of(START - 1, QUESTION), START));
    CHECK(test, !caller_is_of_start(conn_of(START + 1, NEWS), START));
    CHECK(test, !caller_is_of_start(QUESTION, 0));
    CHECK(test, !caller_is_of_start(conn_of(START, QUESTION), conn_of(1, START)));
}

CTEST_SUITE("caller_checks",
            {"a_text_that_is_not_sealed_is_refused", t_a_text_that_is_not_sealed_is_refused},
            {"a_text_shorter_than_its_seal_is_refused", t_a_text_shorter_than_its_seal_is_refused},
            {"a_version_without_a_text_is_refused", t_a_version_without_a_text_is_refused},
            {"a_question_without_a_text_is_good", t_a_question_without_a_text_is_good},
            {"a_name_alone_is_good_in_the_answer_and_not_in_the_question", t_a_name_alone_is_good_in_the_answer_and_not_in_the_question},
            {"a_waiting_key_is_named_without_a_text", t_a_waiting_key_is_named_without_a_text},
            {"only_two_sorts_of_keys_are_good", t_only_two_sorts_of_keys_are_good},
            {"two_keys_in_one_answer", t_two_keys_in_one_answer},
            {"a_caller_who_is_only_claimed_asks_nothing", t_a_caller_who_is_only_claimed_asks_nothing},
            {"news_names_its_start", t_news_names_its_start},
            {"a_digest_of_zeros_is_refused", t_a_digest_of_zeros_is_refused},
            {"a_line_of_another_start_is_seen", t_a_line_of_another_start_is_seen})
