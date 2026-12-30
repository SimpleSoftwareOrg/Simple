#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/notices/foryou/from_work/from_work_readme.h"
#include "systems/notices/foryou/from_work/tests/from_work_kit.h"

enum { TEXT_ROOM = 768, SAMPLE_ROWS = 17, SAMPLE_VALUES = 14 };

typedef enum { CELL_LABEL, CELL_KIND, CELL_CAUSE, CELL_TITLE, CELL_WORDS, CELL_ANSWERS, CELL_ENDS, CELL_COUNT } cell_place;

typedef struct sample_row {
    const char *label;
    from_work_fact_kind kind;
    from_work_place_state place_state;
    bool second_round;
    bool unknown_end;
} sample_row;

typedef struct sample_value {
    const char *mark;
    const char *value;
} sample_value;

static const sample_row sample_rows[SAMPLE_ROWS] = {
    {"`live_only_for_you` (live)", FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, FROM_WORK_PLACE_LIVE, false, false},
    {"`live_only_for_you` (live, again)", FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, FROM_WORK_PLACE_LIVE, true, false},
    {"`live_only_for_you` (copy)", FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, FROM_WORK_PLACE_COPY, false, false},
    {"`live_only_for_you` (copy, again)", FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, FROM_WORK_PLACE_COPY, true, false},
    {"`live_only_for_you` (unknown)", FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`live_only_for_you` (unknown, again)", FROM_WORK_FACT_LIVE_ONLY_FOR_YOU, FROM_WORK_PLACE_UNKNOWN, true, false},
    {"`ready_for_review`", FROM_WORK_FACT_READY_FOR_REVIEW, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`ready_for_review` (round 2..4 or again)", FROM_WORK_FACT_READY_FOR_REVIEW, FROM_WORK_PLACE_UNKNOWN, true, false},
    {"`examples_to_confirm`", FROM_WORK_FACT_EXAMPLES_TO_CONFIRM, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`examples_to_confirm` (unknown end)", FROM_WORK_FACT_EXAMPLES_TO_CONFIRM, FROM_WORK_PLACE_UNKNOWN, false, true},
    {"`mockups_to_look_at`", FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`mockups_to_look_at` (unknown end)", FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT, FROM_WORK_PLACE_UNKNOWN, false, true},
    {"`priority_set`", FROM_WORK_FACT_PRIORITY_SET, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`agent_question`", FROM_WORK_FACT_AGENT_QUESTION, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`done`", FROM_WORK_FACT_DONE, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`went_live`", FROM_WORK_FACT_WENT_LIVE, FROM_WORK_PLACE_UNKNOWN, false, false},
    {"`failed_handled`", FROM_WORK_FACT_FAILED_HANDLED, FROM_WORK_PLACE_UNKNOWN, false, false},
};

static const sample_value sample_values[SAMPLE_VALUES] = {
    {"<app_name>", "Calendar"},
    {"<copy_reason>", "shared total"},
    {"<round>", "2"},
    {"<remarks> remark(s)", "3 remarks"},
    {"<count> variant(s)", "3 variants"},
    {"<count>", "3"},
    {"<old_priority>", "low"},
    {"<new_priority>", "high"},
    {"<reason>", "blocks export"},
    {"<proposed>", "use option two"},
    {"<wait>", "Waits 1 hour"},
    {"<silence_means>", "option two is taken"},
    {"<what_failed>", "import step"},
    {"<tried again/waits/given back>", "tried again"},
};

static char text_room[TEXT_ROOM];
static char other_room[TEXT_ROOM];
static core_buf_t text_buf;
static core_str_t cells[CELL_COUNT];
static from_work_kit_seen seen;
static from_work_fact work;

static void put_text(const char *text) {
    core_buf_put_str(&text_buf, core_str_from_cstr(text));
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
    core_str_t readme = {(const char *)from_work_readme, from_work_readme_len};
    core_str_t head;
    core_str_t body;
    CHECK(test, core_str_split_once(readme, core_str_from_cstr("\n## Table\n\n"), &head, &body));
    next_line(&body);
    next_line(&body);
    return body;
}

static void cut_cells(ctest_t *test, core_str_t line) {
    core_str_t bar = core_str_from_cstr(" | ");
    CHECK(test, line.len > 4 && core_str_starts_with(line, core_str_from_cstr("| ")));
    CHECK(test, memcmp(line.ptr + line.len - 2, " |", 2) == 0);
    core_str_t rest = {line.ptr + 2, line.len - 4};
    for (size_t index = 0; index + 1 < CELL_COUNT; index++) {
        core_str_t tail;
        CHECK(test, core_str_split_once(rest, bar, &cells[index], &tail));
        rest = tail;
    }
    CHECK_EQ_U64(test, core_str_find(rest, bar), CORE_NPOS);
    cells[CELL_ENDS] = rest;
}

static void put_sample(ctest_t *test, const sample_value *sample) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(core_buf_str(&text_buf), core_str_from_cstr(sample->mark), &head, &tail)) return;
    core_buf_t other;
    CHECK(test, core_buf_init(&other, other_room, sizeof other_room));
    core_buf_put_str(&other, head);
    core_buf_put_str(&other, core_str_from_cstr(sample->value));
    core_buf_put_str(&other, tail);
    CHECK(test, !core_buf_overflow(&other));
    CHECK(test, core_buf_init(&text_buf, text_room, sizeof text_room));
    core_buf_put_str(&text_buf, core_buf_str(&other));
}

static void expand_words(ctest_t *test) {
    core_str_t cell = cells[CELL_WORDS];
    CHECK(test, cell.len > 2 && cell.ptr[0] == '`' && cell.ptr[cell.len - 1] == '`');
    CHECK(test, core_buf_init(&text_buf, text_room, sizeof text_room));
    core_buf_put(&text_buf, cell.ptr + 1, cell.len - 2);
    for (size_t index = 0; index < SAMPLE_VALUES; index++) put_sample(test, &sample_values[index]);
    CHECK(test, !core_buf_overflow(&text_buf));
}

static void raise_sample(ctest_t *test, const sample_row *row) {
    work = from_work_kit_base(row->kind);
    work.place_state = row->place_state;
    if (row->place_state != FROM_WORK_PLACE_LIVE) work.app_name = (core_str_t){NULL, 0};
    if (row->place_state == FROM_WORK_PLACE_COPY) work.copy_reason = core_str_from_cstr("shared total");
    if (row->second_round) {
        work.round = 2;
        work.remarks_answered = 3;
    }
    if (row->unknown_end) {
        work.wait_mode = FROM_WORK_WAIT_UNKNOWN;
        work.until_s = 0;
    }
    from_work_kit_reset(&seen);
    CHECK(test, from_work_kit_raised_ok(from_work_raise(&work, &seen.out), &seen));
}

static void put_answers(const notice_kind_row *kind) {
    if (kind->answers.count == 0) put_text("-");
    for (uint8_t index = 0; index < kind->answers.count; index++) {
        put_text(index > 0 ? "; `" : "`");
        put_text(kind->answers.words[index]);
        put_text("`");
    }
}

static void check_kind_and_answers(ctest_t *test) {
    const notice_kind_row *kind = notice_kinds_by_number(seen.raise.kind);
    CHECK(test, kind != NULL);
    if (kind == NULL) return;
    CHECK(test, kind->door != NOTICE_KINDS_DOOR_NOTICE);
    CHECK(test, core_buf_init(&text_buf, text_room, sizeof text_room));
    core_buf_put_u64(&text_buf, kind->number);
    put_text(" `");
    put_text(kind->name);
    put_text("`");
    CHECK(test, core_str_eq(cells[CELL_KIND], core_buf_str(&text_buf)));
    CHECK(test, core_buf_init(&text_buf, text_room, sizeof text_room));
    put_answers(kind);
    CHECK(test, core_str_eq(cells[CELL_ANSWERS], core_buf_str(&text_buf)));
}

static void check_cause_and_end(ctest_t *test, const sample_row *row) {
    bool is_ask = core_str_eq(cells[CELL_CAUSE], core_str_from_cstr("ask (seq, cluster, epoch)"));
    CHECK(test, is_ask || core_str_eq(cells[CELL_CAUSE], core_str_from_cstr("item (seq, cluster, epoch)")));
    from_work_key key = is_ask ? work.ask : work.item;
    CHECK(test, from_work_kit_subject_eq(seen.raise.subject, key));
    CHECK(test, core_str_eq(cells[CELL_ENDS], core_str_from_cstr("`notice.over`")));
    from_work_over_fact over = {.kind = row->kind, .key = key, .source = 9002, .person = work.person,
                                .source_system = 3, .how = NOTICE_HOW_OVER};
    CHECK(test, from_work_kit_over_ok(&over, seen.raise.kind));
}

static void check_title_and_words(ctest_t *test) {
    CHECK(test, core_str_eq(cells[CELL_TITLE], core_str_from_cstr("`<title>`")));
    CHECK(test, from_work_kit_part_eq(seen.texts.title, "Export calendar"));
    expand_words(test);
    CHECK_EQ_U64(test, seen.texts.words.len, core_buf_len(&text_buf));
    CHECK(test, from_work_kit_part_eq(seen.texts.words, core_buf_cstr(&text_buf)));
}

static void t_readme_table_matches_all_rows(ctest_t *test) {
    core_str_t rest = table_body(test);
    for (size_t index = 0; index < SAMPLE_ROWS; index++) {
        const sample_row *row = &sample_rows[index];
        cut_cells(test, next_line(&rest));
        CHECK(test, core_str_eq(cells[CELL_LABEL], core_str_from_cstr(row->label)));
        raise_sample(test, row);
        check_kind_and_answers(test);
        check_cause_and_end(test, row);
        check_title_and_words(test);
    }
}

static void t_readme_has_no_extra_or_missing_rows(ctest_t *test) {
    core_str_t rest = table_body(test);
    size_t rows = 0;
    while (rest.len > 0) {
        core_str_t line = next_line(&rest);
        if (line.len == 0) break;
        CHECK(test, core_str_starts_with(line, core_str_from_cstr("| ")));
        rows++;
    }
    CHECK_EQ_U64(test, rows, SAMPLE_ROWS);
}

CTEST_SUITE("from_work_readme",
            {"readme_table_matches_all_rows", t_readme_table_matches_all_rows},
            {"readme_has_no_extra_or_missing_rows", t_readme_has_no_extra_or_missing_rows})
