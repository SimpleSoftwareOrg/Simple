#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds_readme.h"

enum { LINE_ROOM = 512 };

static char line_room[LINE_ROOM];
static core_buf_t line_buf;

static const char *step_word(noticerule_step step) {
    static const char *const words[] = {"?", "agent", "lead", "owners", "person"};
    if (step >= NOTICERULE_STEP_AGENT && step <= NOTICERULE_STEP_PERSON) return words[step];
    return "?";
}

static const char *ladder_step_word(noticeladder_step step) {
    static const char *const words[] = {"?", "agent", "lead", "owners", "person"};
    if (step >= NOTICELADDER_AGENT && step <= NOTICELADDER_PERSON) return words[step];
    return "?";
}

static const char *action_word(noticerule_action action) {
    static const char *const words[] = {"?", "none", "answer", "open", "look"};
    if (action >= NOTICERULE_ACTION_NONE && action <= NOTICERULE_ACTION_LOOK) return words[action];
    return "?";
}

static const char *open_word(notice_kinds_open opens) {
    static const char *const words[] = {"none", "item", "question", "act", "machine", "account", "run", "application"};
    if (opens <= NOTICE_KINDS_OPEN_APPLICATION) return words[opens];
    return "?";
}

static const char *door_word(notice_kinds_door door) {
    static const char *const words[] = {"none", "notice", "request"};
    if (door <= NOTICE_KINDS_DOOR_REQUEST) return words[door];
    return "?";
}

static const char *section_word(uint8_t section) {
    static const char *const words[] = {"?", "needs_you", "ready", "live", "failed", "decided", "finds", "figures", "plan"};
    if (section >= NOTICE_SECTION_NEEDS_YOU && section <= NOTICE_SECTION_PLAN) return words[section];
    return "?";
}

static void put_text(const char *text) {
    core_buf_put_str(&line_buf, core_str_from_cstr(text));
}

static void put_cell(const char *text) {
    put_text(" | ");
    put_text(text);
}

static void put_ladder(const noticeladder_row *ladder) {
    put_text(" | ");
    for (uint32_t index = 0; index < NOTICELADDER_STAGES; index++) {
        if (ladder->steps[index] == NOTICELADDER_NOBODY) break;
        if (index > 0) put_text(", ");
        put_text(ladder_step_word(ladder->steps[index]));
        bool more = index + 1 < NOTICELADDER_STAGES && ladder->steps[index + 1] != NOTICELADDER_NOBODY;
        if (more) {
            put_text(" (");
            core_buf_put_u64(&line_buf, ladder->minutes[index]);
            put_text(")");
        }
    }
}

static void put_sound(uint32_t may_claim) {
    put_text(" | ");
    if (may_claim == 0) {
        put_text("-");
        return;
    }
    bool first = true;
    static const uint32_t bits[] = {NOTICERULE_FACT_NO_UNDO, NOTICERULE_FACT_USERS_HURT, NOTICERULE_FACT_STANDSTILL};
    static const char *const names[] = {"no_undo", "users_hurt", "standstill"};
    for (uint32_t index = 0; index < 3; index++) {
        if ((may_claim & bits[index]) == 0) continue;
        if (!first) put_text(", ");
        put_text(names[index]);
        first = false;
    }
}

static void put_answers(const notice_kind_answers *answers) {
    put_text(" | ");
    if (answers->count == 0) {
        put_text("-");
        return;
    }
    for (uint32_t index = 0; index < answers->count; index++) {
        if (index > 0) put_text("; ");
        put_text(answers->words[index]);
    }
}

static void format_row(ctest_t *test, const notice_kind_row *row) {
    CHECK(test, core_buf_init(&line_buf, line_room, sizeof line_room));
    put_text("| ");
    core_buf_put_u64(&line_buf, row->number);
    put_text(" | `");
    put_text(row->name);
    put_text("`");
    put_cell(step_word(row->rule.first));
    put_ladder(&row->ladder);
    put_cell(action_word(row->rule.action));
    put_sound(row->rule.may_claim);
    put_cell(row->rule.answer == NOTICERULE_WAY_TOUCH ? "touch" : "own");
    put_cell(row->rule.at_once_by_day ? "yes" : "no");
    put_cell(open_word(row->opens));
    put_cell(door_word(row->door));
    put_answers(&row->answers);
    put_cell(row->has_end ? "yes" : "no");
    put_cell(row->may_propose ? "yes" : "no");
    put_cell(section_word(row->section));
    put_cell(row->silence);
    put_text(" |");
    CHECK(test, !core_buf_overflow(&line_buf));
}

static core_str_t readme_text(void) {
    return (core_str_t){(const char *)notice_kinds_readme, notice_kinds_readme_len};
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
    core_str_t header = core_str_from_cstr("\n## Table\n\n");
    CHECK(test, core_str_split_once(readme_text(), header, &head, &body));
    next_line(&body);
    next_line(&body);
    return body;
}

static void t_readme_table_matches_all_rows(ctest_t *test) {
    size_t count = 0;
    const notice_kind_row *rows = notice_kinds_all(&count);
    core_str_t rest = table_body(test);
    for (size_t index = 0; index < count; index++) {
        core_str_t found = next_line(&rest);
        format_row(test, &rows[index]);
        core_str_t want = core_buf_str(&line_buf);
        CHECK_EQ_U64(test, found.len, want.len);
        CHECK(test, core_str_eq(found, want));
    }
}

static void t_readme_has_no_extra_or_missing_rows(ctest_t *test) {
    size_t count = 0;
    (void)notice_kinds_all(&count);
    core_str_t rest = table_body(test);
    size_t seen = 0;
    while (rest.len > 0) {
        core_str_t line = next_line(&rest);
        if (line.len == 0) break;
        CHECK(test, core_str_starts_with(line, core_str_from_cstr("| ")));
        seen++;
    }
    CHECK_EQ_U64(test, seen, count);
}

CTEST_SUITE("notice_kinds_readme",
            {"readme_table_matches_all_rows", t_readme_table_matches_all_rows},
            {"readme_has_no_extra_or_missing_rows", t_readme_has_no_extra_or_missing_rows})
