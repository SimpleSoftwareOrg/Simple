#include "lib/fmt/briefform/src/briefform_internal.h"

static bool leave_out(briefform_brief *shape, const briefform_text *text, briefform_part part) {
    if (text->words.len == 0 || (shape->left_out & part) != 0) return false;
    shape->left_out |= part;
    return true;
}

static bool make_shorter(briefform_brief *shape, const briefform_parts *parts) {
    if (leave_out(shape, &parts->map, BRIEFFORM_MAP)) return true;
    if (leave_out(shape, &parts->decisions, BRIEFFORM_DECISIONS)) return true;
    if (leave_out(shape, &parts->patch, BRIEFFORM_PATCH)) return true;
    if (shape->remarks_given <= 1) return false;
    shape->remarks_given--;
    return true;
}

briefform_brief briefform_write(const briefform_parts *parts, char room[BRIEFFORM_ROOM]) {
    briefform_brief brief = {.reason = briefform_judge(parts)};
    if (brief.reason != BRIEFFORM_OK) return brief;
    brief.remarks_given = parts->remark_count;
    do {
        core_buf_t into;
        (void)core_buf_init(&into, room, BRIEFFORM_ROOM);
        size_t same_bytes = briefform_render(&into, parts, &brief);
        if (core_buf_overflow(&into)) continue;
        brief.text = core_buf_str(&into);
        brief.same_bytes = same_bytes;
        return brief;
    } while (make_shorter(&brief, parts));
    brief.reason = BRIEFFORM_TOO_LONG;
    brief.left_out = 0;
    brief.remarks_given = 0;
    return brief;
}
