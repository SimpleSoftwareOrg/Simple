#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/tests/passkeys_bench.h"

enum { ANNA = 1, BEN = 2, UNKNOWN_KEY = 77 };

static const passkeys_holder owner = {.person = ANNA, .owner = true};
static const passkeys_holder member = {.person = ANNA, .owner = false};

static const passkeys_key *key_row(uint32_t key) {
    return passkeys_key_of(passkeys_bench_keys(), key);
}

static void t_an_owner_with_one_passkey_can_only_add_another(ctest_t *test) {
    const passkeys_keys *keys;
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA) && passkeys_bench_add(2, BEN));
    keys = passkeys_bench_keys();
    CHECK(test, passkeys_needs_second(keys, owner) && !passkeys_needs_second(keys, member));
    CHECK_EQ_I64(test, passkeys_may_touch(keys, owner, PASSKEYS_TOUCH_OTHER), PASSKEYS_NEEDS_A_SECOND);
    CHECK_EQ_I64(test, passkeys_may_touch(keys, owner, PASSKEYS_TOUCH_ADDS), PASSKEYS_ALLOWED);
    CHECK_EQ_I64(test, passkeys_may_touch(keys, member, PASSKEYS_TOUCH_OTHER), PASSKEYS_ALLOWED);
    CHECK(test, passkeys_bench_add(3, ANNA));
    CHECK(test, !passkeys_needs_second(keys, owner));
    CHECK_EQ_I64(test, passkeys_may_touch(keys, owner, PASSKEYS_TOUCH_OTHER), PASSKEYS_ALLOWED);
}

static void t_an_owner_keeps_two_passkeys_and_a_member_one(ctest_t *test) {
    const passkeys_keys *keys;
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA) && passkeys_bench_add(2, BEN));
    keys = passkeys_bench_keys();
    CHECK_EQ_I64(test, passkeys_may_remove(keys, owner, 1), PASSKEYS_IS_THE_LAST);
    CHECK_EQ_I64(test, passkeys_may_remove(keys, member, 1), PASSKEYS_IS_THE_LAST);
    CHECK(test, passkeys_bench_add(3, ANNA));
    CHECK_EQ_I64(test, passkeys_may_remove(keys, owner, 1), PASSKEYS_NEEDS_A_SECOND);
    CHECK_EQ_I64(test, passkeys_may_remove(keys, member, 1), PASSKEYS_ALLOWED);
    CHECK(test, passkeys_bench_add(4, ANNA));
    CHECK_EQ_I64(test, passkeys_may_remove(keys, owner, 1), PASSKEYS_ALLOWED);
    CHECK_EQ_I64(test, passkeys_may_remove(keys, owner, 2), PASSKEYS_NOT_THEIRS);
    CHECK_EQ_I64(test, passkeys_may_remove(keys, owner, UNKNOWN_KEY), PASSKEYS_NOT_THEIRS);
}

static void t_a_known_id_is_refused_also_for_another_person(ctest_t *test) {
    passkeys_added again = passkeys_bench_adding(2, BEN);
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA));
    CHECK_EQ_I64(test, passkeys_may_add(passkeys_bench_keys(), BEN, passkeys_bench_id(1)), PASSKEYS_ID_KNOWN);
    CHECK_EQ_I64(test, passkeys_bench_add_with(&again, passkeys_bench_id(1), "stolen"), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 1);
    again = passkeys_bench_adding(3, ANNA);
    CHECK_EQ_I64(test, passkeys_bench_add_with(&again, passkeys_bench_id(1), "twice"), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 1);
    CHECK_EQ_U64(test, passkeys_bench_keys()->last, 3);
    CHECK_EQ_U64(test, key_row(1)->person, ANNA);
}

static void t_a_number_is_never_given_twice(ctest_t *test) {
    passkeys_added again = passkeys_bench_adding(2, ANNA);
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA) && passkeys_bench_add(2, ANNA));
    CHECK(test, passkeys_bench_remove(2, ANNA, PASSKEYS_REMOVED_BY_HAND));
    CHECK_EQ_I64(test, passkeys_bench_add_with(&again, passkeys_bench_id(9), "again"), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 1);
}

