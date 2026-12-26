#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/notices/foryou/from_releases/tests/from_releases_kit.h"

static from_releases_kit_seen seen_first;
static from_releases_kit_seen seen_second;

static from_releases_stopped make_stopped(from_releases_users users) {
    return (from_releases_stopped){.item_id = 42, .cluster = 1, .epoch = 3,
                                   .application = core_str_from_cstr("calendar"),
                                   .version = core_str_from_cstr("1.4.2"),
                                   .step = core_str_from_cstr("10%"),
                                   .rule = core_str_from_cstr("errors above 2%"),
                                   .users_hurt = users};
}

static from_releases_went_live make_went_live(from_releases_live_step step, from_releases_how_all how_all, uint32_t by_person) {
    return (from_releases_went_live){.item_id = 88, .cluster = 2, .epoch = 5,
                                     .application = core_str_from_cstr("calendar"),
                                     .version = core_str_from_cstr("2.0.0"),
                                     .step = step, .how_all = how_all, .by_person = by_person};
}

static void t_an_empty_line_is_no_standstill(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    static const uint64_t waits[] = {FROM_RELEASES_LEAD_WAIT_S, FROM_RELEASES_OWNERS_WAIT_S, 86400};
    for (size_t index = 0; index < 3; index++) {
        from_releases_nothing_lands item = {.line_id = 7, .waiting_count = 0, .last_landing_s = 1000, .now_s = 1000 + waits[index]};
        from_releases_kit_reset(&seen_first);
        CHECK_EQ_I64(test, from_releases_raise_nothing_lands(&meta, &item, &seen_first.out), FROM_RELEASES_QUIET);
        CHECK_EQ_U64(test, seen_first.out.len, 0);
    }
}

static void check_landing_over(ctest_t *test, const uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    from_releases_over_fact over = {.kind = FROM_RELEASES_FACT_NOTHING_LANDS, .source = 9002, .source_system = 3,
                                    .how = NOTICE_HOW_OVER, .key = 7};
    CHECK(test, from_releases_kit_over_ok(&over, NOTICE_KIND_NOTHING_LANDS, subject));
}

static void check_landing_raised(ctest_t *test, const from_releases_nothing_lands *item, uint8_t want_facts, const char *want_words) {
    from_releases_meta meta = from_releases_kit_meta();
    const notice_kind_row *row = notice_kinds_by_number(NOTICE_KIND_NOTHING_LANDS);
    from_releases_kit_reset(&seen_second);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_nothing_lands(&meta, item, &seen_second.out), &seen_second));
    CHECK_EQ_U64(test, seen_second.raise.kind, NOTICE_KIND_NOTHING_LANDS);
    CHECK_EQ_U64(test, seen_second.raise.facts, want_facts);
    CHECK_EQ_U64(test, seen_second.raise.holds_up, 3);
    CHECK(test, (noticerule_level(&row->rule, seen_second.raise.facts, 0) == NOTICERULE_NOW) == (want_facts != 0));
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.title, "Landing line 7"));
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.words, want_words));
}

