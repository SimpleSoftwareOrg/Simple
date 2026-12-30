#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/worktree/catalog/worktree_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

typedef struct entry_expect {
    const ev_entry *entry;
    const char *name;
    const row_expect *rows;
    size_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_most;
} entry_expect;

static const row_expect version_read_rows[] = {
    {"bytes", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"commit", EV_U8, EV_PLAIN, 8, 32, false, 0, 0},
    {"tree", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"digest", EV_U8, EV_PLAIN, 72, 32, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 104, 1, true, 1, UINT32_MAX},
    {"files", EV_U32, EV_PLAIN, 108, 1, true, 0, 65536},
    {"id_bytes", EV_U8, EV_PLAIN, 112, 1, true, 20, 32},
    {"digest_form", EV_U8, EV_PLAIN, 113, 1, true, 1, 255},
    {"why", EV_U8, EV_PLAIN, 114, 1, true, 0, 255},
    {"spare", EV_U8, EV_PLAIN, 115, 5, true, 0, 0},
};

static const row_expect opened_rows[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"before", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 36, 1, true, 0, UINT32_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 40, 1, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 48, 1, true, 1, UINT32_MAX},
    {"person", EV_U32, EV_PLAIN, 52, 1, true, 0, UINT32_MAX},
    {"folders_bytes", EV_U16, EV_TAIL_PART, 56, 1, true, 0, 8192},
    {"limit_bytes", EV_U16, EV_TAIL_PART, 58, 1, true, 0, 16384},
    {"folders", EV_U8, EV_PLAIN, 60, 1, true, 0, 16},
    {"limits", EV_U8, EV_PLAIN, 61, 1, true, 0, 64},
    {"limit_form", EV_U8, EV_PLAIN, 62, 1, true, 0, 2},
    {"run_from", EV_U8, EV_PLAIN, 63, 1, true, 0, 2},
    {"caller", EV_U8, EV_PLAIN, 64, 1, true, 1, 2},
    {"landing_class", EV_U8, EV_PLAIN, 65, 1, true, 0, 2},
    {"may_wait", EV_U8, EV_PLAIN, 66, 1, true, 0, 1},
    {"secret_key", EV_U8, EV_PLAIN, 67, 1, true, 0, 0},
    {"run_epoch", EV_U32, EV_PLAIN, 68, 1, true, 0, UINT32_MAX},
};

static const row_expect scope_asked_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"request", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"settled", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 48, 1, true, 0, UINT32_MAX},
    {"folders_bytes", EV_U16, EV_TAIL_PART, 52, 1, true, 0, 8192},
    {"folders", EV_U8, EV_PLAIN, 54, 1, true, 0, 16},
    {"what", EV_U8, EV_PLAIN, 55, 1, true, 1, 5},
    {"may_wait", EV_U8, EV_PLAIN, 56, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 57, 7, true, 0, 0},
};

static const row_expect scope_changed_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"request", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"holder", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"settled", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 40, 1, true, 0, UINT32_MAX},
    {"folders_bytes", EV_U16, EV_TAIL_PART, 44, 1, true, 0, 8192},
    {"folders", EV_U8, EV_PLAIN, 46, 1, true, 0, 16},
    {"owned", EV_U8, EV_PLAIN, 47, 1, true, 0, 16},
    {"what", EV_U8, EV_PLAIN, 48, 1, true, 1, 5},
    {"reason", EV_U8, EV_PLAIN, 49, 1, true, 0, 18},
    {"hinders", EV_U8, EV_PLAIN, 50, 1, true, 0, 16},
    {"spare", EV_U8, EV_PLAIN, 51, 5, true, 0, 0},
};

static const row_expect edited_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"place", EV_U32, EV_PLAIN, 24, 1, true, 0, 16777216},
    {"removed", EV_U32, EV_PLAIN, 28, 1, true, 0, 16777216},
    {"added", EV_U32, EV_PLAIN, 32, 1, true, 0, 16777216},
    {"size", EV_U32, EV_PLAIN, 36, 1, true, 0, 16777216},
    {"before", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"after", EV_U8, EV_PLAIN, 72, 32, false, 0, 0},
    {"blob", EV_U8, EV_PLAIN, 104, 32, false, 0, 0},
    {"digest", EV_U8, EV_PLAIN, 136, 32, false, 0, 0},
    {"path_bytes", EV_U16, EV_TAIL_PART, 168, 1, true, 1, 255},
    {"text_bytes", EV_U16, EV_TAIL_PART, 170, 1, true, 0, 61440},
    {"piece", EV_U16, EV_PLAIN, 172, 1, true, 1, 4096},
    {"last", EV_U8, EV_PLAIN, 174, 1, true, 0, 1},
    {"mode", EV_U8, EV_PLAIN, 175, 1, true, 0, 4},
    {"mode_before", EV_U8, EV_PLAIN, 176, 1, true, 0, 4},
    {"made_by", EV_U8, EV_PLAIN, 177, 1, true, 1, 4},
    {"seal", EV_U8, EV_PLAIN, 178, 1, true, 0, 0},
    {"as_version", EV_U8, EV_PLAIN, 179, 1, true, 0, 1},
    {"taken_out", EV_U8, EV_PLAIN, 180, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 181, 3, true, 0, 0},
};

