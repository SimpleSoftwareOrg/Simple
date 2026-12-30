#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/publish/publish.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { SAY_SECOND_US = 1000000, SAY_HASH_BYTES = 4, SAY_HASH_SHIFT = 4, SAY_HASH_MASK = 15 };

static const char ask_again[] = "\nrefreshing, ask again";

void run_tools_put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

void run_tools_put_number(core_buf_t *text, const char *before, uint64_t number, const char *after) {
    run_tools_put(text, before);
    core_buf_put_u64(text, number);
    run_tools_put(text, after);
}

void run_tools_put_field(core_buf_t *text, core_str_t words) {
    size_t used = 0;
    while (used < words.len && words.ptr[used] != 0) used++;
    hide_put_line(text, (core_str_t){.ptr = words.ptr, .len = used});
}

void run_tools_put_project(core_buf_t *text, const char *before, const project_book *projects, uint32_t project) {
    const project_row *known = projects == NULL ? NULL : project_find(projects, project);
    if (project <= RUN_PROJECT_FIRST) return;
    run_tools_put_number(text, before, project, "");
    if (known == NULL) return;
    run_tools_put(text, " (");
    run_tools_put_field(text, project_texts_of(known).repository);
    run_tools_put(text, ")");
}

void run_tools_put_hash(core_buf_t *text, const uint8_t *hash) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < SAY_HASH_BYTES; index++) {
        core_buf_put_char(text, digits[hash[index] >> SAY_HASH_SHIFT]);
        core_buf_put_char(text, digits[hash[index] & SAY_HASH_MASK]);
    }
}

void run_tools_put_signed(core_buf_t *text, int32_t number) {
    int64_t wide = number;
    if (wide < 0) run_tools_put(text, "-");
    core_buf_put_u64(text, (uint64_t)(wide < 0 ? -wide : wide));
}

void run_tools_say_marked(core_buf_t *text, uint32_t marked, const uint32_t *lines) {
    run_tools_put_number(text, "", marked, marked == 1u ? " place looks" : " places look");
    run_tools_put(text, " like a key or a path of this machine: ");
    for (uint32_t index = 0; index < marked && index < RUN_SHOW_LINES_MAX; index++) {
        run_tools_put_number(text, index == 0u ? (marked == 1u ? "line " : "lines ") : ", ", lines[index], "");
    }
    if (marked > RUN_SHOW_LINES_MAX) run_tools_put(text, " and more");
}

void run_tools_say_title(core_buf_t *text, const run_issues_book *book, const run_ledger_row *row) {
    char title[PUBLISH_TITLE_MAX + 1];
    core_str_t named = run_ledger_title(row, run_issues_text(book));
    publish_card card = {.issue = row->issue, .title = named.ptr, .title_len = core_at_most_u32(named.len, RUN_BRIEF_TITLE_KEPT)};
    core_buf_put(text, title, publish_title(&card, title, sizeof title));
}

static uint64_t age_s(int64_t then_us, int64_t now_us) {
    if (now_us <= then_us || then_us < 0) return 0;
    return ((uint64_t)now_us - (uint64_t)then_us) / SAY_SECOND_US;
}

static bool never_read(const run_issues_book *book) {
    return book == NULL || book->at_us == 0;
}

bool run_tools_issues_stale(const run_issues_book *book, int64_t now_us) {
    if (never_read(book) || book->count == 0u) return true;
    return age_s(book->at_us, now_us) > RUN_TOOLS_STALE_S;
}

static void say_issue_rows(core_buf_t *text, core_str_t rows) {
    listing_row row;
    size_t place = listing_next(rows, 0, &row);
    while (place > 0u) {
        run_tools_put_number(text, "\nissue ", row.number, ": ");
        core_buf_put_str(text, row.title);
        place = listing_next(rows, place, &row);
    }
}

static void say_issue_count(core_buf_t *text, uint32_t count) {
    const char *after = count == 1u ? " open issue with the factory's label" : " open issues with the factory's label";
    run_tools_put_number(text, count < RUN_TOOLS_LIST_MOST ? "" : "the newest ", count, after);
    if (count >= RUN_TOOLS_LIST_MOST) run_tools_put(text, " (there may be more)");
}

void run_tools_say_issues(core_buf_t *text, const run_issues_book *book, int64_t now_us) {
    if (never_read(book)) {
        run_tools_put(text, "the issues are not read yet");
    } else {
        say_issue_count(text, book->count);
        run_tools_put_number(text, ", read ", age_s(book->at_us, now_us), " s ago");
        say_issue_rows(text, run_issues_text(book));
    }
    if (book != NULL && book->reason != 0u) {
        run_tools_put(text, "\nthe last reading failed: ");
        run_tools_put(text, run_tools_reason_word(RUN_STAGE_NONE, book->reason));
    }
    if (run_tools_issues_stale(book, now_us)) run_tools_put(text, ask_again);
}

static void say_state(core_buf_t *text, const run_ledger_row *row) {
    if (row == NULL) {
        run_tools_put(text, "not in the list any more");
        return;
    }
    run_tools_put(text, run_tools_state_word(row));
    if (row->outcome == 0u) return;
    run_tools_put(text, ", the agent ");
    run_tools_put(text, run_tools_outcome_word(row));
    run_tools_put(text, ", exit code ");
    run_tools_put_signed(text, row->exit_code);
}

static size_t line_end(core_str_t rows, size_t from) {
    const char *end = memchr(rows.ptr + from, '\n', rows.len - from);
    return end == NULL ? rows.len : (size_t)(end - rows.ptr);
}

static size_t skip_old(core_str_t rows, uint32_t *skipped) {
    size_t from = 0;
    while (rows.len - from > RUN_TOOLS_LOG_BYTES) {
        size_t end = line_end(rows, from);
        from = end < rows.len ? end + 1u : rows.len;
        *skipped += 1u;
    }
    return from;
}

static void say_log_lines(core_buf_t *text, core_str_t rows, size_t start) {
    size_t from = start;
    while (from < rows.len) {
        size_t end = line_end(rows, from);
        run_tools_put(text, "\n");
        hide_put_line(text, (core_str_t){.ptr = rows.ptr + from, .len = end - from});
        from = end + 1u;
    }
}

static void say_held(core_buf_t *text, const run_view *screen) {
    core_str_t rows = {.ptr = screen->text, .len = screen->text_bytes};
    uint64_t end = run_screen_log_end(screen);
    uint32_t skipped = 0;
    size_t from = skip_old(rows, &skipped);
    run_tools_put_number(text, "\nlines ", screen->log_first + skipped + 1u, "");
    run_tools_put_number(text, " to ", end, "");
    run_tools_put_number(text, " of ", screen->total > end ? screen->total : end, ":");
    say_log_lines(text, rows, from);
}

void run_tools_say_log(core_buf_t *text, const run_view *screen, const run_ledger_book *book) {
    if (screen == NULL || screen->run_id == 0u) {
        run_tools_put(text, "no run yet");
        return;
    }
    run_tools_put_number(text, "run ", screen->run_id, ": ");
    say_state(text, run_ledger_find(book, screen->run_id));
    if (run_screen_followed(screen) != screen->run_id) {
        run_tools_put_number(text, "\nNot followed while the log of run ", run_screen_followed(screen), " is open");
        return;
    }
    if (screen->log_count == 0u || screen->text_bytes > sizeof screen->text) run_tools_put(text, "\nno lines yet");
    else say_held(text, screen);
}
