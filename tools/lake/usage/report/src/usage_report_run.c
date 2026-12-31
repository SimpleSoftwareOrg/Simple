#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/lines/usage_lines.h"
#include "tools/lake/usage/report/src/usage_report_write.h"

enum { USAGE_REPORT_MODE = 0600 };

static usage_report_rc read_owners(usage_report *report) {
    static const core_str_t name = {"owners.tsv", 10};
    size_t length = 0;
    ports_kfs_err_t read = report->state.ops->read_all(report->state.ctx, name, (ports_room_t){report->text, report->text_bytes}, &length);
    usage_owners_rc result;
    if (read == PORTS_KFS_E_NOT_FOUND) length = 0;
    if (read != PORTS_KFS_OK && read != PORTS_KFS_E_NOT_FOUND) return USAGE_REPORT_TABLE;
    result = usage_owners_read(report->owners, (core_str_t){report->text, length});
    if (result == USAGE_OWNERS_OK) return USAGE_REPORT_OK;
    return result == USAGE_OWNERS_FULL ? USAGE_REPORT_FULL : USAGE_REPORT_TABLE;
}

static usage_report_rc add_answers(usage_report *report) {
    static const core_str_t name = {"answers.tsv", 11};
    usage_lines lines;
    core_str_t line;
    memset(&lines, 0, sizeof lines);
    lines.files = usage_files_of(&report->state);
    lines.path = name;
    if (!usage_file_size(&report->state, name, &lines.size)) return USAGE_REPORT_DAMAGED;
    if (!usage_lines_start(&lines, report->text, report->text_bytes)) return USAGE_REPORT_USAGE;
    while (usage_lines_next(&lines, &line)) {
        if (!usage_answer_read(&report->answer, line)) return USAGE_REPORT_DAMAGED;
        if (!usage_report_add(report)) return USAGE_REPORT_FULL;
    }
    return lines.failed || lines.too_long > 0 || lines.whole != lines.size ? USAGE_REPORT_DAMAGED : USAGE_REPORT_OK;
}

static usage_report_rc replace_table(usage_report *report) {
    static const core_str_t name = {"tokens.tsv", 10};
    core_buf_t table;
    if (!core_buf_init(&table, report->text, report->text_bytes)) return USAGE_REPORT_USAGE;
    if (!usage_report_write(report, &table)) return USAGE_REPORT_FULL;
    if (report->state.ops->replace(report->state.ctx, name, (ports_bytes_t){core_buf_cstr(&table), core_buf_len(&table)}, USAGE_REPORT_MODE) !=
        PORTS_KFS_OK) {
        return USAGE_REPORT_OUTPUT;
    }
    return USAGE_REPORT_OK;
}

usage_report_rc usage_report_run(usage_report *report) {
    usage_report_rc result;
    report->count = 0;
    memset(report->index, 0, sizeof *report->index);
    result = read_owners(report);
    if (result == USAGE_REPORT_OK) result = add_answers(report);
    return result == USAGE_REPORT_OK ? replace_table(report) : result;
}
