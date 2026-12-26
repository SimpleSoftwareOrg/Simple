#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/gap/src/usage_gaps_limits.h"
#include "tools/lake/usage/window/usage_window.h"

_Static_assert(USAGE_ACCOUNT_BYTES + 1 + USAGE_TEXT_BYTES + 3 * (sizeof "\t18446744073709551615" - 1) +
                       sizeof "\tnot-assessed\n" - 1 ==
                   USAGE_GAP_LINE_BYTES,
               "a line of the longest names and the largest numbers fits");

static bool is_weekly(const char *name) {
    static const char word[] = "-weekly";
    size_t length = strlen(name);
    if (usage_window_is_weekly(name)) return true;
    return length >= sizeof word && strcmp(name + length + 1 - sizeof word, word) == 0;
}

static void put_number(core_buf_t *table, bool known, uint64_t number) {
    core_buf_put_char(table, '\t');
    if (known) core_buf_put_u64(table, number);
}

usage_gaps_rc usage_gaps_end(usage_gaps *gaps) {
    const usage_gap_sums *sums = &gaps->sums;
    bool assessed;
    if (!sums->sampled) return USAGE_GAPS_OK;
    assessed = !sums->account->file_times;
    core_buf_put_str(&gaps->table, core_str_from_cstr(gaps->last.account));
    core_buf_put_char(&gaps->table, '\t');
    core_buf_put_str(&gaps->table, core_str_from_cstr(gaps->last.window));
    put_number(&gaps->table, true, sums->used_ppm);
    put_number(&gaps->table, assessed, sums->unexplained_ppm);
    put_number(&gaps->table, assessed, sums->no_account_ppm);
    core_buf_put_str(&gaps->table, core_str_from_cstr(assessed ? "\tassessed\n" : "\tnot-assessed\n"));
    return core_buf_overflow(&gaps->table) ? USAGE_GAPS_FULL : USAGE_GAPS_OK;
}

static int order_of(const usage_gaps *gaps) {
    int order = strcmp(gaps->limit.account, gaps->last.account);
    return order != 0 ? order : strcmp(gaps->limit.window, gaps->last.window);
}

static usage_gaps_rc open_next(usage_gaps *gaps) {
    usage_gaps_rc result = usage_gaps_end(gaps);
    memset(&gaps->sums, 0, sizeof gaps->sums);
    if (result != USAGE_GAPS_OK || !is_weekly(gaps->limit.window)) return result;
    gaps->sums.account = usage_gap_account_of(gaps->gap, gaps->limit.account);
    return gaps->sums.account == NULL ? USAGE_GAPS_FULL : USAGE_GAPS_OK;
}

usage_gaps_rc usage_gaps_limit(usage_gaps *gaps, core_str_t line) {
    usage_gaps_rc result = USAGE_GAPS_OK;
    int order;
    if (!usage_limit_read(&gaps->limit, line)) return USAGE_GAPS_TABLE;
    order = order_of(gaps);
    if (order < 0 || (order == 0 && gaps->limit.time_ms < gaps->last.time_ms)) return USAGE_GAPS_TABLE;
    if (order > 0) result = open_next(gaps);
    gaps->last = gaps->limit;
    if (result == USAGE_GAPS_OK && gaps->sums.account != NULL) usage_gap_sample(gaps->gap, &gaps->sums, &gaps->limit);
    return result;
}
