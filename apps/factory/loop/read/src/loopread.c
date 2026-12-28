#include "apps/factory/loop/read/loopread.h"

#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "lib/base/core/parse.h"

static const char *const loopread_at_work[] = {"preparing", "running", "harvesting", "publishing", "discarding"};
static const char *const loopread_pull_states[] = {"unknown", "open", "merged", "closed"};

bool loopread_working(core_str_t word) {
    for (size_t index = 0; index < sizeof loopread_at_work / sizeof loopread_at_work[0]; index++) {
        if (looptext_is(word, loopread_at_work[index])) return true;
    }
    return false;
}

static core_str_t loopread_until(core_str_t text, const char *mark) {
    core_str_t head;
    (void)core_str_split_once(text, core_str_from_cstr(mark), &head, NULL);
    return head;
}

static bool loopread_pull_here(core_str_t text, loopread_row *row) {
    if (!looptext_take_number(&text, &row->pull) || !looptext_take(&text, " ")) return false;
    for (size_t index = 0; index < sizeof loopread_pull_states / sizeof loopread_pull_states[0]; index++) {
        if (looptext_begins(text, loopread_pull_states[index])) {
            row->pull_state = looptext_head(text, strlen(loopread_pull_states[index]));
            return true;
        }
    }
    return false;
}

static void loopread_pull(core_str_t rest, loopread_row *row) {
    core_str_t tail = rest;
    while (core_str_split_once(tail, core_str_from_cstr(", #"), NULL, &tail)) {
        if (loopread_pull_here(tail, row)) return;
    }
    row->pull = 0;
}

static bool loopread_state_works(core_str_t rest) {
    return loopread_working(loopread_until(loopread_until(rest, ","), " "));
}

static bool loopread_project(core_str_t *line, loopread_row *row) {
    core_str_t rest;
    if (!looptext_take(line, " of project ")) return true;
    if (!looptext_take_number(line, &row->project)) return false;
    if (!looptext_take(line, " (")) return true;
    if (!core_str_split_once(*line, core_str_from_cstr("), "), NULL, &rest)) return false;
    *line = looptext_rest(*line, line->len - rest.len - strlen(", "));
    return true;
}

static bool loopread_line(core_str_t line, loopread_row *row) {
    *row = (loopread_row){.project = LOOPREAD_FIRST_PROJECT};
    if (!looptext_take(&line, "run ") || !looptext_take_number(&line, &row->run)) return false;
    if (!looptext_take(&line, ": issue ") || !looptext_take_number(&line, &row->issue)) return false;
    if (!loopread_project(&line, row) || !looptext_take(&line, ", ")) return false;
    loopread_pull(line, row);
    row->conflict = looptext_has(line, "conflicts with main");
    row->works = loopread_state_works(line);
    return true;
}

uint32_t loopread_count_working(core_str_t text) {
    core_str_t line;
    core_str_t rest;
    loopread_row row;
    uint32_t count = 0;
    while (looptext_line(&text, &line)) {
        if (loopread_line(line, &row)) {
            count += row.works ? 1u : 0u;
            continue;
        }
        if (!looptext_begins(line, "run ") || !core_str_split_once(line, core_str_from_cstr(", "), NULL, &rest)) continue;
        count += loopread_state_works(rest) ? 1u : 0u;
    }
    return count;
}

bool loopread_runs(core_str_t text, uint64_t project, loopread_rows *rows) {
    core_str_t line;
    loopread_row row;
    rows->count = 0;
    while (looptext_line(&text, &line)) {
        if (!loopread_line(line, &row) || row.project != project) continue;
        if (rows->count == LOOPREAD_ROWS) return false;
        rows->row[rows->count] = row;
        rows->count++;
    }
    return true;
}

static core_str_t loopread_field(core_str_t text, const char *name) {
    core_str_t line;
    core_str_t head;
    core_str_t value;
    while (looptext_line(&text, &line)) {
        if (core_str_split_once(line, core_str_from_cstr(": "), &head, &value) && looptext_is(head, name)) return value;
    }
    return (core_str_t){NULL, 0};
}

