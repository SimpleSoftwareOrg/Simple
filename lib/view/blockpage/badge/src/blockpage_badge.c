#include "lib/view/blockpage/badge/blockpage_badge.h"

#include "lib/view/screenframe/screenframe_put.h"

enum { BADGE_MOST = 99 };

static const core_str_t badge_none = {0};

void blockpage_badge_part(core_buf_t *out, uint32_t index) {
    frame_put(out, ",'badge':{'@path':'/_/badge__", badge_none);
    core_buf_put_u64(out, index);
    frame_put(out, "'}", badge_none);
}

void blockpage_badge_word(core_buf_t *out, uint32_t index, uint32_t badge, bool marked) {
    frame_put(out, "'badge__", badge_none);
    core_buf_put_u64(out, index);
    frame_put(out, "':'", badge_none);
    if (badge > 0) core_buf_put_u64(out, badge < BADGE_MOST ? badge : BADGE_MOST);
    if (badge > BADGE_MOST) core_buf_put_char(out, '+');
    if (marked) core_buf_put_str(out, core_str_from_cstr(badge > 0 ? " \u2022" : "\u2022"));
    frame_put(out, "',", badge_none);
}

uint32_t blockpage_badge_sum(uint32_t sum, uint32_t badge) {
    return badge > UINT32_MAX - sum ? UINT32_MAX : sum + badge;
}