static const row_expect row_said_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"row", EV_U32, EV_PLAIN, 56, 1, true, 1, UINT32_MAX},
    {"path_bytes", EV_U16, EV_TAIL_PART, 60, 1, true, 1, 255},
    {"key_bytes", EV_U16, EV_TAIL_PART, 62, 1, true, 0, 255},
    {"old_bytes", EV_U16, EV_TAIL_PART, 64, 1, true, 0, 4096},
    {"new_bytes", EV_U16, EV_TAIL_PART, 66, 1, true, 0, 4096},
    {"piece", EV_U16, EV_PLAIN, 68, 1, true, 1, 4096},
    {"last", EV_U8, EV_PLAIN, 70, 1, true, 0, 1},
    {"kind", EV_U8, EV_PLAIN, 71, 1, true, 1, 4},
    {"state", EV_U8, EV_PLAIN, 72, 1, true, 1, 4},
    {"code", EV_U8, EV_PLAIN, 73, 1, true, 0, 8},
    {"seal", EV_U8, EV_PLAIN, 74, 1, true, 0, 0},
    {"taken_out", EV_U8, EV_PLAIN, 75, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 76, 4, true, 0, 0},
};

static const row_expect moved_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"from_version", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"to_version", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"both_changed", EV_U32, EV_PLAIN, 72, 1, true, 0, 65536},
    {"clashes", EV_U32, EV_PLAIN, 76, 1, true, 0, 65536},
    {"taken", EV_U32, EV_PLAIN, 80, 1, true, 0, 65536},
    {"pieces", EV_U16, EV_PLAIN, 84, 1, true, 0, 4096},
    {"rows_lost", EV_U8, EV_PLAIN, 86, 1, true, 0, 16},
    {"results", EV_U8, EV_PLAIN, 87, 1, true, 0, 2},
    {"chosen", EV_U32, EV_PLAIN, 88, 1, true, 0, 65536},
    {"spare", EV_U32, EV_PLAIN, 92, 1, true, 0, 0},
};

static const row_expect edit_judged_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"files", EV_U32, EV_PLAIN, 64, 1, true, 0, 65536},
    {"rows", EV_U16, EV_PLAIN, 68, 1, true, 0, 256},
    {"piece", EV_U16, EV_PLAIN, 70, 1, true, 0, 4096},
    {"result", EV_U8, EV_PLAIN, 72, 1, true, 1, 2},
    {"reason", EV_U8, EV_PLAIN, 73, 1, true, 0, 11},
    {"same", EV_U8, EV_PLAIN, 74, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 75, 5, true, 0, 0},
};

static const row_expect fitted_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"wanted", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"clashes", EV_U32, EV_PLAIN, 64, 1, true, 0, 65536},
    {"paths_bytes", EV_U16, EV_TAIL_PART, 68, 1, true, 0, 4096},
    {"paths", EV_U8, EV_PLAIN, 70, 1, true, 0, 16},
    {"result", EV_U8, EV_PLAIN, 71, 1, true, 1, 3},
    {"rows_lost", EV_U8, EV_PLAIN, 72, 1, true, 0, 16},
    {"reason", EV_U8, EV_PLAIN, 73, 1, true, 0, 4},
    {"spare", EV_U8, EV_PLAIN, 74, 6, true, 0, 0},
};

static const row_expect called_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"number", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"command_digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"input_digest", EV_U8, EV_PLAIN, 56, 32, false, 0, 0},
    {"command_bytes", EV_U32, EV_PLAIN, 88, 1, true, 1, 65536},
    {"input_bytes", EV_U32, EV_PLAIN, 92, 1, true, 0, 8388608},
    {"hidden", EV_U32, EV_PLAIN, 96, 1, true, 0, 65536},
    {"text_bytes", EV_U16, EV_TAIL_PART, 100, 1, true, 1, 8192},
    {"seal", EV_U8, EV_PLAIN, 102, 1, true, 0, 0},
    {"way", EV_U8, EV_PLAIN, 103, 1, true, 0, 0},
    {"late", EV_U8, EV_PLAIN, 104, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 105, 7, true, 0, UINT8_MAX},
};

