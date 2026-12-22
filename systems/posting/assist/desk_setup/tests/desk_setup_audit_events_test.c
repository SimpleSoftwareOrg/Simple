#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

typedef struct desk_setup_audit_events_added_case {
    uint32_t person;
    uint16_t name_bytes;
    uint16_t email_bytes;
    uint32_t tail_len;
    int64_t time_us;
} desk_setup_audit_events_added_case;

typedef struct desk_setup_audit_events_email_case {
    uint32_t person;
    uint16_t email_bytes;
    uint16_t pad;
    uint32_t tail_len;
    int64_t time_us;
} desk_setup_audit_events_email_case;

typedef struct desk_setup_audit_events_seeded_case {
    uint8_t count;
    uint8_t email_1_bytes;
    uint8_t email_2_bytes;
    uint8_t email_3_bytes;
    uint8_t email_4_bytes;
    uint8_t reserved_first;
    uint8_t pad[2];
    uint32_t tail_len;
    int64_t time_us;
} desk_setup_audit_events_seeded_case;

static desk_setup_state desk_setup_audit_events_state;
static desk_setup_state desk_setup_audit_events_saved;
static unsigned char desk_setup_audit_events_payload[160];

static void desk_setup_audit_events_reset(void) {
    memset(&desk_setup_audit_events_state, 0, sizeof desk_setup_audit_events_state);
}

static void desk_setup_audit_events_save(void) {
    memcpy(&desk_setup_audit_events_saved, &desk_setup_audit_events_state,
           sizeof desk_setup_audit_events_state);
}

static bool desk_setup_audit_events_same(void) {
    return memcmp(&desk_setup_audit_events_saved, &desk_setup_audit_events_state,
                  sizeof desk_setup_audit_events_state) == 0;
}

static bool desk_setup_audit_events_unapplied_bumped(void) {
    uint32_t before = desk_setup_audit_events_saved.unapplied;
    uint32_t after = desk_setup_audit_events_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_setup_audit_events_state.unapplied = before;
    same = desk_setup_audit_events_same();
    desk_setup_audit_events_state.unapplied = after;
    return same;
}

static void desk_setup_audit_events_added(ctest_t *test, const desk_setup_audit_events_added_case *spec) {
    people_added item = {.person = spec->person, .name_bytes = spec->name_bytes,
                         .email_bytes = spec->email_bytes};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = 8u + spec->tail_len,
                    .time_us = spec->time_us};
    bool result;
    desk_setup_audit_events_reset();
    memcpy(desk_setup_audit_events_payload, &item, sizeof item);
    if (spec->tail_len > 0u) memset(desk_setup_audit_events_payload + 8u, 0x61, spec->tail_len);
    desk_setup_audit_events_save();
    result = desk_setup_fold(&desk_setup_audit_events_state, &head, desk_setup_audit_events_payload);
    CHECK(test, result);
    CHECK(test, desk_setup_audit_events_unapplied_bumped());
}

static void desk_setup_audit_events_email(ctest_t *test, const desk_setup_audit_events_email_case *spec) {
    people_email_set item = {.person = spec->person, .email_bytes = spec->email_bytes};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .len = 8u + spec->tail_len,
                    .time_us = spec->time_us};
    bool result;
    desk_setup_audit_events_reset();
    memcpy(desk_setup_audit_events_payload, &item, sizeof item);
    if (spec->tail_len > 0u) memset(desk_setup_audit_events_payload + 8u, 0x61, spec->tail_len);
    desk_setup_audit_events_save();
    result = desk_setup_fold(&desk_setup_audit_events_state, &head, desk_setup_audit_events_payload);
    CHECK(test, result);
    CHECK(test, desk_setup_audit_events_unapplied_bumped());
}