static void check_landing_steps(ctest_t *test, uint64_t last_landing_s, uint64_t waiting_since_s, uint64_t counted_from_s) {
    static const char lead_words[] = "No landing for at least 30 minutes while 3 wait.";
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_nothing_lands item = {.line_id = 7, .waiting_count = 3, .last_landing_s = last_landing_s,
                                        .waiting_since_s = waiting_since_s, .now_s = counted_from_s};
    from_releases_kit_reset(&seen_first);
    CHECK_EQ_I64(test, from_releases_raise_nothing_lands(&meta, &item, &seen_first.out), FROM_RELEASES_QUIET);
    item.now_s = counted_from_s + FROM_RELEASES_LEAD_WAIT_S - 1;
    CHECK_EQ_I64(test, from_releases_raise_nothing_lands(&meta, &item, &seen_first.out), FROM_RELEASES_QUIET);
    CHECK_EQ_U64(test, seen_first.out.len, 0);
    item.now_s = counted_from_s + FROM_RELEASES_LEAD_WAIT_S;
    check_landing_raised(test, &item, 0, lead_words);
    seen_first = seen_second;
    item.now_s = counted_from_s + FROM_RELEASES_OWNERS_WAIT_S - 1;
    check_landing_raised(test, &item, 0, lead_words);
    item.now_s = counted_from_s + FROM_RELEASES_OWNERS_WAIT_S;
    check_landing_raised(test, &item, NOTICE_FACT_STANDS_STILL,
                         "Everything stands still: no landing for at least 60 minutes while 3 wait.");
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_thirty_minutes_exactly(ctest_t *test) {
    check_landing_steps(test, 30000, 1000, 30000);
    check_landing_over(test, seen_first.raise.subject);
}

static void t_a_line_empty_all_night_counts_from_the_joining(ctest_t *test) {
    check_landing_steps(test, 1000, 1000 + 28800, 1000 + 28800);
}

static void t_without_a_known_landing_the_joining_counts(ctest_t *test) {
    check_landing_steps(test, 0, 1900000000, 1900000000);
}

static void check_went_live_all(ctest_t *test, from_releases_how_all how_all, uint32_t by_person,
                                const char *want_words) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_went_live item = make_went_live(FROM_RELEASES_STEP_ALL, how_all, by_person);
    from_releases_kit_reset(&seen_second);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_went_live(&meta, &item, &seen_second.out), &seen_second));
    CHECK_EQ_U64(test, seen_second.raise.opens, NOTICE_KINDS_OPEN_ITEM);
    CHECK_EQ_U64(test, seen_second.raise.opens_number, item.item_id);
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.words, want_words));
}

static void t_went_to_everybody_by_itself_is_said(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_went_live item = make_went_live(FROM_RELEASES_STEP_ONE_PERSON, FROM_RELEASES_ALL_NONE, 0);
    from_releases_kit_reset(&seen_first);
    CHECK_EQ_I64(test, from_releases_raise_went_live(&meta, &item, &seen_first.out), FROM_RELEASES_QUIET);
    CHECK_EQ_U64(test, seen_first.out.len, 0);
    item = make_went_live(FROM_RELEASES_STEP_TEN_PERCENT, FROM_RELEASES_ALL_NONE, 0);
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_went_live(&meta, &item, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.kind, NOTICE_KIND_WENT_LIVE);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_ITEM);
    CHECK_EQ_U64(test, seen_first.raise.opens_number, item.item_id);
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.words, "Went live for 10% (version 2.0.0). Open to stop at any time."));
    check_went_live_all(test, FROM_RELEASES_ALL_BY_ITSELF, 0,
                        "Went live for all (version 2.0.0), by itself, after a day at 10% in which no figure got worse. "
                        "Open to stop at any time.");
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
    seen_first = seen_second;
    check_went_live_all(test, FROM_RELEASES_ALL_BY_PERSON, 19,
                        "Went live for all (version 2.0.0), approved by person 19. Open to stop at any time.");
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK(test, seen_first.texts.words.len != seen_second.texts.words.len ||
                    memcmp(seen_first.texts.words.bytes, seen_second.texts.words.bytes, seen_first.texts.words.len) != 0);
}

static void check_live_addressee(ctest_t *test, from_releases_live_step step, from_releases_how_all how_all, uint32_t by_person) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_went_live item = make_went_live(step, how_all, by_person);
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_went_live(&meta, &item, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.person, FROM_RELEASES_KIT_PERSON);
    meta.person = 0;
    CHECK_EQ_I64(test, from_releases_raise_went_live(&meta, &item, &seen_first.out), FROM_RELEASES_BAD_FACT);
    CHECK_EQ_U64(test, seen_first.out.len, 0);
}

static void t_went_live_names_whom_it_is_for(ctest_t *test) {
    check_live_addressee(test, FROM_RELEASES_STEP_TEN_PERCENT, FROM_RELEASES_ALL_NONE, 0);
    check_live_addressee(test, FROM_RELEASES_STEP_ALL, FROM_RELEASES_ALL_BY_ITSELF, 0);
    check_live_addressee(test, FROM_RELEASES_STEP_ALL, FROM_RELEASES_ALL_BY_PERSON, 19);
}

