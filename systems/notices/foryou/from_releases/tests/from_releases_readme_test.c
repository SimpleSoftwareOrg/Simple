#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/notices/foryou/from_releases/from_releases_readme.h"
#include "systems/notices/foryou/from_releases/tests/from_releases_kit.h"

enum { LINE_ROOM = 512, SPEC_ROWS = 13, COLUMNS = 7 };

typedef struct row_columns {
    core_str_t cells[COLUMNS];
} row_columns;

typedef struct row_expect {
    const char *label;
    const char *cause;
    const char *ends_with;
    from_releases_fact_kind fact_kind;
    uint64_t key;
    uint32_t first;
    uint32_t second;
    bool quiet;
} row_expect;

static const row_expect row_expects[SPEC_ROWS] = {
    {"`release_stopped`", "item, cluster, epoch", "`notice.over`", FROM_RELEASES_FACT_STOPPED, 42, 1, 3, false},
    {"`rollback_failed`", "item, cluster, epoch", "`notice.over`", FROM_RELEASES_FACT_WAY_BACK_FAILED, 42, 1, 3, false},
    {"`went_live` (one person)", "none (quiet)", "-", FROM_RELEASES_FACT_WENT_LIVE, 0, 0, 0, true},
    {"`went_live` (10%)", "item, cluster, epoch", "`notice.over`", FROM_RELEASES_FACT_WENT_LIVE, 88, 2, 5, false},
    {"`went_live` (all, by itself)", "item, cluster, epoch", "`notice.over`", FROM_RELEASES_FACT_WENT_LIVE, 88, 2, 5, false},
    {"`went_live` (all, by person)", "item, cluster, epoch", "`notice.over`", FROM_RELEASES_FACT_WENT_LIVE, 88, 2, 5, false},
    {"`nothing_lands` (lead)", "line", "`notice.over` on landing", FROM_RELEASES_FACT_NOTHING_LANDS, 7, 0, 0, false},
    {"`nothing_lands` (owners)", "line", "`notice.over` on landing", FROM_RELEASES_FACT_NOTHING_LANDS, 7, 0, 0, false},
    {"`machine_doubted`", "machine", "`notice.over`", FROM_RELEASES_FACT_MACHINE_DOUBTED, 3, 0, 0, false},
    {"`piece_over_price`", "item, cluster, epoch", "`notice.over`", FROM_RELEASES_FACT_OUTGROWN, 9, 1, 2, false},
    {"`usage_proposal`", "proposal", "`notice.over`", FROM_RELEASES_FACT_PROPOSAL, 11, 0, 0, false},
    {"`explorer_find` (day)", "application, day, 0", "`notice.over`", FROM_RELEASES_FACT_FIND, 5, 20448, 0, false},
    {"`explorer_find` (rule)", "application, day, rule", "`notice.over`", FROM_RELEASES_FACT_FIND, 5, 20448, 7, false},
};

static from_releases_kit_seen seen_row;
static char buf_room[LINE_ROOM];
static char alt_room[LINE_ROOM];
static core_buf_t scratch_buf;

static core_str_t readme_text(void) {
    return (core_str_t){(const char *)from_releases_readme, from_releases_readme_len};
}

static core_str_t next_line(core_str_t *rest) {
    core_str_t line;
    core_str_t tail;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &line, &tail)) {
        line = *rest;
        *rest = (core_str_t){"", 0};
        return line;
    }
    *rest = tail;
    return line;
}

static core_str_t table_body(ctest_t *test) {
    core_str_t head;
    core_str_t body;
    CHECK(test, core_str_split_once(readme_text(), core_str_from_cstr("\n## Table\n\n"), &head, &body));
    next_line(&body);
    next_line(&body);
    return body;
}

static void split_row(ctest_t *test, core_str_t line, row_columns *columns) {
    core_str_t rest;
    CHECK(test, core_str_split_once(line, core_str_from_cstr("| "), &columns->cells[0], &rest));
    CHECK_EQ_U64(test, columns->cells[0].len, 0);
    for (size_t index = 0; index < COLUMNS - 1; index++) {
        CHECK(test, core_str_split_once(rest, core_str_from_cstr(" | "), &columns->cells[index], &rest));
    }
    core_str_t tail;
    CHECK(test, core_str_split_once(rest, core_str_from_cstr(" |"), &columns->cells[COLUMNS - 1], &tail));
    CHECK_EQ_U64(test, tail.len, 0);
}

