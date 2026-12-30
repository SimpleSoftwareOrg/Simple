#include "tools/lake/sessionplay/sessionplay.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

const char *sessionplay_dimension_name(placesim_dimension dimension) {
    static const char *const names[PLACESIM_DIMS] = {"none", "memory", "space", "processor", "disk", "network", "account"};
    return dimension < PLACESIM_DIMS ? names[dimension] : "none";
}

static void put_cstr(core_buf_t *buf, const char *text) {
    core_buf_put_str(buf, core_str_from_cstr(text));
}

static bool send_line(core_buf_t *buf, const sessionplay_out *out) {
    core_buf_put_char(buf, '\n');
    return !core_buf_overflow(buf) && out->write(out->context, core_buf_cstr(buf), core_buf_len(buf));
}

static bool write_head(const sessionplay_summary *summary, char *line_buf, size_t line_cap, const sessionplay_out *out) {
    core_buf_t buf;
    (void)core_buf_init(&buf, line_buf, line_cap);
    put_cstr(&buf, "machines: ");
    core_buf_put_u64(&buf, summary->machine_count);
    put_cstr(&buf, "\naccounts: ");
    core_buf_put_u64(&buf, summary->account_count);
    put_cstr(&buf, "\nseeds: ");
    core_buf_put_u64(&buf, summary->seeds);
    put_cstr(&buf, "\n\nsessions\tper_hour\talone_ms\tslower_percent\tuncompared\tstopped\tnot_ended\tfirst_full");
    return send_line(&buf, out);
}

static bool write_row(const sessionplay_row *row, char *line_buf, size_t line_cap, const sessionplay_out *out) {
    core_buf_t buf;
    (void)core_buf_init(&buf, line_buf, line_cap);
    core_buf_put_u64(&buf, row->sessions);
    core_buf_put_char(&buf, '\t');
    core_buf_put_u64(&buf, row->per_hour);
    core_buf_put_char(&buf, '\t');
    core_buf_put_u64(&buf, row->alone_ms);
    core_buf_put_char(&buf, '\t');
    core_buf_put_u64(&buf, row->slower_percent);
    core_buf_put_char(&buf, '\t');
    core_buf_put_u64(&buf, row->uncompared);
    core_buf_put_char(&buf, '\t');
    core_buf_put_u64(&buf, row->stopped);
    core_buf_put_char(&buf, '\t');
    core_buf_put_u64(&buf, row->not_ended);
    core_buf_put_char(&buf, '\t');
    put_cstr(&buf, sessionplay_dimension_name(row->first_full));
    return send_line(&buf, out);
}

bool sessionplay_write_summary(const sessionplay_summary *summary, char *line_buf, size_t line_cap, const sessionplay_out *out) {
    core_buf_t buf;
    if (!write_head(summary, line_buf, line_cap, out)) return false;
    for (uint32_t index = 0; index < SESSIONPLAY_LEVELS; index++) {
        if (!write_row(&summary->rows[index], line_buf, line_cap, out)) return false;
    }
    (void)core_buf_init(&buf, line_buf, line_cap);
    put_cstr(&buf, "\nup to ");
    core_buf_put_u64(&buf, summary->up_to);
    return send_line(&buf, out);
}
