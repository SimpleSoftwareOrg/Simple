#include "tools/lake/usage/gap/tests/gap_kit.h"

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { KIT_DATA_BYTES = 65536, KIT_TEXT_BYTES = 16384 };

static const int64_t kit_start_ms = 1700000400000;

static _Alignas(16) unsigned char kit_store[KIT_DATA_BYTES + 65536];
static simfs_t kit_state;
static usage_owners kit_owners;
static usage_gap kit_gap;
static char kit_text[KIT_TEXT_BYTES];
static char kit_rows[KIT_TEXT_BYTES];
static char kit_answers[KIT_TEXT_BYTES];
static char kit_limits[KIT_TEXT_BYTES];
static char kit_table[KIT_TEXT_BYTES];
static usage_gaps kit_gaps;

bool gap_kit_start(int64_t now_after_ms) {
    if (!simfs_init(&kit_state, (simfs_storage){kit_store, sizeof kit_store}, 5, KIT_DATA_BYTES)) return false;
    memset(&kit_gaps, 0, sizeof kit_gaps);
    kit_answers[0] = '\0';
    kit_limits[0] = '\0';
    kit_gaps.state = simfs_port(&kit_state);
    kit_gaps.now_ms = kit_start_ms + now_after_ms;
    kit_gaps.owners = &kit_owners;
    kit_gaps.gap = &kit_gap;
    kit_gaps.text = kit_text;
    kit_gaps.text_bytes = sizeof kit_text;
    kit_gaps.rows = kit_rows;
    kit_gaps.rows_bytes = sizeof kit_rows;
    return true;
}

usage_gaps *gap_kit_now(void) {
    return &kit_gaps;
}

simfs_t *gap_kit_state(void) {
    return &kit_state;
}

void gap_kit_answer(const char *account, const char *session, int64_t after_ms) {
    size_t length = strlen(kit_answers);
    (void)snprintf(kit_answers + length, sizeof kit_answers - length,
                   "msg_%zu\tclaude\t%" PRId64 "\trecord\t%s\t%s\t\t\tmodel-a\t1\t0\t0\t0\t0\t0\n", length, kit_start_ms + after_ms,
                   account, session);
}

void gap_kit_file_answer(const char *account, int64_t after_ms) {
    size_t length = strlen(kit_answers);
    (void)snprintf(kit_answers + length, sizeof kit_answers - length,
                   "talk/%zu\tagy\t%" PRId64 "\tfile\t%s\ttalk\t\t\tmodel-b\t1\t0\t\t\t0\t0\n", length, kit_start_ms + after_ms,
                   account);
}

void gap_kit_limit(const char *account, const char *window, int64_t after_ms, uint32_t used_ppm) {
    size_t length = strlen(kit_limits);
    (void)snprintf(kit_limits + length, sizeof kit_limits - length, "%s\t\t%s\t%" PRId64 "\t%" PRIu32 "\t\t0\thistory\n", account,
                   window, kit_start_ms + after_ms, used_ppm);
}

void gap_kit_shareless(const char *account, bool refused, int64_t after_ms) {
    size_t length = strlen(kit_limits);
    (void)snprintf(kit_limits + length, sizeof kit_limits - length, "%s\ts-1\tseven_day\t%" PRId64 "\t\t%" PRId64 "\t%d\tinvented\n",
                   account, kit_start_ms + after_ms, kit_start_ms + after_ms + KIT_DAY_MS, refused ? 1 : 0);
}

bool gap_kit_put(const char *name, const char *text) {
    (void)simfs_remove(&kit_state, core_str_from_cstr(name));
    return simfs_append_sync(&kit_state, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK;
}

usage_gaps_rc gap_kit_run(void) {
    if (kit_answers[0] != '\0' && !gap_kit_put("answers.tsv", kit_answers)) return USAGE_GAPS_USAGE;
    if (kit_limits[0] != '\0' && !gap_kit_put("limits.tsv", kit_limits)) return USAGE_GAPS_USAGE;
    return usage_gaps_run(&kit_gaps);
}

const char *gap_kit_table(void) {
    size_t length = 0;
    simfs_read read = {kit_table, sizeof kit_table - 1, &length};
    if (simfs_read_all(&kit_state, core_str_from_cstr("gaps.tsv"), &read) != PORTS_KFS_OK) return "no table";
    kit_table[length] = '\0';
    return kit_table;
}