static core_str_t unwrap_ticks(ctest_t *test, core_str_t text) {
    CHECK(test, text.len >= 2 && text.ptr[0] == '`' && text.ptr[text.len - 1] == '`');
    return (core_str_t){text.ptr + 1, text.len - 2};
}

static bool use_alt;

static void replace_once(ctest_t *test, core_str_t input, const char *needle, const char *value) {
    char *dest = use_alt ? alt_room : buf_room;
    use_alt = !use_alt;
    core_str_t head;
    core_str_t tail;
    CHECK(test, core_buf_init(&scratch_buf, dest, LINE_ROOM));
    if (core_str_split_once(input, core_str_from_cstr(needle), &head, &tail)) {
        core_buf_put_str(&scratch_buf, head);
        core_buf_put_str(&scratch_buf, core_str_from_cstr(value));
        core_buf_put_str(&scratch_buf, tail);
    } else {
        core_buf_put_str(&scratch_buf, input);
    }
    CHECK(test, !core_buf_overflow(&scratch_buf));
}

static core_str_t apply_sample(ctest_t *test, core_str_t raw, const char *title_sample, const char *rule_sample) {
    use_alt = false;
    replace_once(test, unwrap_ticks(test, raw), "<application>", "calendar");
    replace_once(test, core_buf_str(&scratch_buf), "<step>", "10%");
    replace_once(test, core_buf_str(&scratch_buf), "<version>", "1.4.2");
    replace_once(test, core_buf_str(&scratch_buf), "<rule>", rule_sample);
    replace_once(test, core_buf_str(&scratch_buf), "<yes/no/not known>", "no");
    replace_once(test, core_buf_str(&scratch_buf), "<still_running>", "1.4.1");
    replace_once(test, core_buf_str(&scratch_buf), "<by_person>", "19");
    replace_once(test, core_buf_str(&scratch_buf), "<line>", "7");
    replace_once(test, core_buf_str(&scratch_buf), "<waiting>", "3");
    replace_once(test, core_buf_str(&scratch_buf), "<machine>", "3");
    replace_once(test, core_buf_str(&scratch_buf), "<checks>", "smoke, unit");
    replace_once(test, core_buf_str(&scratch_buf), "<title>", title_sample);
    replace_once(test, core_buf_str(&scratch_buf), "<price/size/days>", "size");
    replace_once(test, core_buf_str(&scratch_buf), "<reason>", "twice the estimate");
    replace_once(test, core_buf_str(&scratch_buf), "<figures>", "queue 120, wait 9m");
    replace_once(test, core_buf_str(&scratch_buf), "<count>", "20");
    return core_buf_str(&scratch_buf);
}

static from_releases_result run_live_row(size_t index, const from_releases_meta *meta) {
    from_releases_went_live item = {.item_id = 88, .cluster = 2, .epoch = 5,
                                    .application = core_str_from_cstr("calendar"),
                                    .version = core_str_from_cstr("1.4.2"),
                                    .step = FROM_RELEASES_STEP_ONE_PERSON};
    if (index == 3) item.step = FROM_RELEASES_STEP_TEN_PERCENT;
    if (index == 4) {
        item.step = FROM_RELEASES_STEP_ALL;
        item.how_all = FROM_RELEASES_ALL_BY_ITSELF;
    }
    if (index == 5) {
        item.step = FROM_RELEASES_STEP_ALL;
        item.how_all = FROM_RELEASES_ALL_BY_PERSON;
        item.by_person = 19;
    }
    return from_releases_raise_went_live(meta, &item, &seen_row.out);
}

