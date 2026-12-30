#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/notices/foryou/from_releases/tests/from_releases_kit.h"

static from_releases_kit_seen seen_text;
static char long_title[NOTICE_TITLE_MOST + 2];
static char long_figures[NOTICE_WORDS_MOST + 2];

static from_releases_result run_proposal(const from_releases_meta *meta, core_str_t title, core_str_t figures) {
    from_releases_proposal item = {.proposal_id = 1, .title = title, .figures = figures};
    from_releases_kit_reset(&seen_text);
    return from_releases_raise_proposal(meta, &item, &seen_text.out);
}

static void t_longest_title_and_words_at_and_over_limit(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    memset(long_title, 'a', sizeof long_title);
    memset(long_figures, 'b', sizeof long_figures);
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, (core_str_t){long_title, NOTICE_TITLE_MOST}, core_str_from_cstr("ok")),
                                            &seen_text));
    CHECK_EQ_U64(test, seen_text.raise.title_bytes, NOTICE_TITLE_MOST);
    CHECK_EQ_I64(test, run_proposal(&meta, (core_str_t){long_title, NOTICE_TITLE_MOST + 1}, core_str_from_cstr("ok")),
                 FROM_RELEASES_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, seen_text.out.len, 0);
    size_t prefix_len = strlen("Proposal from use figures: ");
    size_t exact_fig = NOTICE_WORDS_MOST - prefix_len - 1;
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), (core_str_t){long_figures, exact_fig}),
                                            &seen_text));
    CHECK_EQ_U64(test, seen_text.raise.words_bytes, NOTICE_WORDS_MOST);
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), (core_str_t){long_figures, exact_fig + 1}),
                 FROM_RELEASES_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, seen_text.out.len, 0);
}

static void t_control_chars_and_line_ends_are_refused(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    static const core_str_t bad[] = {
        {"line\nend", 8}, {"line\rend", 8}, {"tab\there", 8}, {"nul\0byte", 8},
        {"del\x7fhere", 8}, {"c1\xc2\x85x", 5}, {"ls\xe2\x80\xa8x", 6}, {"bidi\xe2\x80\xaex", 8},
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, run_proposal(&meta, bad[index], core_str_from_cstr("1")), FROM_RELEASES_BAD_TEXT);
        CHECK_EQ_U64(test, seen_text.out.len, 0);
    }
    CHECK_EQ_I64(test, run_proposal(&meta, (core_str_t){NULL, 0}, core_str_from_cstr("1")), FROM_RELEASES_BAD_TEXT);
    CHECK_EQ_I64(test, run_proposal(&meta, (core_str_t){NULL, 3}, core_str_from_cstr("1")), FROM_RELEASES_BAD_TEXT);
}

static void t_cut_and_invalid_utf8_are_refused(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    static const core_str_t bad[] = {
        {"\xc3", 1}, {"\xe2\x82", 2}, {"\xf0\x9f\x98", 3}, {"\x80", 1}, {"abc\xc3", 4}, {"\xc0\xaf", 2},
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, run_proposal(&meta, bad[index], core_str_from_cstr("1")), FROM_RELEASES_BAD_TEXT);
        CHECK_EQ_U64(test, seen_text.out.len, 0);
    }
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("caf\xc3\xa9"), core_str_from_cstr("2\xc3\x97")),
                                            &seen_text));
    CHECK(test, from_releases_kit_part_eq(seen_text.texts.title, "caf\xc3\xa9"));
    CHECK(test, from_releases_kit_part_eq(seen_text.texts.words, "Proposal from use figures: 2\xc3\x97."));
}

static from_releases_result text_stopped(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_stopped item = {.item_id = 1, .application = texts[0], .version = texts[1], .step = texts[2], .rule = texts[3]};
    return from_releases_raise_stopped(meta, &item, &seen_text.out);
}

static from_releases_result text_way_back(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_way_back_failed item = {.item_id = 1, .application = texts[0], .version = texts[1], .still_running = texts[2]};
    return from_releases_raise_way_back_failed(meta, &item, &seen_text.out);
}

static from_releases_result text_went_live(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_went_live item = {.item_id = 1, .application = texts[0], .version = texts[1], .step = FROM_RELEASES_STEP_TEN_PERCENT};
    return from_releases_raise_went_live(meta, &item, &seen_text.out);
}

static from_releases_result text_machine(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_machine_doubted item = {.machine_id = 1, .checks = texts[0]};
    return from_releases_raise_machine_doubted(meta, &item, &seen_text.out);
}

static from_releases_result text_outgrown(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_outgrown item = {.item_id = 1, .title = texts[0], .over_what = FROM_RELEASES_OVER_PRICE, .reason = texts[1]};
    return from_releases_raise_outgrown(meta, &item, &seen_text.out);
}