static void check_stopped_case(ctest_t *test, from_releases_users users, bool sounds, const char *want_words) {
    from_releases_meta meta = from_releases_kit_meta();
    const notice_kind_row *row = notice_kinds_by_number(NOTICE_KIND_RELEASE_STOPPED);
    from_releases_stopped item = make_stopped(users);
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_stopped(&meta, &item, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.kind, NOTICE_KIND_RELEASE_STOPPED);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_ITEM);
    CHECK_EQ_U64(test, seen_first.raise.opens_number, item.item_id);
    CHECK_EQ_U64(test, (seen_first.raise.facts & NOTICE_FACT_USERS_HURT) != 0, sounds);
    CHECK(test, (noticerule_level(&row->rule, seen_first.raise.facts, seen_first.raise.choices) == NOTICERULE_NOW) == sounds);
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.words, want_words));
}

static void t_a_stop_without_hurt_users_makes_no_sound(ctest_t *test) {
    check_stopped_case(test, FROM_RELEASES_USERS_UNKNOWN, false,
                       "Release stopped at 10% (version 1.4.2). Rule: errors above 2%. Users hurt: not known.");
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[0], "look"));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[1], "again"));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[2], "give up"));
    check_stopped_case(test, FROM_RELEASES_USERS_NO, false,
                       "Release stopped at 10% (version 1.4.2). Rule: errors above 2%. Users hurt: no.");
    check_stopped_case(test, FROM_RELEASES_USERS_YES, true,
                       "Release stopped at 10% (version 1.4.2). Rule: errors above 2%. Users hurt: yes.");
}

static void check_rule_find(ctest_t *test, const uint8_t day_subject[NOTICE_SUBJECT_BYTES], core_str_t detail, const char *want_words) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_find find = {.application_id = 5, .application = core_str_from_cstr("desk"),
                               .day = 20448, .rule_number = 7, .detail = detail};
    from_releases_kit_reset(&seen_second);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_find(&meta, &find, &seen_second.out), &seen_second));
    CHECK(test, memcmp(day_subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) != 0);
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.words, want_words));
}

static void t_twenty_finds_of_a_night_are_one_line(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_find find = {.application_id = 5, .application = core_str_from_cstr("desk"), .day = 20448, .count = 1};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_find(&meta, &find, &seen_first.out), &seen_first));
    for (uint32_t count = 2; count <= 20; count++) {
        find.count = count;
        from_releases_kit_reset(&seen_second);
        CHECK(test, from_releases_kit_raised_ok(from_releases_raise_find(&meta, &find, &seen_second.out), &seen_second));
        CHECK_EQ_U64(test, seen_second.raise.kind, NOTICE_KIND_EXPLORER_FIND);
        CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
    }
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.title, "desk"));
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.words, "Explorer finds: 20."));
    find.day = 20449;
    from_releases_kit_reset(&seen_second);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_find(&meta, &find, &seen_second.out), &seen_second));
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) != 0);
    check_rule_find(test, seen_first.raise.subject, (core_str_t){NULL, 0}, "Explorer find broke rule 7.");
    check_rule_find(test, seen_first.raise.subject, core_str_from_cstr("Missing check."),
                    "Explorer find broke rule 7. Missing check.");
}

static void check_way_back_clear(ctest_t *test, const from_releases_meta *meta,
                                 const from_releases_way_back_failed *back, const char *want_words) {
    from_releases_kit_reset(&seen_second);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_way_back_failed(meta, back, &seen_second.out),
                                            &seen_second));
    CHECK_EQ_U64(test, seen_second.raise.facts & NOTICE_FACT_USERS_HURT, 0);
    CHECK_EQ_U64(test, seen_second.raise.facts & NOTICE_FACT_STANDS_STILL, 0);
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.words, want_words));
}

