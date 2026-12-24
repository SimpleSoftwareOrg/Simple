#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/record/src/usage_fields.h"
#include "tools/lake/usage/record/usage_record.h"

static bool limit_fits(const usage_limit *limit) {
    if (limit->window[0] == '\0' || limit->time_ms < 0) return false;
    if (limit->reset_known && limit->reset_ms < 0) return false;
    return usage_text_fits(limit->account, USAGE_ACCOUNT_BYTES) && usage_text_fits(limit->session, USAGE_TEXT_BYTES) &&
           usage_text_fits(limit->window, USAGE_TEXT_BYTES) && usage_text_fits(limit->source, USAGE_TEXT_BYTES);
}

bool usage_limit_write(const usage_limit *limit, core_buf_t *line) {
    size_t start = core_buf_len(line);
    if (limit == NULL || line == NULL || !limit_fits(limit)) return false;
    core_buf_put_str(line, core_str_from_cstr(limit->account));
    usage_put_text(line, limit->session);
    usage_put_text(line, limit->window);
    usage_put_number(line, true, (uint64_t)limit->time_ms);
    usage_put_number(line, limit->used_known, limit->used_ppm);
    usage_put_number(line, limit->reset_known, (uint64_t)limit->reset_ms);
    usage_put_number(line, true, limit->refused ? 1u : 0u);
    usage_put_text(line, limit->source);
    return usage_put_end(line, start);
}

static bool take_limit(usage_fields *fields, usage_limit *limit) {
    uint64_t used = 0;
    uint64_t refused = 0;
    bool timed;
    bool flagged;
    usage_take_text(fields, limit->account, USAGE_ACCOUNT_BYTES);
    usage_take_text(fields, limit->session, USAGE_TEXT_BYTES);
    usage_take_text(fields, limit->window, USAGE_TEXT_BYTES);
    timed = usage_take_time(fields, &limit->time_ms);
    limit->used_known = usage_take_number(fields, UINT32_MAX, &used);
    limit->used_ppm = (uint32_t)used;
    limit->reset_known = usage_take_time(fields, &limit->reset_ms);
    flagged = usage_take_number(fields, 1, &refused);
    limit->refused = refused != 0;
    usage_take_text(fields, limit->source, USAGE_TEXT_BYTES);
    return timed && flagged && limit->window[0] != '\0' && usage_fields_done(fields);
}

bool usage_limit_read(usage_limit *limit, core_str_t line) {
    usage_fields fields;
    if (limit == NULL) return false;
    memset(limit, 0, sizeof *limit);
    usage_fields_start(&fields, line);
    if (take_limit(&fields, limit)) return true;
    memset(limit, 0, sizeof *limit);
    return false;
}