static from_releases_result run_first_rows(size_t index, const from_releases_meta *meta) {
    if (index == 0) {
        from_releases_stopped item = {.item_id = 42, .cluster = 1, .epoch = 3,
                                      .application = core_str_from_cstr("calendar"),
                                      .version = core_str_from_cstr("1.4.2"),
                                      .step = core_str_from_cstr("10%"),
                                      .rule = core_str_from_cstr("errors above 2%"),
                                      .users_hurt = FROM_RELEASES_USERS_NO};
        return from_releases_raise_stopped(meta, &item, &seen_row.out);
    }
    if (index == 1) {
        from_releases_way_back_failed item = {.item_id = 42, .cluster = 1, .epoch = 3,
                                              .application = core_str_from_cstr("calendar"),
                                              .version = core_str_from_cstr("1.4.2"),
                                              .still_running = core_str_from_cstr("1.4.1"),
                                              .users_hurt = FROM_RELEASES_USERS_NO};
        return from_releases_raise_way_back_failed(meta, &item, &seen_row.out);
    }
    return run_live_row(index, meta);
}

static from_releases_result run_second_rows(size_t index, const from_releases_meta *meta) {
    if (index == 6 || index == 7) {
        uint64_t wait_s = index == 6 ? FROM_RELEASES_LEAD_WAIT_S : FROM_RELEASES_OWNERS_WAIT_S;
        from_releases_nothing_lands item = {.line_id = 7, .waiting_count = 3, .last_landing_s = 1000,
                                            .waiting_since_s = 1000, .now_s = 1000 + wait_s};
        return from_releases_raise_nothing_lands(meta, &item, &seen_row.out);
    }
    if (index == 8) {
        from_releases_machine_doubted item = {.machine_id = 3, .checks = core_str_from_cstr("smoke, unit")};
        return from_releases_raise_machine_doubted(meta, &item, &seen_row.out);
    }
    if (index == 9) {
        from_releases_outgrown item = {.item_id = 9, .cluster = 1, .epoch = 2,
                                       .title = core_str_from_cstr("Import job"),
                                       .over_what = FROM_RELEASES_OVER_SIZE,
                                       .reason = core_str_from_cstr("twice the estimate")};
        return from_releases_raise_outgrown(meta, &item, &seen_row.out);
    }
    if (index == 10) {
        from_releases_proposal item = {.proposal_id = 11, .title = core_str_from_cstr("Scale workers"),
                                       .figures = core_str_from_cstr("queue 120, wait 9m")};
        return from_releases_raise_proposal(meta, &item, &seen_row.out);
    }
    from_releases_find find = {.application_id = 5, .application = core_str_from_cstr("calendar"),
                               .day = 20448, .count = index == 11 ? 20 : 0, .rule_number = index == 11 ? 0 : 7};
    return from_releases_raise_find(meta, &find, &seen_row.out);
}

static void check_emitted_choices(ctest_t *test, core_str_t readme_choices) {
    CHECK(test, core_buf_init(&scratch_buf, buf_room, sizeof buf_room));
    if (seen_row.raise.choices == 0) {
        core_buf_put_str(&scratch_buf, core_str_from_cstr("-"));
    } else {
        for (uint8_t index = 0; index < seen_row.raise.choices; index++) {
            if (index > 0) core_buf_put_str(&scratch_buf, core_str_from_cstr("; "));
            core_buf_put_str(&scratch_buf, core_str_from_cstr("`"));
            core_buf_put_str(&scratch_buf, (core_str_t){(const char *)seen_row.texts.choices[index].bytes,
                                                        seen_row.texts.choices[index].len});
            core_buf_put_str(&scratch_buf, core_str_from_cstr("`"));
        }
    }
    CHECK(test, !core_buf_overflow(&scratch_buf));
    CHECK(test, core_str_eq(readme_choices, core_buf_str(&scratch_buf)));
}

static void check_emitted_kind(ctest_t *test, core_str_t readme_kind, uint16_t emitted_kind) {
    const notice_kind_row *kind = notice_kinds_by_number(emitted_kind);
    CHECK(test, kind != NULL);
    CHECK(test, core_buf_init(&scratch_buf, buf_room, sizeof buf_room));
    core_buf_put_u64(&scratch_buf, kind->number);
    core_buf_put_str(&scratch_buf, core_str_from_cstr(" `"));
    core_buf_put_str(&scratch_buf, core_str_from_cstr(kind->name));
    core_buf_put_str(&scratch_buf, core_str_from_cstr("`"));
    CHECK(test, !core_buf_overflow(&scratch_buf));
    CHECK(test, core_str_eq(readme_kind, core_buf_str(&scratch_buf)));
}