static core_str_t loopread_unfinished(core_str_t text) {
    core_str_t line;
    while (looptext_line(&text, &line)) {
        if (looptext_begins(line, "not finished")) return line;
    }
    return (core_str_t){NULL, 0};
}

static bool loopread_small_hex(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (core_parse_hex_nibble(text.ptr[index]) < 0 || core_ascii_lower(text.ptr[index]) != text.ptr[index]) return false;
    }
    return true;
}

static void loopread_patch(loopread_view *view) {
    static const char mark[] = " bytes, hash ";
    core_str_t tail = view->patch;
    core_str_t head;
    while (core_str_split_once(tail, core_str_from_cstr(mark), &head, &tail)) {
        const core_str_t hash = looptext_head(tail, LOOPREAD_HASH_BYTES);
        if (hash.len < LOOPREAD_HASH_BYTES || !loopread_small_hex(hash)) continue;
        if (!looptext_number_before(head, head.len, &view->bytes)) continue;
        view->hash = hash;
        return;
    }
}

static void loopread_numbers(core_str_t text, loopread_view *view) {
    core_str_t time = loopread_field(text, "time");
    core_str_t pull = loopread_field(text, "pull request");
    if (!looptext_take_number(&time, &view->seconds) || !looptext_begins(time, " s")) view->seconds = 0;
    if (!looptext_take(&pull, "#") || !looptext_take_number(&pull, &view->pull)) return;
    view->pull_open = !looptext_begins(pull, " merged") && !looptext_begins(pull, " closed");
}

static bool loopread_can(core_str_t can, const char *word) {
    core_str_t one;
    bool more = true;
    while (more) {
        more = core_str_split_once(can, core_str_from_cstr(", "), &one, &can);
        if (looptext_is(one, word)) return true;
    }
    return false;
}

static bool loopread_has_digit(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (core_str_find(core_str_from_cstr("123456789"), (core_str_t){text.ptr + index, 1}) != CORE_NPOS) return true;
    }
    return false;
}

static bool loopread_has_line(core_str_t text, const char *wanted) {
    core_str_t line;
    while (looptext_line(&text, &line)) {
        if (looptext_is(line, wanted)) return true;
    }
    return false;
}

static bool loopread_no_patch(core_str_t patch) {
    return looptext_is(patch, "none") || looptext_is(patch, "0 files +0 -0, 0 bytes, patch refused (empty)");
}

static bool loopread_ended_early(core_str_t text, const loopread_view *view) {
    return looptext_is(loopread_field(text, "exit code"), "66") && looptext_is(view->cause, "exit code") && loopread_no_patch(view->patch)
           && looptext_begins(view->tokens, "input 0") && !view->agent;
}

static void loopread_early(core_str_t text, loopread_view *view) {
    view->agent = loopread_has_digit(view->tokens);
    if (!loopread_ended_early(text, view)) return;
    view->not_ready = loopread_has_line(text, "According to the agent's output: no last message, 0 commands");
    view->untold = loopread_has_line(text, "The agent's output is being read")
                   || loopread_has_line(text, "The agent's output was not read: an older version made the run, or too many were open");
}

void loopread_run(core_str_t text, loopread_view *view) {
    *view = (loopread_view){0};
    view->state = loopread_field(text, "state");
    view->cause = loopread_field(text, "cause");
    view->outcome = loopread_field(text, "outcome");
    view->base = loopread_field(text, "base");
    view->patch = loopread_field(text, "patch");
    view->tokens = loopread_field(text, "tokens");
    view->unfinished = loopread_unfinished(text);
    view->can_discard = loopread_can(loopread_field(text, "possible now"), "discard");
    loopread_patch(view);
    loopread_numbers(text, view);
    loopread_early(text, view);
}
