#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/drawnsigns/tests/drawnsigns_kit.h"

enum {
    DRAWNSIGNS_DIGEST_CAP = 65536,
    DRAWNSIGNS_DIGEST_SKIN_FIRST = 0x1F3FB,
    DRAWNSIGNS_DIGEST_SKIN_COUNT = 5,
    DRAWNSIGNS_DIGEST_PLAIN_BIT = 0x10,
    DRAWNSIGNS_DIGEST_DIFF_BIT = 0x20,
    DRAWNSIGNS_DIGEST_POS_MASK = 0x0F,
    DRAWNSIGNS_DIGEST_JOINER = 0x200D
};

static char drawnsigns_digest_buf[DRAWNSIGNS_DIGEST_CAP];

static const uint8_t drawnsigns_digest_expected[SHA256_BYTES] = {
    0x9A, 0x11, 0x54, 0xAB, 0xAD, 0xC9, 0x70, 0x53,
    0xE0, 0x4D, 0x42, 0xB8, 0x7D, 0x45, 0xEC, 0x0C,
    0xD1, 0xE3, 0x05, 0xEB, 0xD1, 0xF6, 0xE2, 0x7B,
    0x2C, 0xD4, 0xD4, 0x3A, 0xE7, 0xC3, 0x04, 0x5E,
};

static const char *const drawnsigns_digest_tag_flags[] = {
    "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f",
    "\U0001f3f4\U000e0067\U000e0062\U000e0073\U000e0063\U000e0074\U000e007f",
    "\U0001f3f4\U000e0067\U000e0062\U000e0077\U000e006c\U000e0073\U000e007f",
};

static void drawnsigns_digest_put_utf8(core_buf_t *out, uint32_t point) {
    if (point < 0x80) {
        core_buf_put_char(out, (char)point);
    } else if (point < 0x800) {
        core_buf_put_char(out, (char)(unsigned char)(0xC0 | (point >> 6)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | (point & 0x3F)));
    } else if (point < 0x10000) {
        core_buf_put_char(out, (char)(unsigned char)(0xE0 | (point >> 12)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | ((point >> 6) & 0x3F)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | (point & 0x3F)));
    } else {
        core_buf_put_char(out, (char)(unsigned char)(0xF0 | (point >> 18)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | ((point >> 12) & 0x3F)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | ((point >> 6) & 0x3F)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | (point & 0x3F)));
    }
}

static void drawnsigns_digest_put_join(core_buf_t *out, const uint32_t *parts, uint8_t count, const uint32_t *tones) {
    for (uint8_t index = 0; index < count; index++) {
        if (index > 0) drawnsigns_digest_put_utf8(out, DRAWNSIGNS_DIGEST_JOINER);
        drawnsigns_digest_put_utf8(out, parts[index]);
        if (tones != NULL && tones[index] != 0) drawnsigns_digest_put_utf8(out, tones[index]);
    }
    core_buf_put_char(out, '\n');
}

static void drawnsigns_digest_add_join_one(core_buf_t *out, const uint32_t *parts, uint8_t count, uint8_t slot) {
    for (uint32_t tone = 0; tone < DRAWNSIGNS_DIGEST_SKIN_COUNT; tone++) {
        uint32_t tones[DRAWNSIGNS_JOIN_PARTS_MAX] = {0};
        tones[slot] = DRAWNSIGNS_DIGEST_SKIN_FIRST + tone;
        drawnsigns_digest_put_join(out, parts, count, tones);
    }
}

static void drawnsigns_digest_find_slots(uint8_t count, uint8_t mask, uint8_t *slots, uint8_t *slot_count) {
    uint8_t found = 0;
    for (uint8_t bit = 0; bit < count; bit++) {
        if ((mask & (1U << bit)) == 0) continue;
        if (found < 2) slots[found] = bit;
        found++;
    }
    *slot_count = found;
}

