#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personmark/personmark.h"
#include "lib/fmt/personmark/tests/personmark_kit.h"

enum { APPLICATIONS = 2, STEPS = 3, ORDERS = 1 << STEPS, STATES = STEPS + 1, LONG_KEY_BYTES = PERSONMARK_KEY_BYTES + 1 };

typedef struct running_mark {
    uint8_t bytes[PERSONMARK_BYTES];
    bool old_key;
} running_mark;

typedef struct key_change {
    unsigned steps_done[APPLICATIONS];
    running_mark marks[(STATES * APPLICATIONS) * APPLICATIONS];
    size_t mark_count;
} key_change;

static const char ada[] = "ada@club.example";

static bool made(const personmark_keys *keys, uint8_t *mark) {
    return personmark_make(keys, personmark_kit_version, core_str_from_cstr(ada), mark);
}

static bool known(const personmark_keys *keys, const uint8_t *mark) {
    return personmark_is(keys, mark, personmark_kit_version, core_str_from_cstr(ada));
}

static void key_missing(ctest_t *test, const personmark_keys *keys, const uint8_t *mark_of_zero_key) {
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, !made(keys, mark));
    CHECK(test, !known(keys, mark));
    CHECK(test, !known(keys, mark_of_zero_key));
}

static void t_without_the_key(ctest_t *test) {
    static const uint8_t zeros[LONG_KEY_BYTES];
    personmark_keys zero_key = personmark_kit_keys(zeros, NULL);
    personmark_keys missing[] = {
        {.current = {NULL, 0u}},
        {.current = {NULL, PERSONMARK_KEY_BYTES}, .other = {NULL, PERSONMARK_KEY_BYTES}},
        {.current = {zeros, 0u}, .other = {zeros, 0u}},
        {.current = {zeros, PERSONMARK_KEY_BYTES - 1u}, .other = {zeros, PERSONMARK_KEY_BYTES - 1u}},
        {.current = {zeros, LONG_KEY_BYTES}, .other = {zeros, LONG_KEY_BYTES}},
    };
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, made(&zero_key, mark));
    for (size_t index = 0; index < sizeof missing / sizeof missing[0]; index++) {
        key_missing(test, &missing[index], mark);
    }
    key_missing(test, NULL, mark);
}

static void t_another_key(ctest_t *test) {
    personmark_keys first = personmark_kit_keys(personmark_kit_old_key, NULL);
    personmark_keys second = personmark_kit_keys(personmark_kit_new_key, NULL);
    uint8_t first_mark[PERSONMARK_BYTES];
    uint8_t second_mark[PERSONMARK_BYTES];
    CHECK(test, made(&first, first_mark));
    CHECK(test, made(&second, second_mark));
    CHECK(test, memcmp(first_mark, second_mark, PERSONMARK_BYTES) != 0);
    CHECK(test, !known(&second, first_mark));
    CHECK(test, !known(&first, second_mark));
}

static void t_each_key_by_itself(ctest_t *test) {
    personmark_keys old_only = personmark_kit_keys(personmark_kit_old_key, NULL);
    personmark_keys as_other = personmark_kit_keys(NULL, personmark_kit_old_key);
    uint8_t mark[PERSONMARK_BYTES];
    uint8_t nothing[PERSONMARK_BYTES];
    CHECK(test, made(&old_only, mark));
    CHECK(test, known(&as_other, mark));
    CHECK(test, !made(&as_other, nothing));
}

static personmark_keys keys_after(unsigned steps_done) {
    const personmark_keys states[STATES] = {
        personmark_kit_keys(personmark_kit_old_key, NULL),
        personmark_kit_keys(personmark_kit_old_key, personmark_kit_new_key),
        personmark_kit_keys(personmark_kit_new_key, personmark_kit_old_key),
        personmark_kit_keys(personmark_kit_new_key, NULL),
    };
    return states[steps_done];
}

static void releases_begin(ctest_t *test, key_change *change) {
    for (size_t place = 0; place < APPLICATIONS; place++) {
        personmark_keys keys = keys_after(change->steps_done[place]);
        running_mark *mark = &change->marks[change->mark_count];
        CHECK(test, made(&keys, mark->bytes));
        mark->old_key = change->steps_done[place] < 2u;
        change->mark_count++;
    }
}

static void marks_known(ctest_t *test, const key_change *change) {
    for (size_t place = 0; place < APPLICATIONS; place++) {
        personmark_keys keys = keys_after(change->steps_done[place]);
        bool old_key_gone = change->steps_done[place] == STEPS;
        for (size_t index = 0; index < change->mark_count; index++) {
            const running_mark *mark = &change->marks[index];
            CHECK(test, known(&keys, mark->bytes) == !(old_key_gone && mark->old_key));
        }
    }
}

static void t_change_of_the_key(ctest_t *test) {
    static key_change change;
    for (unsigned order = 0; order < ORDERS; order++) {
        memset(&change, 0, sizeof change);
        releases_begin(test, &change);
        marks_known(test, &change);
        for (unsigned move = 0; move < STEPS * APPLICATIONS; move++) {
            unsigned first = (order >> (move / APPLICATIONS)) & 1u;
            change.steps_done[(first + move) % APPLICATIONS]++;
            releases_begin(test, &change);
            marks_known(test, &change);
        }
        CHECK(test, change.steps_done[0] == STEPS && change.steps_done[1] == STEPS);
    }
}

static void t_step_left_out(ctest_t *test) {
    personmark_keys ahead = keys_after(2u);
    personmark_keys behind = keys_after(0u);
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, made(&ahead, mark));
    CHECK(test, !known(&behind, mark));
}

CTEST_SUITE("personmark_keys",
            {"without_the_key_no_mark_is_made_or_tested", t_without_the_key},
            {"another_key_gives_another_mark", t_another_key},
            {"each_key_counts_by_itself", t_each_key_by_itself},
            {"a_change_of_the_key_loses_nobody", t_change_of_the_key},
            {"without_the_first_step_a_person_is_lost", t_step_left_out})