static const row_expect answered_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"milliseconds", EV_U32, EV_PLAIN, 56, 1, true, 0, UINT32_MAX},
    {"waited_ms", EV_U32, EV_PLAIN, 60, 1, true, 0, UINT32_MAX},
    {"bytes", EV_U32, EV_PLAIN, 64, 1, true, 0, UINT32_MAX},
    {"lines", EV_U32, EV_PLAIN, 68, 1, true, 0, UINT32_MAX},
    {"code", EV_I32, EV_PLAIN, 72, 1, false, 0, 0},
    {"end", EV_U8, EV_PLAIN, 76, 1, true, 1, 5},
    {"where", EV_U8, EV_PLAIN, 77, 1, true, 0, 2},
    {"cut", EV_U8, EV_PLAIN, 78, 1, true, 0, 1},
    {"changed", EV_U8, EV_PLAIN, 79, 1, true, 0, 31},
    {"kept", EV_U8, EV_PLAIN, 80, 1, true, 0, 1},
    {"spare_byte", EV_U8, EV_PLAIN, 81, 3, true, 0, 0},
    {"spare", EV_U32, EV_PLAIN, 84, 1, true, 0, 0},
};

static const row_expect done_said_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"message_bytes", EV_U16, EV_TAIL_PART, 24, 1, true, 0, 4096},
    {"folders_bytes", EV_U16, EV_TAIL_PART, 26, 1, true, 0, 8192},
    {"folders", EV_U8, EV_PLAIN, 28, 1, true, 0, 32},
    {"seal", EV_U8, EV_PLAIN, 29, 1, true, 0, 0},
    {"spare", EV_U8, EV_PLAIN, 30, 2, true, 0, 0},
};

static const row_expect offered_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"done", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"change", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"commit", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"reason_bytes", EV_U16, EV_TAIL_PART, 64, 1, true, 0, 512},
    {"id_bytes", EV_U8, EV_PLAIN, 66, 1, true, 0, 32},
    {"result", EV_U8, EV_PLAIN, 67, 1, true, 1, 7},
    {"change_version", EV_U32, EV_PLAIN, 68, 1, true, 0, UINT32_MAX},
};

static const row_expect line_seen_rows[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"landing", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"project", EV_U32, EV_PLAIN, 16, 1, true, 1, UINT32_MAX},
    {"line", EV_U8, EV_PLAIN, 20, 1, true, 1, 255},
    {"source", EV_U8, EV_PLAIN, 21, 1, true, 1, 255},
    {"doubted", EV_U8, EV_PLAIN, 22, 1, true, 0, 255},
    {"spare_byte", EV_U8, EV_PLAIN, 23, 1, true, 0, 0},
    {"spare", EV_U32, EV_PLAIN, 24, 2, true, 0, 0},
};

static const row_expect closed_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"landing", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"other", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"person", EV_U32, EV_PLAIN, 32, 1, true, 0, UINT32_MAX},
    {"how", EV_U8, EV_PLAIN, 36, 1, true, 1, 4},
    {"spare", EV_U8, EV_PLAIN, 37, 3, true, 0, 0},
};

static const row_expect quiet_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"since_us", EV_I64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"state", EV_U8, EV_PLAIN, 16, 1, true, 1, 2},
    {"spare", EV_U8, EV_PLAIN, 17, 7, true, 0, 0},
};

static const row_expect stopped_rows[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"digest", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"piece", EV_U16, EV_PLAIN, 48, 1, true, 0, 4096},
    {"what", EV_U8, EV_PLAIN, 50, 1, true, 1, 4},
    {"state", EV_U8, EV_PLAIN, 51, 1, true, 1, 2},
    {"spare", EV_U32, EV_PLAIN, 52, 1, true, 0, 0},
};