static void drawnsigns_digest_add_join_two(core_buf_t *out, const uint32_t *parts, uint8_t count, uint8_t flags) {
    uint8_t slots[2] = {0};
    uint8_t slot_count = 0;
    drawnsigns_digest_find_slots(count, flags & DRAWNSIGNS_DIGEST_POS_MASK, slots, &slot_count);
    for (uint32_t one = 0; one < DRAWNSIGNS_DIGEST_SKIN_COUNT; one++) {
        for (uint32_t two = 0; two < DRAWNSIGNS_DIGEST_SKIN_COUNT; two++) {
            if ((flags & DRAWNSIGNS_DIGEST_DIFF_BIT) != 0 && one == two) continue;
            uint32_t tones[DRAWNSIGNS_JOIN_PARTS_MAX] = {0};
            tones[slots[0]] = DRAWNSIGNS_DIGEST_SKIN_FIRST + one;
            tones[slots[1]] = DRAWNSIGNS_DIGEST_SKIN_FIRST + two;
            drawnsigns_digest_put_join(out, parts, count, tones);
        }
    }
}

static void drawnsigns_digest_add_join_row(core_buf_t *out, const uint32_t *parts, uint8_t count, uint8_t flags) {
    uint8_t slots[2] = {0};
    uint8_t slot_count = 0;
    if ((flags & DRAWNSIGNS_DIGEST_PLAIN_BIT) != 0) drawnsigns_digest_put_join(out, parts, count, NULL);
    drawnsigns_digest_find_slots(count, flags & DRAWNSIGNS_DIGEST_POS_MASK, slots, &slot_count);
    if (slot_count == 1) drawnsigns_digest_add_join_one(out, parts, count, slots[0]);
    if (slot_count == 2) drawnsigns_digest_add_join_two(out, parts, count, flags);
}

static void drawnsigns_digest_add_singles_and_toned(core_buf_t *out) {
    uint32_t point = 0;
    for (uint32_t index = 0; drawnsigns_kit_table_single_at(index, &point); index++) {
        drawnsigns_digest_put_utf8(out, point);
        core_buf_put_char(out, '\n');
    }
    for (uint32_t index = 0; drawnsigns_kit_table_toned_at(index, &point); index++) {
        for (uint32_t tone = 0; tone < DRAWNSIGNS_DIGEST_SKIN_COUNT; tone++) {
            drawnsigns_digest_put_utf8(out, point);
            drawnsigns_digest_put_utf8(out, DRAWNSIGNS_DIGEST_SKIN_FIRST + tone);
            core_buf_put_char(out, '\n');
        }
    }
}

static void drawnsigns_digest_add_flags_and_joins(core_buf_t *out) {
    uint32_t first = 0;
    uint32_t second = 0;
    uint32_t parts[DRAWNSIGNS_JOIN_PARTS_MAX] = {0};
    uint8_t count = 0;
    uint8_t flags = 0;
    for (uint32_t index = 0; drawnsigns_kit_table_flag_at(index, &first, &second); index++) {
        drawnsigns_digest_put_utf8(out, first);
        drawnsigns_digest_put_utf8(out, second);
        core_buf_put_char(out, '\n');
    }
    for (uint32_t index = 0; drawnsigns_kit_table_join_at(index, parts, &count, &flags); index++) {
        drawnsigns_digest_add_join_row(out, parts, count, flags);
    }
    for (size_t index = 0; index < sizeof drawnsigns_digest_tag_flags / sizeof drawnsigns_digest_tag_flags[0]; index++) {
        core_buf_put_str(out, core_str_from_cstr(drawnsigns_digest_tag_flags[index]));
        core_buf_put_char(out, '\n');
    }
}

static void drawnsigns_digest_test_whole_table_sha256(ctest_t *test) {
    core_buf_t out;
    uint8_t actual[SHA256_BYTES] = {0};
    CHECK(test, core_buf_init(&out, drawnsigns_digest_buf, sizeof drawnsigns_digest_buf));
    drawnsigns_digest_add_singles_and_toned(&out);
    drawnsigns_digest_add_flags_and_joins(&out);
    CHECK(test, !core_buf_overflow(&out));
    CHECK_EQ_U64(test, core_buf_len(&out), 40609);
    CHECK(test, sha256_of(core_buf_str(&out).ptr, core_buf_len(&out), actual));
    CHECK_EQ_MEM(test, actual, SHA256_BYTES, drawnsigns_digest_expected, SHA256_BYTES);
}

CTEST_SUITE(
    "drawnsigns_digest",
    {"whole_table_sha256", drawnsigns_digest_test_whole_table_sha256}
)