static void t_way_back_failed_is_its_own_cause(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_stopped stopped = make_stopped(FROM_RELEASES_USERS_NO);
    from_releases_way_back_failed back = {.item_id = 42, .cluster = 1, .epoch = 3,
                                          .application = core_str_from_cstr("calendar"),
                                          .version = core_str_from_cstr("1.4.2"),
                                          .still_running = core_str_from_cstr("1.4.1"),
                                          .users_hurt = FROM_RELEASES_USERS_YES,
                                          .standstill = true};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_stopped(&meta, &stopped, &seen_first.out), &seen_first));
    from_releases_kit_reset(&seen_second);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_way_back_failed(&meta, &back, &seen_second.out), &seen_second));
    CHECK_EQ_U64(test, seen_second.raise.kind, NOTICE_KIND_ROLLBACK_FAILED);
    CHECK_EQ_U64(test, seen_second.raise.opens, NOTICE_KINDS_OPEN_ITEM);
    CHECK_EQ_U64(test, seen_second.raise.opens_number, back.item_id);
    CHECK(test, seen_first.raise.kind != seen_second.raise.kind);
    CHECK(test, memcmp(seen_first.raise.subject, seen_second.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, seen_second.raise.facts & NOTICE_FACT_USERS_HURT, NOTICE_FACT_USERS_HURT);
    CHECK_EQ_U64(test, seen_second.raise.facts & NOTICE_FACT_STANDS_STILL, NOTICE_FACT_STANDS_STILL);
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.words,
                                          "Way back failed (version 1.4.2). Still running: 1.4.1. Users hurt: yes. Everything stands still."));
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.choices[0], "look"));
    CHECK(test, from_releases_kit_part_eq(seen_second.texts.choices[1], "repair"));
    back.users_hurt = FROM_RELEASES_USERS_NO;
    back.standstill = false;
    check_way_back_clear(test, &meta, &back, "Way back failed (version 1.4.2). Still running: 1.4.1. Users hurt: no.");
    back.users_hurt = FROM_RELEASES_USERS_UNKNOWN;
    check_way_back_clear(test, &meta, &back, "Way back failed (version 1.4.2). Still running: 1.4.1. Users hurt: not known.");
}

static void t_machine_doubted(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_machine_doubted machine = {.machine_id = 3, .checks = core_str_from_cstr("smoke, unit")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_machine_doubted(&meta, &machine, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.kind, NOTICE_KIND_MACHINE_DOUBTED);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_MACHINE);
    CHECK_EQ_U64(test, seen_first.raise.opens_number, 3);
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.title, "Machine 3"));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.words, "Main failed on this machine too. Checks: smoke, unit."));
}

static void check_proposal(ctest_t *test) {
    from_releases_meta prop_meta = {.source = 9009, .source_system = 3, .place = 12,
                                    .until_known = true, .until_s = 1900000000};
    from_releases_proposal prop = {.proposal_id = 11, .title = core_str_from_cstr("Scale workers"),
                                   .figures = core_str_from_cstr("queue 120, wait 9m")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_proposal(&prop_meta, &prop, &seen_first.out),
                                            &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.kind, NOTICE_KIND_USAGE_PROPOSAL);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_NONE);
    CHECK_EQ_U64(test, seen_first.raise.place, 12);
    CHECK_EQ_U64(test, seen_first.raise.until_s, 1900000000);
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.words, "Proposal from use figures: queue 120, wait 9m."));
    CHECK_EQ_U64(test, seen_first.raise.choices, 2);
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[0], "yes"));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[1], "no"));
}

static void t_outgrown_and_proposal(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_outgrown over = {.item_id = 9, .cluster = 1, .epoch = 2,
                                     .title = core_str_from_cstr("Import job"),
                                     .over_what = FROM_RELEASES_OVER_PRICE | FROM_RELEASES_OVER_DAYS,
                                     .reason = core_str_from_cstr("twice the estimate")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_outgrown(&meta, &over, &seen_first.out), &seen_first));
    CHECK_EQ_U64(test, seen_first.raise.kind, NOTICE_KIND_PIECE_OVER_PRICE);
    CHECK_EQ_U64(test, seen_first.raise.opens, NOTICE_KINDS_OPEN_ITEM);
    CHECK_EQ_U64(test, seen_first.raise.opens_number, over.item_id);
    CHECK_EQ_U64(test, seen_first.raise.proposal, 0);
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.words, "Outgrew its price/days: twice the estimate."));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[0], "stop"));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.choices[1], "new price"));
    over.over_what = FROM_RELEASES_OVER_SIZE;
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_outgrown(&meta, &over, &seen_first.out), &seen_first));
    CHECK(test, from_releases_kit_part_eq(seen_first.texts.words, "Outgrew its size: twice the estimate."));
    check_proposal(test);
}