static void desk_setup_audit_events_seeded(ctest_t *test, const desk_setup_audit_events_seeded_case *spec) {
    people_owners_seeded item = {.count = spec->count, .email_1_bytes = spec->email_1_bytes,
                                 .email_2_bytes = spec->email_2_bytes, .email_3_bytes = spec->email_3_bytes,
                                 .email_4_bytes = spec->email_4_bytes};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .len = 8u + spec->tail_len,
                    .time_us = spec->time_us};
    bool result;
    item.reserved[0] = spec->reserved_first;
    desk_setup_audit_events_reset();
    memcpy(desk_setup_audit_events_payload, &item, sizeof item);
    if (spec->tail_len > 0u) memset(desk_setup_audit_events_payload + 8u, 0x61, spec->tail_len);
    desk_setup_audit_events_save();
    result = desk_setup_fold(&desk_setup_audit_events_state, &head, desk_setup_audit_events_payload);
    CHECK(test, result);
    CHECK(test, desk_setup_audit_events_unapplied_bumped());
}

static void t_desk_setup_audit_added_person_zero(ctest_t *test) {
    static const desk_setup_audit_events_added_case item = {
        .person = 0u, .name_bytes = 1u, .email_bytes = 3u, .tail_len = 4u, .time_us = 100};
    desk_setup_audit_events_added(test, &item);
}

static void t_desk_setup_audit_added_person_129(ctest_t *test) {
    static const desk_setup_audit_events_added_case item = {
        .person = 129u, .name_bytes = 1u, .email_bytes = 3u, .tail_len = 4u, .time_us = 100};
    desk_setup_audit_events_added(test, &item);
}

static void t_desk_setup_audit_added_name_65(ctest_t *test) {
    static const desk_setup_audit_events_added_case item = {
        .person = 1u, .name_bytes = 65u, .email_bytes = 3u, .tail_len = 68u, .time_us = 100};
    desk_setup_audit_events_added(test, &item);
}

static void t_desk_setup_audit_added_email_65(ctest_t *test) {
    static const desk_setup_audit_events_added_case item = {
        .person = 1u, .name_bytes = 1u, .email_bytes = 65u, .tail_len = 66u, .time_us = 100};
    desk_setup_audit_events_added(test, &item);
}

static void t_desk_setup_audit_added_tail_short(ctest_t *test) {
    static const desk_setup_audit_events_added_case item = {
        .person = 1u, .name_bytes = 1u, .email_bytes = 3u, .tail_len = 3u, .time_us = 100};
    desk_setup_audit_events_added(test, &item);
}

static void t_desk_setup_audit_added_tail_long(ctest_t *test) {
    static const desk_setup_audit_events_added_case item = {
        .person = 1u, .name_bytes = 1u, .email_bytes = 3u, .tail_len = 5u, .time_us = 100};
    desk_setup_audit_events_added(test, &item);
}

static void t_desk_setup_audit_email_person_zero(ctest_t *test) {
    static const desk_setup_audit_events_email_case item = {
        .person = 0u, .email_bytes = 3u, .tail_len = 3u, .time_us = 100};
    desk_setup_audit_events_email(test, &item);
}

static void t_desk_setup_audit_email_person_129(ctest_t *test) {
    static const desk_setup_audit_events_email_case item = {
        .person = 129u, .email_bytes = 3u, .tail_len = 3u, .time_us = 100};
    desk_setup_audit_events_email(test, &item);
}

static void t_desk_setup_audit_email_65(ctest_t *test) {
    static const desk_setup_audit_events_email_case item = {
        .person = 1u, .email_bytes = 65u, .tail_len = 65u, .time_us = 100};
    desk_setup_audit_events_email(test, &item);
}

static void t_desk_setup_audit_email_tail_mismatch(ctest_t *test) {
    static const desk_setup_audit_events_email_case item = {
        .person = 1u, .email_bytes = 3u, .tail_len = 2u, .time_us = 100};
    desk_setup_audit_events_email(test, &item);
}

static void t_desk_setup_audit_removed_person_zero(ctest_t *test) {
    people_removed item = {.person = 0u};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = 8u, .time_us = 100};
    bool result;
    desk_setup_audit_events_reset();
    desk_setup_audit_events_save();
    result = desk_setup_fold(&desk_setup_audit_events_state, &head, &item);
    CHECK(test, result);
    CHECK(test, desk_setup_audit_events_unapplied_bumped());
}

