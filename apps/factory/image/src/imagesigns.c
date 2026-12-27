#include "apps/factory/image/src/imagesigns.h"

static const char *const imagesigns_names[] = {
    [AGENTROW_WORK] = "work ",   [AGENTROW_ANSWER] = "answer ", [AGENTROW_LIMIT] = "limit ",
    [AGENTROW_LOGIN] = "login ", [AGENTROW_FAILED] = "failed ", [AGENTROW_DONE] = "done "};

static const agentrow *imagesigns_row(core_str_t program) {
    const agentrow *row = agentrow_at(0);
    for (uint32_t place = 1; row != NULL && !core_str_eq(core_str_from_cstr(row->program), program); place++) row = agentrow_at(place);
    return row;
}

static void imagesigns_put(core_buf_t *into, agentrow_sign sign) {
    if (sign == AGENTROW_NO_SIGN) return;
    core_buf_put_str(into, core_str_from_cstr(imagesigns_names[sign]));
}

bool imagesigns_say(core_buf_t *into, core_str_t program, core_str_t output) {
    static agentrow_scan scan;
    const agentrow *row = imagesigns_row(program);
    agentrow_line line;
    if (row == NULL || !agentrow_begin(&scan, row)) return false;
    while (agentrow_feed(&scan, &output, &line)) imagesigns_put(into, line.sign);
    if (agentrow_finish(&scan, &line)) imagesigns_put(into, line.sign);
    return scan.broken == 0 && !core_buf_overflow(into);
}