static from_releases_result text_proposal(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_proposal item = {.proposal_id = 1, .title = texts[0], .figures = texts[1]};
    return from_releases_raise_proposal(meta, &item, &seen_text.out);
}

static from_releases_result text_find(const from_releases_meta *meta, const core_str_t *texts) {
    from_releases_find item = {.application_id = 1, .application = texts[0], .rule_number = 7, .detail = texts[1]};
    return from_releases_raise_find(meta, &item, &seen_text.out);
}

typedef struct text_fact {
    from_releases_result (*raise)(const from_releases_meta *meta, const core_str_t *texts);
    size_t fields;
    size_t required;
} text_fact;

static void check_text_field(ctest_t *test, const text_fact *fact, size_t field) {
    static const core_str_t bad[] = {{"", 0}, {"line\nend", 8}, {"bell\ahere", 9}, {"cut\xe2\x82", 5}};
    from_releases_meta meta = from_releases_kit_meta();
    core_str_t texts[] = {core_str_from_cstr("good"), core_str_from_cstr("good"), core_str_from_cstr("good"), core_str_from_cstr("good")};
    from_releases_kit_reset(&seen_text);
    CHECK(test, from_releases_kit_raised_ok(fact->raise(&meta, texts), &seen_text));
    for (size_t index = field < fact->required ? 0 : 1; index < sizeof bad / sizeof bad[0]; index++) {
        texts[field] = bad[index];
        from_releases_kit_reset(&seen_text);
        CHECK_EQ_I64(test, fact->raise(&meta, texts), FROM_RELEASES_BAD_TEXT);
        CHECK_EQ_U64(test, seen_text.out.len, 0);
    }
}

static void t_every_text_field_of_every_fact_is_checked(ctest_t *test) {
    static const text_fact facts[] = {{text_stopped, 4, 4},  {text_way_back, 3, 3}, {text_went_live, 2, 2}, {text_machine, 1, 1},
                                      {text_outgrown, 2, 2}, {text_proposal, 2, 2}, {text_find, 2, 1}};
    for (size_t index = 0; index < sizeof facts / sizeof facts[0]; index++) {
        for (size_t field = 0; field < facts[index].fields; field++) check_text_field(test, &facts[index], field);
    }
}

static void t_room_edges_are_enforced(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    uint32_t needed = seen_text.out.len;
    static uint8_t buffer[FROM_RELEASES_KIT_ROOM];
    from_releases_proposal item = {.proposal_id = 1, .title = core_str_from_cstr("plan"), .figures = core_str_from_cstr("1")};
    from_releases_out out = {.bytes = buffer, .cap = needed - 1, .len = 99};
    CHECK_EQ_I64(test, from_releases_raise_proposal(&meta, &item, &out), FROM_RELEASES_NO_ROOM);
    CHECK_EQ_U64(test, out.len, 0);
    out = (from_releases_out){.bytes = buffer, .cap = needed, .len = 99};
    CHECK_EQ_I64(test, from_releases_raise_proposal(&meta, &item, &out), FROM_RELEASES_RAISED);
    CHECK_EQ_U64(test, out.len, needed);
    CHECK_EQ_I64(test, from_releases_raise_proposal(NULL, &item, &out), FROM_RELEASES_BAD_ARG);
    CHECK_EQ_U64(test, out.len, 0);
}

static void check_meta_source_edges(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    meta.source = 0;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_SOURCE);
    meta.source = (uint64_t)INT64_MAX;
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    meta.source = (uint64_t)INT64_MAX + 1;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_SOURCE);
    meta = from_releases_kit_meta();
    meta.source_system = 0;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_SOURCE);
    meta.source_system = 1;
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    meta.source_system = NOTICE_SYSTEM_MOST;
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    meta.source_system = NOTICE_SYSTEM_MOST + 1;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_SOURCE);
}

static void t_meta_edges_are_enforced(ctest_t *test) {
    check_meta_source_edges(test);
    from_releases_meta meta = from_releases_kit_meta();
    meta.until_known = false;
    meta.until_s = 10;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_FACT);
    meta.until_known = true;
    meta.until_s = 0;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_FACT);
    meta = from_releases_kit_meta();
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    CHECK_EQ_U64(test, seen_text.raise.facts, NOTICE_FACT_HOLDS_UP_NOT_KNOWN | NOTICE_FACT_UNTIL_NOT_KNOWN);
    meta.holds_up = 1;
    CHECK_EQ_I64(test, run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), FROM_RELEASES_BAD_FACT);
    meta.holds_up_known = true;
    meta.holds_up = 0;
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    CHECK_EQ_U64(test, seen_text.raise.facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN, 0);
    CHECK_EQ_U64(test, seen_text.raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN, NOTICE_FACT_UNTIL_NOT_KNOWN);
    meta.holds_up = 6;
    CHECK(test, from_releases_kit_raised_ok(run_proposal(&meta, core_str_from_cstr("plan"), core_str_from_cstr("1")), &seen_text));
    CHECK_EQ_U64(test, seen_text.raise.holds_up, 6);
    CHECK_EQ_U64(test, seen_text.raise.facts, NOTICE_FACT_UNTIL_NOT_KNOWN);
    CHECK_EQ_U64(test, seen_text.raise.source, meta.source);
    CHECK_EQ_U64(test, seen_text.raise.source_system, meta.source_system);
    CHECK_EQ_U64(test, seen_text.raise.project, meta.project);
}

