#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/against/src/usage_against_parts.h"
#include "tools/lake/usage/lines/usage_lines.h"

enum { USAGE_AGAINST_MODE = 0600 };

static usage_against_rc read_theirs(usage_against *against) {
    static const core_str_t name = {"theirs.tsv", 10};
    size_t length = 0;
    ports_kfs_err_t read = against->state.ops->read_all(against->state.ctx, name, (ports_room_t){against->text, against->text_bytes}, &length);
    if (read == PORTS_KFS_E_NOT_FOUND) length = 0;
    if (read != PORTS_KFS_OK && read != PORTS_KFS_E_NOT_FOUND) return USAGE_AGAINST_TABLE;
    return usage_against_theirs(against, (core_str_t){against->text, length});
}

static usage_against_rc add_answers(usage_against *against) {
    static const core_str_t name = {"answers.tsv", 11};
    usage_against_rc result = USAGE_AGAINST_OK;
    usage_lines lines;
    core_str_t line;
    memset(&lines, 0, sizeof lines);
    lines.files = usage_files_of(&against->state);
    lines.path = name;
    if (!usage_file_size(&against->state, name, &lines.size)) return USAGE_AGAINST_DAMAGED;
    if (!usage_lines_start(&lines, against->text, against->text_bytes)) return USAGE_AGAINST_USAGE;
    while (result == USAGE_AGAINST_OK && usage_lines_next(&lines, &line)) {
        if (!usage_answer_read(&against->answer, line)) return USAGE_AGAINST_DAMAGED;
        result = usage_against_answer(against);
    }
    if (result != USAGE_AGAINST_OK) return result;
    return lines.failed || lines.too_long > 0 || lines.whole != lines.size ? USAGE_AGAINST_DAMAGED : USAGE_AGAINST_OK;
}

static usage_against_rc replace_table(usage_against *against) {
    static const core_str_t name = {"against.tsv", 11};
    core_buf_t table;
    ports_kfs_err_t written;
    if (!core_buf_init(&table, against->text, against->text_bytes)) return USAGE_AGAINST_USAGE;
    if (!usage_against_write(against, &table)) return USAGE_AGAINST_FULL;
    written = against->state.ops->replace(against->state.ctx, name, (ports_bytes_t){core_buf_cstr(&table), core_buf_len(&table)}, USAGE_AGAINST_MODE);
    return written == PORTS_KFS_OK ? USAGE_AGAINST_OK : USAGE_AGAINST_OUTPUT_FAILED;
}

usage_against_rc usage_against_run(usage_against *against) {
    usage_against_rc result;
    if (!usage_against_start(against)) return USAGE_AGAINST_USAGE;
    result = read_theirs(against);
    if (result == USAGE_AGAINST_OK) result = add_answers(against);
    return result == USAGE_AGAINST_OK ? replace_table(against) : result;
}
