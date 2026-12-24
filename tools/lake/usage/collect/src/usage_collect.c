#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/collect/src/usage_collect_parts.h"

enum { USAGE_US_PER_MS = 1000 };

static void put_account(char *account, core_str_t name) {
    if (name.len == 0) return;
    memset(account, 0, USAGE_ACCOUNT_BYTES + 1);
    memcpy(account, name.ptr, name.len);
}

static usage_collect_rc take_answer(usage_collect *collect, const usage_source *source) {
    usage_answer *answer = &collect->reading.answer;
    put_account(answer->account, source->account);
    switch (usage_seen_add(&collect->seen, answer)) {
        case USAGE_SEEN_NEW:
            collect->counts.answers++;
            return usage_tables_put(collect, USAGE_ANSWERS);
        case USAGE_SEEN_REPEAT:
            collect->counts.repeats++;
            return USAGE_COLLECT_OK;
        case USAGE_SEEN_DIFFERENT:
            collect->counts.different++;
            return USAGE_COLLECT_OK;
        default:
            return USAGE_COLLECT_FULL;
    }
}

static usage_collect_rc take_refusal(usage_collect *collect, const usage_source *source) {
    put_account(collect->reading.limit.account, source->account);
    collect->counts.refused++;
    return usage_tables_put(collect, USAGE_REFUSALS);
}

static usage_collect_rc take_line(usage_collect *collect, const usage_source *source, core_str_t line) {
    const usage_file_kind *kind = usage_file_kind_of(source->kind);
    usage_line_kind found;
    collect->counts.lines++;
    if (core_str_find(line, kind->needle) == CORE_NPOS) return USAGE_COLLECT_OK;
    found = kind->read(&collect->reading, line);
    if (collect->reading.odd) collect->counts.odd++;
    if (found == USAGE_LINE_MALFORMED) collect->counts.malformed++;
    if (found == USAGE_LINE_ANSWER) return take_answer(collect, source);
    return found == USAGE_LINE_LIMIT ? take_refusal(collect, source) : USAGE_COLLECT_OK;
}

static usage_collect_rc take_lines(usage_collect *collect, const usage_source *source, usage_lines *lines) {
    usage_collect_rc result = USAGE_COLLECT_OK;
    core_str_t line;
    if (!usage_reading_open(&collect->reading, source->model, source->changed_us / USAGE_US_PER_MS)) return USAGE_COLLECT_USAGE;
    if (!usage_lines_start(lines, collect->window, collect->window_bytes)) return USAGE_COLLECT_USAGE;
    while (result == USAGE_COLLECT_OK && usage_lines_next(lines, &line)) result = take_line(collect, source, line);
    collect->counts.too_long += lines->too_long;
    if (lines->failed) collect->counts.unreadable++;
    if (!lines->failed) collect->counts.files++;
    return result;
}

static usage_collect_rc take_source(usage_collect *collect, const usage_source *source) {
    usage_collect_rc result;
    usage_lines lines;
    usage_mark mark;
    if (usage_collect_marks_rule(collect, source, &mark) == USAGE_MARK_SKIP) return USAGE_COLLECT_OK;
    memset(&lines, 0, sizeof lines);
    lines.files = collect->sources;
    lines.path = source->path;
    lines.size = source->size;
    lines.from = mark.offset;
    result = take_lines(collect, source, &lines);
    if (result == USAGE_COLLECT_OK && !lines.failed) usage_collect_marks_put(collect, source, lines.whole);
    return result;
}

static usage_collect_rc take_sources(usage_collect *collect, const usage_list *list) {
    usage_collect_rc result = USAGE_COLLECT_OK;
    uint32_t index;
    for (index = 0; index < list->count && result == USAGE_COLLECT_OK; index++) {
        result = take_source(collect, &list->sources[index]);
    }
    if (result != USAGE_COLLECT_OK) return result;
    return collect->counts.unreadable > 0 ? USAGE_COLLECT_SOURCE : USAGE_COLLECT_OK;
}

usage_collect_rc usage_collect_run(usage_collect *collect, const usage_list *list) {
    usage_collect_rc result;
    usage_collect_rc written;
    memset(&collect->counts, 0, sizeof collect->counts);
    if (collect->state.ops == NULL || !usage_seen_start(&collect->seen)) return USAGE_COLLECT_USAGE;
    result = usage_tables_load(collect);
    if (result == USAGE_COLLECT_OK) result = usage_collect_marks_load(collect);
    if (result != USAGE_COLLECT_OK) return result;
    result = take_sources(collect, list);
    if (result == USAGE_COLLECT_OUTPUT) return result;
    written = usage_tables_flush(collect);
    if (written == USAGE_COLLECT_OK && result != USAGE_COLLECT_FULL) written = usage_collect_marks_save(collect);
    return written == USAGE_COLLECT_OK ? result : written;
}