typedef struct over_expect {
    from_releases_fact_kind fact_kind;
    uint64_t key;
    uint32_t first;
    uint32_t second;
} over_expect;

static void check_over_pair(ctest_t *test, const over_expect *want) {
    from_releases_over_fact over = {.kind = want->fact_kind, .source = 9020, .source_system = 3, .person = 4,
                                    .key = want->key, .part_first = want->first, .part_second = want->second};
    for (over.how = NOTICE_HOW_OVER; over.how <= NOTICE_HOW_SILENCE; over.how++) {
        CHECK(test, from_releases_kit_over_ok(&over, seen_first.raise.kind, seen_first.raise.subject));
    }
}

static void check_over_bad(ctest_t *test, const from_releases_over_fact *bad, from_releases_result want) {
    uint8_t buffer[sizeof(notice_over)];
    from_releases_out out = {.bytes = buffer, .cap = sizeof buffer, .len = 99};
    CHECK_EQ_I64(test, from_releases_over(bad, &out), want);
    CHECK_EQ_U64(test, out.len, 0);
}

static void check_over_source_refusals(ctest_t *test) {
    from_releases_over_fact bad = {.kind = FROM_RELEASES_FACT_MACHINE_DOUBTED, .source = 0, .source_system = 3,
                                   .how = NOTICE_HOW_OVER, .key = 7};
    check_over_bad(test, &bad, FROM_RELEASES_BAD_SOURCE);
    bad.source = (uint64_t)INT64_MAX + 1;
    check_over_bad(test, &bad, FROM_RELEASES_BAD_SOURCE);
    bad.source = 9020;
    bad.source_system = 0;
    check_over_bad(test, &bad, FROM_RELEASES_BAD_SOURCE);
    bad.source_system = NOTICE_SYSTEM_MOST + 1;
    check_over_bad(test, &bad, FROM_RELEASES_BAD_SOURCE);
}

static void check_over_refusals(ctest_t *test) {
    uint8_t buffer[sizeof(notice_over)];
    from_releases_over_fact bad = {.kind = FROM_RELEASES_FACT_MACHINE_DOUBTED, .source = 9020, .source_system = 3,
                                   .how = NOTICE_HOW_OVER, .key = 7, .part_first = 1};
    check_over_bad(test, &bad, FROM_RELEASES_BAD_FACT);
    bad = (from_releases_over_fact){.kind = FROM_RELEASES_FACT_MACHINE_DOUBTED, .source = 9020, .source_system = 3,
                                    .how = NOTICE_HOW_OVER, .key = 7, .part_second = 1};
    check_over_bad(test, &bad, FROM_RELEASES_BAD_FACT);
    bad = (from_releases_over_fact){.kind = FROM_RELEASES_FACT_MACHINE_DOUBTED, .source = 9020, .source_system = 3,
                                    .how = NOTICE_HOW_OLD, .key = 7};
    check_over_bad(test, &bad, FROM_RELEASES_BAD_FACT);
    bad.how = 0;
    check_over_bad(test, &bad, FROM_RELEASES_BAD_FACT);
    bad.how = NOTICE_HOW_OVER;
    bad.key = 0;
    check_over_bad(test, &bad, FROM_RELEASES_BAD_FACT);
    check_over_source_refusals(test);
    bad.key = 7;
    from_releases_out out = {.bytes = buffer, .cap = sizeof(notice_over) - 1, .len = 99};
    CHECK_EQ_I64(test, from_releases_over(&bad, &out), FROM_RELEASES_NO_ROOM);
    CHECK_EQ_U64(test, out.len, 0);
}

