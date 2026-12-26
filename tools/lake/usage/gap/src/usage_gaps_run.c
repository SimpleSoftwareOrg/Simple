#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/gap/src/usage_gaps_limits.h"
#include "tools/lake/usage/lines/usage_lines.h"

enum { USAGE_GAPS_MODE = 0600 };

typedef usage_gaps_rc (*usage_gaps_take_fn)(usage_gaps *gaps, core_str_t line);

static usage_gaps_rc read_owners(usage_gaps *gaps) {
    static const core_str_t name = {"owners.tsv", 10};
    size_t length = 0;
    ports_kfs_err_t read = gaps->state.ops->read_all(gaps->state.ctx, name, gaps->text, gaps->text_bytes, &length);
    usage_owners_rc result;
    if (read == PORTS_KFS_E_NOT_FOUND) length = 0;
    if (read != PORTS_KFS_OK && read != PORTS_KFS_E_NOT_FOUND) return USAGE_GAPS_TABLE;
    result = usage_owners_read(gaps->owners, (core_str_t){gaps->text, length});
    if (result == USAGE_OWNERS_OK) return USAGE_GAPS_OK;
    return result == USAGE_OWNERS_FULL ? USAGE_GAPS_FULL : USAGE_GAPS_TABLE;
}

static usage_gaps_rc take_answer(usage_gaps *gaps, core_str_t line) {
    if (!usage_answer_read(&gaps->answer, line)) return USAGE_GAPS_DAMAGED;
    return usage_gap_answer(gaps->gap, usage_account_of(gaps->owners, &gaps->answer), &gaps->answer) ? USAGE_GAPS_OK
                                                                                                   : USAGE_GAPS_FULL;
}

static usage_gaps_rc read_lines(usage_gaps *gaps, core_str_t name, usage_gaps_take_fn take, usage_gaps_rc damaged) {
    usage_gaps_rc result = USAGE_GAPS_OK;
    usage_lines lines;
    core_str_t line;
    memset(&lines, 0, sizeof lines);
    lines.files = usage_files_of(&gaps->state);
    lines.path = name;
    gaps->line = 0;
    if (!usage_file_size(&gaps->state, name, &lines.size)) return damaged;
    if (!usage_lines_start(&lines, gaps->rows, gaps->rows_bytes)) return USAGE_GAPS_USAGE;
    while (result == USAGE_GAPS_OK && usage_lines_next(&lines, &line)) {
        gaps->line++;
        result = take(gaps, line);
    }
    if (result != USAGE_GAPS_OK) return result;
    return lines.failed || lines.too_long > 0 || lines.whole != lines.size ? damaged : USAGE_GAPS_OK;
}

static usage_gaps_rc fill_table(usage_gaps *gaps) {
    static const core_str_t name = {"limits.tsv", 10};
    usage_gaps_rc result;
    if (!core_buf_init(&gaps->table, gaps->text, gaps->text_bytes)) return USAGE_GAPS_USAGE;
    memset(&gaps->last, 0, sizeof gaps->last);
    memset(&gaps->sums, 0, sizeof gaps->sums);
    result = read_lines(gaps, name, usage_gaps_limit, USAGE_GAPS_TABLE);
    return result == USAGE_GAPS_OK ? usage_gaps_end(gaps) : result;
}

static usage_gaps_rc replace_table(usage_gaps *gaps) {
    static const core_str_t name = {"gaps.tsv", 8};
    ports_kfs_err_t written = gaps->state.ops->replace(gaps->state.ctx, name, core_buf_cstr(&gaps->table),
                                                       core_buf_len(&gaps->table), USAGE_GAPS_MODE);
    return written == PORTS_KFS_OK ? USAGE_GAPS_OK : USAGE_GAPS_OUTPUT;
}

usage_gaps_rc usage_gaps_run(usage_gaps *gaps) {
    static const core_str_t answers = {"answers.tsv", 11};
    usage_gaps_rc result;
    usage_gap_start(gaps->gap, gaps->now_ms);
    result = read_owners(gaps);
    if (result == USAGE_GAPS_OK) result = read_lines(gaps, answers, take_answer, USAGE_GAPS_DAMAGED);
    if (result == USAGE_GAPS_OK) result = fill_table(gaps);
    return result == USAGE_GAPS_OK ? replace_table(gaps) : result;
}