static void t_a_touch_without_an_act_adds_nothing(ctest_t *test) {
    passkeys_added event = passkeys_bench_adding(1, ANNA);
    event.how = PASSKEYS_BY_TOUCH;
    CHECK(test, passkeys_bench_open(false));
    CHECK_EQ_I64(test, passkeys_bench_add_with(&event, passkeys_bench_id(1), ""), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 0);
    event.key = 2;
    event.act = 40;
    CHECK_EQ_I64(test, passkeys_bench_add_with(&event, passkeys_bench_id(1), ""), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 1);
}

static bool same_bytes(const passkeys_key *row, const passkeys_added *event, passkeys_id key_id) {
    return memcmp(row->point_x, event->point_x, sizeof row->point_x) == 0 &&
           memcmp(row->point_y, event->point_y, sizeof row->point_y) == 0 && row->id_bytes == key_id.length &&
           memcmp(row->key_id, key_id.bytes, key_id.length) == 0;
}

static void t_a_passkey_is_kept_as_it_came(ctest_t *test) {
    passkeys_added event = passkeys_bench_adding(1, ANNA);
    static uint8_t longest[PASSKEYS_ID_MOST];
    static const char name[] = "0123456789abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz01234567";
    memset(event.point_x, 7, sizeof event.point_x);
    memset(event.point_y, 8, sizeof event.point_y);
    memset(longest, 9, sizeof longest);
    event.name_held = PASSKEYS_SEALED;
    event.seal_version = 3;
    event.flags = 29;
    CHECK(test, passkeys_bench_open(false));
    CHECK_EQ_I64(test, passkeys_bench_add_with(&event, (passkeys_id){longest, sizeof longest}, name), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 1);
    const passkeys_key *row = key_row(1);
    CHECK(test, same_bytes(row, &event, (passkeys_id){longest, sizeof longest}));
    CHECK(test, row->name_bytes == sizeof name - 1u && memcmp(row->name, name, sizeof name - 1u) == 0);
    CHECK_EQ_U64(test, row->name_held, PASSKEYS_SEALED);
    CHECK_EQ_U64(test, row->seal_version, 3);
    CHECK_EQ_U64(test, row->flags, 29);
    CHECK_EQ_U64(test, row->person, ANNA);
    CHECK_EQ_U64(test, row->counter, 1);
    CHECK_EQ_I64(test, row->used_us, 0);
}

static void t_the_9th_passkey_of_a_person_and_the_513th_are_refused(ctest_t *test) {
    passkeys_added event = passkeys_bench_adding(9, 1);
    CHECK(test, passkeys_bench_open(false));
    for (uint32_t key = 1; key <= PASSKEYS_KEYS_PER_PERSON; key++) CHECK(test, passkeys_bench_add(key, 1));
    CHECK_EQ_I64(test, passkeys_may_add(passkeys_bench_keys(), 1, passkeys_bench_id(9)), PASSKEYS_PERSON_FULL);
    CHECK_EQ_I64(test, passkeys_bench_add_with(&event, passkeys_bench_id(9), ""), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, PASSKEYS_KEYS_PER_PERSON);
    for (uint32_t key = 10; key < PASSKEYS_KEYS_MOST + 2; key++) CHECK(test, passkeys_bench_add(key, key));
    event = passkeys_bench_adding(1000, BEN);
    CHECK_EQ_I64(test, passkeys_may_add(passkeys_bench_keys(), BEN, passkeys_bench_id(1000)), PASSKEYS_ALL_FULL);
    CHECK_EQ_I64(test, passkeys_bench_add_with(&event, passkeys_bench_id(1000), ""), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, PASSKEYS_KEYS_MOST);
    CHECK(test, key_row(1) != NULL && key_row(1000) == NULL);
}

