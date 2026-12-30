#include <stdio.h>
#include <stdlib.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_refusals/posting_refusals.h"
#include "systems/posting/shared/posting_refusals/tests/posting_refusals_guard.h"

enum { GUARD_SHOWN = 120 };

static uint8_t guard_tool(uint16_t tool) {
    if (tool == POSTING_TOOL_APPROVE) return POSTING_REFUSALS_APPROVE;
    return tool == POSTING_TOOL_SCHEDULE ? POSTING_REFUSALS_PLAN : POSTING_REFUSALS_TOOLS;
}

void posting_refusals_guard_text(uint16_t tool, core_str_t text) {
    const uint8_t side = guard_tool(tool);
    const size_t shown = text.len < GUARD_SHOWN ? text.len : GUARD_SHOWN;
    if (side == POSTING_REFUSALS_TOOLS || text.len == 0u) return;
    if (posting_refusals_find(side, text) < POSTING_REFUSALS) return;
    (void)fprintf(stderr, "a refusal of %s that posting_refusals does not list: ",
                  side == POSTING_REFUSALS_APPROVE ? "approve" : "schedule");
    (void)fwrite(text.ptr, 1u, shown, stderr);
    (void)fputc('\n', stderr);
    (void)fflush(stderr);
    abort();
}

bool posting_refusals_guard_reply(uint16_t tool, const char *text, bool is_ok) {
    if (!is_ok) posting_refusals_guard_text(tool, core_str_from_cstr(text));
    return is_ok;
}