static void t_landing_clock_and_end_refused(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_nothing_lands land = {.line_id = 1, .waiting_count = 1, .last_landing_s = 2000, .waiting_since_s = 1000, .now_s = 1999};
    static const uint64_t since[] = {1000, 2000, 0};
    for (size_t index = 0; index < 3; index++) {
        land.waiting_since_s = since[index];
        from_releases_kit_reset(&seen_text);
        CHECK_EQ_I64(test, from_releases_raise_nothing_lands(&meta, &land, &seen_text.out), FROM_RELEASES_BAD_TIME);
        CHECK_EQ_U64(test, seen_text.out.len, 0);
        land.last_landing_s = 1000;
    }
    land.waiting_since_s = 1000;
    land.now_s = 5000;
    meta.until_known = true;
    meta.until_s = 0;
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_nothing_lands(&meta, &land, &seen_text.out), FROM_RELEASES_BAD_FACT);
    CHECK_EQ_U64(test, seen_text.out.len, 0);
    meta.until_known = false;
    meta.until_s = 100;
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_nothing_lands(&meta, &land, &seen_text.out), FROM_RELEASES_BAD_FACT);
    CHECK_EQ_U64(test, seen_text.out.len, 0);
}

static void check_live_refused(ctest_t *test, from_releases_live_step step, from_releases_how_all how_all, uint32_t by_person) {
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_went_live live = {.item_id = 1, .application = core_str_from_cstr("app"), .version = core_str_from_cstr("1"),
                                    .step = step, .how_all = how_all, .by_person = by_person};
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_went_live(&meta, &live, &seen_text.out), FROM_RELEASES_BAD_FACT);
}

static void t_invalid_fact_fields_are_refused(ctest_t *test) {
    from_releases_meta meta = from_releases_kit_meta();
    check_live_refused(test, FROM_RELEASES_STEP_ALL, FROM_RELEASES_ALL_BY_PERSON, 0);
    check_live_refused(test, FROM_RELEASES_STEP_ALL, FROM_RELEASES_ALL_BY_ITSELF, 19);
    check_live_refused(test, (from_releases_live_step)0, FROM_RELEASES_ALL_BY_ITSELF, 0);
    from_releases_outgrown outgrown = {.item_id = 1, .title = core_str_from_cstr("x"), .over_what = 8,
                                       .reason = core_str_from_cstr("big")};
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_outgrown(&meta, &outgrown, &seen_text.out), FROM_RELEASES_BAD_FACT);
    outgrown.over_what = 0;
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_outgrown(&meta, &outgrown, &seen_text.out), FROM_RELEASES_BAD_FACT);
    from_releases_find find = {.application_id = 1, .application = core_str_from_cstr("app"), .day = 1, .count = 0};
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_find(&meta, &find, &seen_text.out), FROM_RELEASES_BAD_FACT);
    find.count = 1;
    find.detail = core_str_from_cstr("extra");
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_find(&meta, &find, &seen_text.out), FROM_RELEASES_BAD_FACT);
    find.rule_number = 3;
    find.detail = (core_str_t){NULL, 0};
    from_releases_kit_reset(&seen_text);
    CHECK_EQ_I64(test, from_releases_raise_find(&meta, &find, &seen_text.out), FROM_RELEASES_BAD_FACT);
}

CTEST_SUITE("from_releases_text",
            {"longest_title_and_words_at_and_over_limit", t_longest_title_and_words_at_and_over_limit},
            {"control_chars_and_line_ends_are_refused", t_control_chars_and_line_ends_are_refused},
            {"cut_and_invalid_utf8_are_refused", t_cut_and_invalid_utf8_are_refused},
            {"every_text_field_of_every_fact_is_checked", t_every_text_field_of_every_fact_is_checked},
            {"room_edges_are_enforced", t_room_edges_are_enforced},
            {"meta_edges_are_enforced", t_meta_edges_are_enforced},
            {"landing_clock_and_end_refused", t_landing_clock_and_end_refused},
            {"invalid_fact_fields_are_refused", t_invalid_fact_fields_are_refused})