static const entry_expect entries[] = {
    {&worktree_version_read_entry, "worktree.version_read", version_read_rows, sizeof version_read_rows / sizeof version_read_rows[0],
     120, EV_TAIL_NONE, 0},
    {&worktree_opened_entry, "worktree.opened", opened_rows, sizeof opened_rows / sizeof opened_rows[0],
     72, EV_TAIL_TEXT, 24576},
    {&worktree_scope_asked_entry, "worktree.scope_asked", scope_asked_rows, sizeof scope_asked_rows / sizeof scope_asked_rows[0],
     64, EV_TAIL_TEXT, 8192},
    {&worktree_scope_changed_entry, "worktree.scope_changed", scope_changed_rows, sizeof scope_changed_rows / sizeof scope_changed_rows[0],
     56, EV_TAIL_TEXT, 8192},
    {&worktree_edited_entry, "worktree.edited", edited_rows, sizeof edited_rows / sizeof edited_rows[0],
     184, EV_TAIL_TEXT, 61735},
    {&worktree_row_said_entry, "worktree.row_said", row_said_rows, sizeof row_said_rows / sizeof row_said_rows[0],
     80, EV_TAIL_TEXT, 8742},
    {&worktree_moved_entry, "worktree.moved", moved_rows, sizeof moved_rows / sizeof moved_rows[0],
     96, EV_TAIL_NONE, 0},
    {&worktree_edit_judged_entry, "worktree.edit_judged", edit_judged_rows, sizeof edit_judged_rows / sizeof edit_judged_rows[0],
     80, EV_TAIL_NONE, 0},
    {&worktree_fitted_entry, "worktree.fitted", fitted_rows, sizeof fitted_rows / sizeof fitted_rows[0],
     80, EV_TAIL_TEXT, 4096},
    {&worktree_called_entry, "worktree.called", called_rows, sizeof called_rows / sizeof called_rows[0],
     112, EV_TAIL_TEXT, 8232},
    {&worktree_answered_entry, "worktree.answered", answered_rows, sizeof answered_rows / sizeof answered_rows[0],
     88, EV_TAIL_NONE, 0},
    {&worktree_done_said_entry, "worktree.done_said", done_said_rows, sizeof done_said_rows / sizeof done_said_rows[0],
     32, EV_TAIL_TEXT, 12328},
    {&worktree_offered_entry, "worktree.offered", offered_rows, sizeof offered_rows / sizeof offered_rows[0],
     72, EV_TAIL_TEXT, 512},
    {&worktree_line_seen_entry, "worktree.line_seen", line_seen_rows, sizeof line_seen_rows / sizeof line_seen_rows[0],
     32, EV_TAIL_NONE, 0},
    {&worktree_closed_entry, "worktree.closed", closed_rows, sizeof closed_rows / sizeof closed_rows[0],
     40, EV_TAIL_NONE, 0},
    {&worktree_quiet_entry, "worktree.quiet", quiet_rows, sizeof quiet_rows / sizeof quiet_rows[0],
     24, EV_TAIL_NONE, 0},
    {&worktree_stopped_entry, "worktree.stopped", stopped_rows, sizeof stopped_rows / sizeof stopped_rows[0],
     56, EV_TAIL_NONE, 0},
};

static const size_t entry_count = sizeof entries / sizeof entries[0];

static void expect_rows(ctest_t *test, const ev_field *fields, const row_expect *want, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, fields[index].name, want[index].name);
        CHECK_EQ_I64(test, fields[index].scalar, want[index].scalar);
        CHECK_EQ_I64(test, fields[index].role, want[index].role);
        CHECK_EQ_U64(test, fields[index].offset, want[index].offset);
        CHECK_EQ_U64(test, fields[index].count, want[index].count);
        CHECK_EQ_I64(test, fields[index].bounded, want[index].bounded);
        CHECK_EQ_I64(test, fields[index].low, want[index].low);
        CHECK_EQ_I64(test, fields[index].high, want[index].high);
    }
}

static void t_the_rows_of_every_entry_equal_the_table(ctest_t *test) {
    for (size_t index = 0; index < entry_count; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        if (want->entry->field_count == want->row_count) {
            expect_rows(test, want->entry->fields, want->rows, want->row_count);
        }
    }
}

static void t_every_entry_is_external_and_has_its_tail(ctest_t *test) {
    CHECK_EQ_U64(test, worktree_library.entry_count, entry_count);
    for (size_t index = 0; index < entry_count; index++) {
        const ev_entry *entry = entries[index].entry;
        CHECK(test, worktree_library.entries[index] == entry);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, entries[index].tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, entries[index].tail_most);
    }
}

static void t_a_field_that_may_only_be_zero_is_plain_and_can_grow(ctest_t *test) {
    size_t found = 0;
    for (size_t index = 0; index < entry_count; index++) {
        for (size_t field = 0; field < entries[index].entry->field_count; field++) {
            const ev_field *spare = &entries[index].entry->fields[field];
            CHECK(test, spare->role != EV_RESERVED);
            if (spare->bounded && spare->high == 0) found++;
        }
    }
    CHECK_EQ_U64(test, found, 22);
}

static void t_a_piece_of_work_has_the_key_of_nodework(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(worktree_item), sizeof(nodework_key));
    CHECK_EQ_U64(test, offsetof(worktree_item, seq), offsetof(nodework_key, seq));
    CHECK_EQ_U64(test, offsetof(worktree_item, cluster), offsetof(nodework_key, cluster));
    CHECK_EQ_U64(test, offsetof(worktree_item, epoch), offsetof(nodework_key, epoch));
}

CTEST_SUITE("worktree_rows",
            {"the_rows_of_every_entry_equal_the_table", t_the_rows_of_every_entry_equal_the_table},
            {"every_entry_is_external_and_has_its_tail", t_every_entry_is_external_and_has_its_tail},
            {"a_field_that_may_only_be_zero_is_plain_and_can_grow", t_a_field_that_may_only_be_zero_is_plain_and_can_grow},
            {"a_piece_of_work_has_the_key_of_nodework", t_a_piece_of_work_has_the_key_of_nodework})