static void t_desk_setup_audit_removed_person_129(ctest_t *test) {
    people_removed item = {.person = 129u};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = 8u, .time_us = 100};
    bool result;
    desk_setup_audit_events_reset();
    desk_setup_audit_events_save();
    result = desk_setup_fold(&desk_setup_audit_events_state, &head, &item);
    CHECK(test, result);
    CHECK(test, desk_setup_audit_events_unapplied_bumped());
}

static void t_desk_setup_audit_seeded_count_5(ctest_t *test) {
    static const desk_setup_audit_events_seeded_case item = {
        .count = 5u, .tail_len = 0u, .time_us = 100};
    desk_setup_audit_events_seeded(test, &item);
}

static void t_desk_setup_audit_seeded_reserved_nonzero(ctest_t *test) {
    static const desk_setup_audit_events_seeded_case item = {
        .count = 1u, .email_1_bytes = 3u, .reserved_first = 1u, .tail_len = 3u, .time_us = 100};
    desk_setup_audit_events_seeded(test, &item);
}

static void t_desk_setup_audit_seeded_email_len_2(ctest_t *test) {
    static const desk_setup_audit_events_seeded_case item = {
        .count = 1u, .email_1_bytes = 2u, .tail_len = 2u, .time_us = 100};
    desk_setup_audit_events_seeded(test, &item);
}

static void t_desk_setup_audit_seeded_email_len_65(ctest_t *test) {
    static const desk_setup_audit_events_seeded_case item = {
        .count = 1u, .email_1_bytes = 65u, .tail_len = 65u, .time_us = 100};
    desk_setup_audit_events_seeded(test, &item);
}

static void t_desk_setup_audit_seeded_unused_slot_nonzero(ctest_t *test) {
    static const desk_setup_audit_events_seeded_case item = {
        .count = 1u, .email_1_bytes = 3u, .email_2_bytes = 3u, .tail_len = 6u, .time_us = 100};
    desk_setup_audit_events_seeded(test, &item);
}

static void t_desk_setup_audit_seeded_sum_mismatch(ctest_t *test) {
    static const desk_setup_audit_events_seeded_case item = {
        .count = 1u, .email_1_bytes = 5u, .tail_len = 4u, .time_us = 100};
    desk_setup_audit_events_seeded(test, &item);
}

CTEST_SUITE("desk_setup_audit_events",
            {"added_person_zero", t_desk_setup_audit_added_person_zero},
            {"added_person_129", t_desk_setup_audit_added_person_129},
            {"added_name_65", t_desk_setup_audit_added_name_65},
            {"added_email_65", t_desk_setup_audit_added_email_65},
            {"added_tail_short", t_desk_setup_audit_added_tail_short},
            {"added_tail_long", t_desk_setup_audit_added_tail_long},
            {"email_person_zero", t_desk_setup_audit_email_person_zero},
            {"email_person_129", t_desk_setup_audit_email_person_129},
            {"email_65", t_desk_setup_audit_email_65},
            {"email_tail_mismatch", t_desk_setup_audit_email_tail_mismatch},
            {"removed_person_zero", t_desk_setup_audit_removed_person_zero},
            {"removed_person_129", t_desk_setup_audit_removed_person_129},
            {"seeded_count_5", t_desk_setup_audit_seeded_count_5},
            {"seeded_reserved_nonzero", t_desk_setup_audit_seeded_reserved_nonzero},
            {"seeded_email_len_2", t_desk_setup_audit_seeded_email_len_2},
            {"seeded_email_len_65", t_desk_setup_audit_seeded_email_len_65},
            {"seeded_unused_slot_nonzero", t_desk_setup_audit_seeded_unused_slot_nonzero},
            {"seeded_sum_mismatch", t_desk_setup_audit_seeded_sum_mismatch})
