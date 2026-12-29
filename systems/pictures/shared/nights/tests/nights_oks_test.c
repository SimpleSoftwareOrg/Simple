#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

static uint8_t oks_facts[4][NIGHTS_HASH_BYTES];

static void oks_change(const char *name, uint32_t slot) {
    nights_bench_name(1, name);
    (void)nights_bench_hash(1, oks_facts[slot]);
}

static void oks_open(const char *name) {
    nights_bench_open();
    nights_bench_event(1, 200);
    nights_bench_lineup(1, "Ada", 3);
    oks_change(name, 0);
}

static const nights_ok *oks_kept(uint32_t slot) {
    return nights_ok_of(nights_bench_night(1), oks_facts[slot]);
}

static void t_the_facts_at_the_ok_are_kept(ctest_t *test) {
    oks_open("Before");
    nights_bench_ok(1, oks_facts[0]);
    nights_bench_name(1, "After");
    nights_bench_lineup(1, "Bo", 2);
    const nights_ok *kept = oks_kept(0);
    CHECK(test, kept != NULL && kept->start_s == 200 * 86400 - 21600);
    CHECK(test, kept != NULL && kept->name_bytes == 6 && memcmp(kept->name, "Before", 6) == 0);
    CHECK(test, kept != NULL && kept->djs_bytes == 3 && memcmp(kept->djs, "Ada", 3) == 0);
}

static void t_an_ok_for_other_facts_keeps_nothing(ctest_t *test) {
    oks_open("Before");
    nights_bench_name(1, "After");
    nights_bench_ok(1, oks_facts[0]);
    CHECK(test, oks_kept(0) == NULL && nights_bench_night(1)->oks[0].held == 0);
}

static void t_the_last_two_oks_are_kept(ctest_t *test) {
    oks_open("One");
    nights_bench_ok(1, oks_facts[0]);
    oks_change("Two", 1);
    nights_bench_ok(1, oks_facts[1]);
    CHECK(test, oks_kept(0) != NULL && oks_kept(1) != NULL);
    oks_change("Three", 2);
    nights_bench_ok(1, oks_facts[2]);
    CHECK(test, oks_kept(0) == NULL && oks_kept(1) != NULL && oks_kept(2) != NULL);
}

static void t_an_ok_with_the_same_facts_again_drops_nothing(ctest_t *test) {
    oks_open("One");
    nights_bench_ok(1, oks_facts[0]);
    oks_change("Two", 1);
    nights_bench_ok(1, oks_facts[1]);
    nights_bench_ok(1, oks_facts[1]);
    CHECK(test, oks_kept(0) != NULL && oks_kept(1) != NULL);
    oks_change("One", 0);
    nights_bench_ok(1, oks_facts[0]);
    CHECK(test, oks_kept(0) == &nights_bench_night(1)->oks[0] && oks_kept(1) != NULL);
}

static void oks_send(const sets_ok_given *event, const sets_ok_record *record, uint32_t record_bytes) {
    static _Alignas(8) unsigned char payload[sizeof(sets_ok_given) + sizeof(sets_ok_record)];
    memcpy(payload, event, sizeof *event);
    memcpy(payload + sizeof *event, record, record_bytes);
    uint32_t fixed = sizeof *event;
    (void)nights_bench_fold(SETS_OK_GIVEN, payload, fixed + record_bytes);
}

static sets_ok_record oks_record(void) {
    sets_ok_record record = {.subject_kind = SETS_SUBJECT_NIGHT, .size_count = 1, .sizes = {SETS_SIZE_PORTRAIT}};
    nights_bench_id(1, record.subject);
    memcpy(record.facts, oks_facts[0], sizeof record.facts);
    return record;
}

static void t_a_bad_ok_keeps_nothing_and_is_counted(ctest_t *test) {
    sets_ok_given event = {.number = 1, .person = 7, .set_count = 1};
    oks_open("One");
    sets_ok_record record = oks_record();
    event.person = 0;
    oks_send(&event, &record, sizeof record);
    event.person = 7;
    event.set_count = 2;
    oks_send(&event, &record, sizeof record);
    event.set_count = 0;
    oks_send(&event, &record, 0);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 3);
    CHECK(test, oks_kept(0) == NULL);
}

static void oks_send_bad(uint8_t kind, uint8_t sizes, uint8_t size) {
    sets_ok_given event = {.number = 1, .person = 7, .set_count = 1};
    sets_ok_record record = oks_record();
    record.subject_kind = kind;
    record.size_count = sizes;
    record.sizes[0] = size;
    oks_send(&event, &record, sizeof record);
}

static void t_a_bad_record_spoils_its_ok(ctest_t *test) {
    oks_open("One");
    oks_send_bad(4, 1, SETS_SIZE_PORTRAIT);
    oks_send_bad(SETS_SUBJECT_NIGHT, 0, SETS_SIZE_PORTRAIT);
    oks_send_bad(SETS_SUBJECT_NIGHT, 9, SETS_SIZE_PORTRAIT);
    oks_send_bad(SETS_SUBJECT_NIGHT, 1, 11);
    oks_send_bad(SETS_SUBJECT_WEEK, 1, SETS_SIZE_PORTRAIT);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 5);
    CHECK(test, oks_kept(0) == NULL);
}

static void t_an_ok_for_a_night_not_held_is_ignored(ctest_t *test) {
    oks_open("One");
    nights_bench_ok(2, oks_facts[0]);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 0);
    CHECK(test, nights_bench_night(2) == NULL && oks_kept(0) == NULL);
}

CTEST_SUITE("nights_oks",
            {"the_facts_at_the_ok_are_kept", t_the_facts_at_the_ok_are_kept},
            {"an_ok_for_other_facts_keeps_nothing", t_an_ok_for_other_facts_keeps_nothing},
            {"the_last_two_oks_are_kept", t_the_last_two_oks_are_kept},
            {"an_ok_with_the_same_facts_again_drops_nothing", t_an_ok_with_the_same_facts_again_drops_nothing},
            {"a_bad_ok_keeps_nothing_and_is_counted", t_a_bad_ok_keeps_nothing_and_is_counted},
            {"a_bad_record_spoils_its_ok", t_a_bad_record_spoils_its_ok},
            {"an_ok_for_a_night_not_held_is_ignored", t_an_ok_for_a_night_not_held_is_ignored})