static void check_over_first_group(ctest_t *test, const from_releases_meta *meta) {
    static const over_expect wants[] = {
        {FROM_RELEASES_FACT_STOPPED, 42, 1, 3},
        {FROM_RELEASES_FACT_WAY_BACK_FAILED, 42, 1, 3},
        {FROM_RELEASES_FACT_WENT_LIVE, 88, 2, 5},
        {FROM_RELEASES_FACT_NOTHING_LANDS, 7, 0, 0},
    };
    from_releases_stopped stopped = make_stopped(FROM_RELEASES_USERS_NO);
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_stopped(meta, &stopped, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[0]);
    from_releases_way_back_failed back = {.item_id = 42, .cluster = 1, .epoch = 3,
                                          .application = core_str_from_cstr("calendar"),
                                          .version = core_str_from_cstr("1.4.2"),
                                          .still_running = core_str_from_cstr("1.4.1")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_way_back_failed(meta, &back, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[1]);
    from_releases_went_live live = make_went_live(FROM_RELEASES_STEP_TEN_PERCENT, FROM_RELEASES_ALL_NONE, 0);
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_went_live(meta, &live, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[2]);
    from_releases_nothing_lands land = {.line_id = 7, .waiting_count = 2, .last_landing_s = 1000,
                                        .waiting_since_s = 1000, .now_s = 1000 + FROM_RELEASES_LEAD_WAIT_S};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_nothing_lands(meta, &land, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[3]);
}

static void check_over_second_group(ctest_t *test, const from_releases_meta *meta) {
    static const over_expect wants[] = {
        {FROM_RELEASES_FACT_MACHINE_DOUBTED, 3, 0, 0},
        {FROM_RELEASES_FACT_OUTGROWN, 9, 1, 2},
        {FROM_RELEASES_FACT_PROPOSAL, 11, 0, 0},
        {FROM_RELEASES_FACT_FIND, 5, 20448, 7},
    };
    from_releases_machine_doubted machine = {.machine_id = 3, .checks = core_str_from_cstr("smoke")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_machine_doubted(meta, &machine, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[0]);
    from_releases_outgrown outgrown = {.item_id = 9, .cluster = 1, .epoch = 2,
                                       .title = core_str_from_cstr("Import job"),
                                       .over_what = FROM_RELEASES_OVER_PRICE,
                                       .reason = core_str_from_cstr("twice")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_outgrown(meta, &outgrown, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[1]);
    from_releases_proposal prop = {.proposal_id = 11, .title = core_str_from_cstr("Scale"),
                                   .figures = core_str_from_cstr("queue 120")};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_proposal(meta, &prop, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[2]);
    from_releases_find find = {.application_id = 5, .application = core_str_from_cstr("desk"),
                               .day = 20448, .rule_number = 7};
    from_releases_kit_reset(&seen_first);
    CHECK(test, from_releases_kit_raised_ok(from_releases_raise_find(meta, &find, &seen_first.out), &seen_first));
    check_over_pair(test, &wants[3]);
}

static void t_over_matches_raise_subject_for_every_fact(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    check_over_first_group(test, &meta);
    check_over_second_group(test, &meta);
    check_over_refusals(test);
}

CTEST_SUITE("from_releases",
            {"an_empty_line_is_no_standstill", t_an_empty_line_is_no_standstill},
            {"thirty_minutes_exactly", t_thirty_minutes_exactly},
            {"a_line_empty_all_night_counts_from_the_joining", t_a_line_empty_all_night_counts_from_the_joining},
            {"without_a_known_landing_the_joining_counts", t_without_a_known_landing_the_joining_counts},
            {"went_live_names_whom_it_is_for", t_went_live_names_whom_it_is_for},
            {"went_to_everybody_by_itself_is_said", t_went_to_everybody_by_itself_is_said},
            {"a_stop_without_hurt_users_makes_no_sound", t_a_stop_without_hurt_users_makes_no_sound},
            {"twenty_finds_of_a_night_are_one_line", t_twenty_finds_of_a_night_are_one_line},
            {"way_back_failed_is_its_own_cause", t_way_back_failed_is_its_own_cause},
            {"machine_doubted", t_machine_doubted},
            {"outgrown_and_proposal", t_outgrown_and_proposal},
            {"over_matches_raise_subject_for_every_fact", t_over_matches_raise_subject_for_every_fact})
