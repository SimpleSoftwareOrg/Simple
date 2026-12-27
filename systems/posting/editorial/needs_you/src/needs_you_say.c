#include "systems/posting/editorial/needs_you/needs_you.h"

static void needs_you_put_one(const needs_you_out *out, const posting_when_moment *moment, posting_view_buf *text) {
    if (out->first_utc > 0 && moment != NULL && out->first_is_soon != 0u) {
        posting_view_buf_cstr(text, "1 post needs you before ");
        posting_when_put_time(text, moment);
        posting_view_buf_cstr(text, ": it has no yes yet.");
        return;
    }
    if (out->first_utc > 0 && moment != NULL) {
        posting_view_buf_cstr(text, "1 post needs you, the first by ");
        posting_when_put_time(text, moment);
        posting_view_buf_cstr(text, ".");
        return;
    }
    posting_view_buf_cstr(text, "1 post needs you.");
}

void needs_you_say(const needs_you_out *out, const posting_when_moment *moment, posting_view_buf *text) {
    if (out == NULL || text == NULL || out->total == 0u) return;
    if (out->total == 1u) {
        needs_you_put_one(out, moment, text);
        return;
    }
    posting_view_buf_u64(text, out->total);
    posting_view_buf_cstr(text, " posts need you");
    if (out->first_utc > 0 && moment != NULL) {
        posting_view_buf_cstr(text, ", the first by ");
        posting_when_put_time(text, moment);
    }
    posting_view_buf_cstr(text, ".");
}