static void t_a_use_moves_the_day_and_the_counter_only_forward(ctest_t *test) {
    int64_t now = passkeys_bench_t0;
    passkeys_used event = {.key = 1, .person = ANNA, .counter = 8, .purpose = PASSKEYS_FOR_SIGN_IN, .flags = 5};
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA));
    CHECK_EQ_I64(test, passkeys_bench_step(PASSKEYS_BENCH_USED, &event, sizeof event, now), EVTEST_OK);
    CHECK(test, key_row(1)->used_us == now && key_row(1)->counter == 8u && key_row(1)->flags == 5u);
    event.counter = 3;
    CHECK_EQ_I64(test, passkeys_bench_step(PASSKEYS_BENCH_USED, &event, sizeof event, now - 1), EVTEST_OK);
    CHECK(test, key_row(1)->used_us == now && key_row(1)->counter == 8u);
    event = (passkeys_used){.key = 1, .person = BEN, .counter = 90, .purpose = PASSKEYS_FOR_ACT};
    CHECK_EQ_I64(test, passkeys_bench_step(PASSKEYS_BENCH_USED, &event, sizeof event, now + 1), EVTEST_OK);
    CHECK(test, key_row(1)->used_us == now && key_row(1)->counter == 8u);
}

static void t_the_number_in_a_refusal_is_added_up(ctest_t *test) {
    int64_t morning = passkeys_bench_t0 / passkeys_bench_day_us * passkeys_bench_day_us;
    int64_t evening = morning + passkeys_bench_day_us - 1;
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA) && passkeys_bench_add(2, BEN));
    CHECK(test, passkeys_bench_refuse(1, 1, morning) && passkeys_bench_refuse(1, 999, evening));
    CHECK(test, passkeys_bench_refuse(2, 5, evening) && passkeys_bench_refuse(0, 7, evening));
    CHECK_EQ_U64(test, passkeys_refused_on(key_row(1), evening), 1000);
    CHECK_EQ_U64(test, passkeys_refused_on(key_row(2), evening), 5);
    CHECK_EQ_U64(test, passkeys_refused_on(key_row(1), evening + 1), 0);
}

static void t_a_new_day_of_refusals_begins_again(ctest_t *test) {
    int64_t midnight = passkeys_bench_t0 / passkeys_bench_day_us * passkeys_bench_day_us;
    CHECK(test, passkeys_bench_open(false) && passkeys_bench_add(1, ANNA));
    CHECK(test, passkeys_bench_refuse(1, 9, midnight - 1) && passkeys_bench_refuse(1, 2, midnight));
    CHECK_EQ_U64(test, passkeys_refused_on(key_row(1), midnight), 2);
    CHECK(test, passkeys_bench_refuse(1, 3, INT64_MIN));
    CHECK_EQ_U64(test, passkeys_refused_on(key_row(1), midnight), 5);
    CHECK(test, passkeys_bench_refuse(1, UINT32_MAX, midnight));
    CHECK_EQ_U64(test, passkeys_refused_on(key_row(1), INT64_MIN), UINT32_MAX);
}

CTEST_SUITE("passkeys_keys",
            {"an_owner_with_one_passkey_can_only_add_another", t_an_owner_with_one_passkey_can_only_add_another},
            {"an_owner_keeps_two_passkeys_and_a_member_one", t_an_owner_keeps_two_passkeys_and_a_member_one},
            {"a_known_id_is_refused_also_for_another_person", t_a_known_id_is_refused_also_for_another_person},
            {"a_number_is_never_given_twice", t_a_number_is_never_given_twice},
            {"a_touch_without_an_act_adds_nothing", t_a_touch_without_an_act_adds_nothing},
            {"a_passkey_is_kept_as_it_came", t_a_passkey_is_kept_as_it_came},
            {"the_9th_passkey_of_a_person_and_the_513th_are_refused", t_the_9th_passkey_of_a_person_and_the_513th_are_refused},
            {"a_use_moves_the_day_and_the_counter_only_forward", t_a_use_moves_the_day_and_the_counter_only_forward},
            {"the_number_in_a_refusal_is_added_up", t_the_number_in_a_refusal_is_added_up},
            {"a_new_day_of_refusals_begins_again", t_a_new_day_of_refusals_begins_again})