static void check_quiet_row(ctest_t *test, const row_columns *columns, from_releases_result result) {
    CHECK_EQ_I64(test, result, FROM_RELEASES_QUIET);
    CHECK_EQ_U64(test, seen_row.out.len, 0);
    check_emitted_kind(test, columns->cells[1], NOTICE_KIND_WENT_LIVE);
    CHECK(test, core_str_eq(columns->cells[3], core_str_from_cstr("-")));
    CHECK(test, core_str_eq(columns->cells[4], core_str_from_cstr("-")));
    CHECK(test, core_str_eq(columns->cells[5], core_str_from_cstr("-")));
}

static void check_raised_row(ctest_t *test, size_t index, const row_columns *columns, from_releases_result result) {
    const row_expect *expect = &row_expects[index];
    CHECK(test, from_releases_kit_raised_ok(result, &seen_row));
    check_emitted_kind(test, columns->cells[1], seen_row.raise.kind);
    const char *title_sample = index == 10 ? "Scale workers" : "Import job";
    const char *rule_sample = index == 12 ? "7" : "errors above 2%";
    core_str_t want_title = apply_sample(test, columns->cells[3], title_sample, rule_sample);
    core_str_t got_title = {(const char *)seen_row.texts.title.bytes, seen_row.texts.title.len};
    CHECK(test, core_str_eq(got_title, want_title));
    core_str_t want_words = apply_sample(test, columns->cells[4], title_sample, rule_sample);
    core_str_t got_words = {(const char *)seen_row.texts.words.bytes, seen_row.texts.words.len};
    CHECK(test, core_str_eq(got_words, want_words));
    check_emitted_choices(test, columns->cells[5]);
    from_releases_over_fact over = {.kind = expect->fact_kind, .source = 9050, .source_system = 3,
                                    .how = NOTICE_HOW_OVER, .key = expect->key,
                                    .part_first = expect->first, .part_second = expect->second};
    CHECK(test, from_releases_kit_over_ok(&over, seen_row.raise.kind, seen_row.raise.subject));
}

static void check_row(ctest_t *test, size_t index, core_str_t line) {
    row_columns columns;
    split_row(test, line, &columns);
    const row_expect *expect = &row_expects[index];
    CHECK(test, core_str_eq(columns.cells[0], core_str_from_cstr(expect->label)));
    CHECK(test, core_str_eq(columns.cells[2], core_str_from_cstr(expect->cause)));
    CHECK(test, core_str_eq(columns.cells[6], core_str_from_cstr(expect->ends_with)));
    from_releases_meta meta = from_releases_kit_meta();
    from_releases_kit_reset(&seen_row);
    from_releases_result result = index < 6 ? run_first_rows(index, &meta) : run_second_rows(index, &meta);
    if (expect->quiet) {
        check_quiet_row(test, &columns, result);
        return;
    }
    check_raised_row(test, index, &columns, result);
}

static void t_readme_table_matches_all_rows(ctest_t *test) {
    core_str_t rest = table_body(test);
    for (size_t index = 0; index < SPEC_ROWS; index++) {
        check_row(test, index, next_line(&rest));
    }
}

static void t_readme_has_no_extra_or_missing_rows(ctest_t *test) {
    core_str_t rest = table_body(test);
    size_t seen = 0;
    while (rest.len > 0) {
        core_str_t line = next_line(&rest);
        if (line.len == 0) break;
        CHECK(test, core_str_starts_with(line, core_str_from_cstr("| ")));
        seen++;
    }
    CHECK_EQ_U64(test, seen, SPEC_ROWS);
}

CTEST_SUITE("from_releases_readme",
            {"readme_table_matches_all_rows", t_readme_table_matches_all_rows},
            {"readme_has_no_extra_or_missing_rows", t_readme_has_no_extra_or_missing_rows})
