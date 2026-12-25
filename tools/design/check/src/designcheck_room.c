#include "tools/design/check/src/designcheck_internal.h"

typedef struct table_limit {
    uint32_t most;
    const char *what;
} table_limit;

static const table_limit limits[] = {
    [DESIGNCHECK_TABLE_EVENTS] = {DESIGNCHECK_EVENTS, "different event names"},
    [DESIGNCHECK_TABLE_FIELD_NAMES] = {DESIGNCHECK_FIELD_NAMES, "different field names"},
    [DESIGNCHECK_TABLE_EVENT_FIELDS] = {DESIGNCHECK_EVENT_FIELDS, "pairs of an event and a field in event lines"},
    [DESIGNCHECK_TABLE_LINES] = {DESIGNFIT_LINES, "in and out lines"},
    [DESIGNCHECK_TABLE_GIVES] = {DESIGNFIT_LINES, "events behind gives in on lines"},
    [DESIGNCHECK_TABLE_DRAFTS] = {DESIGNFIT_LINES, "event lines"},
    [DESIGNCHECK_TABLE_CHILDREN] = {DESIGNCHECK_CHILDREN_MAX, "child lines"},
    [DESIGNCHECK_TABLE_RULES] = {DESIGNCHECK_RULES, "rules"},
    [DESIGNCHECK_TABLE_EXAMPLES] = {DESIGNCHECK_EXAMPLES, "examples"},
    [DESIGNCHECK_TABLE_EX_EVENTS] = {DESIGNCHECK_EX_EVENTS, "events in examples"},
    [DESIGNCHECK_TABLE_EX_FIELDS] = {DESIGNCHECK_EX_FIELDS, "fields in examples"},
};

bool designcheck_has_room(designcheck_state *state, designcheck_table table, uint32_t count) {
    const table_limit *limit = &limits[table];
    core_buf_t msg;
    if (count < limit->most) return true;
    if (!core_buf_init(&msg, state->scratch.work_text, sizeof state->scratch.work_text)) return false;
    core_buf_put_str(&msg, core_str_from_cstr("this line does not fit, the folder has more than "));
    core_buf_put_u64(&msg, limit->most);
    core_buf_put_char(&msg, ' ');
    core_buf_put_str(&msg, core_str_from_cstr(limit->what));
    designcheck_set_error(state, (designcheck_place){state->scratch.at_file, state->scratch.at_line}, "too_many", core_buf_str(&msg));
    return false;
}
