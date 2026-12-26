#include "lib/view/drawnsigns/src/drawnsigns_internal.h"

enum {
    DRAWNSIGNS_SKIN_FIRST = 0x1F3FB,
    DRAWNSIGNS_SKIN_LAST = 0x1F3FF,
    DRAWNSIGNS_REGIONAL_FIRST = 0x1F1E6,
    DRAWNSIGNS_REGIONAL_LAST = 0x1F1FF,
    DRAWNSIGNS_TAG_FIRST = 0xE0020,
    DRAWNSIGNS_TAG_LAST = 0xE007F,
    DRAWNSIGNS_ARROW_FIRST = 0x2190,
    DRAWNSIGNS_ARROW_LAST = 0x2BFF,
    DRAWNSIGNS_EMOJI_FIRST = 0x1F000,
    DRAWNSIGNS_EMOJI_LAST = 0x1FAFF,
    DRAWNSIGNS_AEDB_PLACES = 100
};

static const drawnsigns_range drawnsigns_aedb_ranges[] = {
    {DRAWNSIGNS_ARROW_FIRST, DRAWNSIGNS_ARROW_LAST},
    {DRAWNSIGNS_EMOJI_FIRST, DRAWNSIGNS_EMOJI_LAST},
};

static const drawnsigns_bundle drawnsigns_bundles[] = {
    {
        .ranges = drawnsigns_aedb_ranges,
        .range_count = sizeof drawnsigns_aedb_ranges / sizeof drawnsigns_aedb_ranges[0],
        .places = DRAWNSIGNS_AEDB_PLACES,
        .mark = "aedb2173ca53",
    },
};

static const drawnsigns_range drawnsigns_combining_ranges[] = {
    {0x0300, 0x036F},
    {0x0483, 0x0489},
    {0x1AB0, 0x1AFF},
    {0x1DC0, 0x1DFF},
    {0x20D0, 0x20E2},
    {0x20E4, 0x20FF},
    {0xFE20, 0xFE2F},
};

static const char *const drawnsigns_flags[] = {
    "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f",
    "\U0001f3f4\U000e0067\U000e0062\U000e0073\U000e0063\U000e0074\U000e007f",
    "\U0001f3f4\U000e0067\U000e0062\U000e0077\U000e006c\U000e0073\U000e007f",
};

const drawnsigns_bundle *drawnsigns_of(core_str_t mark) {
    size_t count = sizeof drawnsigns_bundles / sizeof drawnsigns_bundles[0];
    if (mark.ptr == NULL || mark.len == 0) return NULL;
    for (size_t index = 0; index < count; index++) {
        core_str_t known = core_str_from_cstr(drawnsigns_bundles[index].mark);
        if (core_str_eq(mark, known)) return &drawnsigns_bundles[index];
    }
    return NULL;
}

bool drawnsigns_in_list(const drawnsigns_range *ranges, size_t count, uint32_t point) {
    for (size_t index = 0; index < count; index++) {
        if (point >= ranges[index].first && point <= ranges[index].last) return true;
    }
    return false;
}

bool drawnsigns_in_bundle(const drawnsigns_bundle *bundle, uint32_t point) {
    if (bundle == NULL || bundle->ranges == NULL) return false;
    return drawnsigns_in_list(bundle->ranges, bundle->range_count, point);
}

bool drawnsigns_is_combining(uint32_t point) {
    size_t count = sizeof drawnsigns_combining_ranges / sizeof drawnsigns_combining_ranges[0];
    return drawnsigns_in_list(drawnsigns_combining_ranges, count, point);
}

bool drawnsigns_is_skin(uint32_t point) {
    return point >= DRAWNSIGNS_SKIN_FIRST && point <= DRAWNSIGNS_SKIN_LAST;
}

bool drawnsigns_is_regional(uint32_t point) {
    return point >= DRAWNSIGNS_REGIONAL_FIRST && point <= DRAWNSIGNS_REGIONAL_LAST;
}

bool drawnsigns_is_tag(uint32_t point) {
    return point >= DRAWNSIGNS_TAG_FIRST && point <= DRAWNSIGNS_TAG_LAST;
}

bool drawnsigns_is_key_base(uint32_t point) {
    if (point >= '0' && point <= '9') return true;
    return point == '#' || point == '*';
}

bool drawnsigns_is_emoji_base(uint32_t point) {
    bool in_range = (point >= DRAWNSIGNS_ARROW_FIRST && point <= DRAWNSIGNS_ARROW_LAST);
    in_range = in_range || (point >= DRAWNSIGNS_EMOJI_FIRST && point <= DRAWNSIGNS_EMOJI_LAST);
    return in_range && !drawnsigns_is_skin(point) && !drawnsigns_is_regional(point);
}

size_t drawnsigns_tag_flag_bytes(core_str_t text, size_t place) {
    core_str_t tail = {.ptr = text.ptr + place, .len = text.len - place};
    size_t count = sizeof drawnsigns_flags / sizeof drawnsigns_flags[0];
    for (size_t index = 0; index < count; index++) {
        core_str_t flag = core_str_from_cstr(drawnsigns_flags[index]);
        if (core_str_starts_with(tail, flag)) return flag.len;
    }
    return 0;
}
