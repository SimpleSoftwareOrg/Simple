#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evfollow/tests/evfollow_kit.h"

enum {
    MATCH_FILES = 1000,
    MATCH_LONG_EACH = 8,
    MATCH_LONG_PAYLOAD = 12000,
    MATCH_WINDOW_BYTES = EVFOLLOW_KIT_BUFFER_BYTES,
    MATCH_MAX_IMAGE = 30 * MATCH_WINDOW_BYTES
};

static rawfile g_writer;
static rawfile_guard g_guard;
static uint32_t g_long_files;
static evfollow g_reader;
static evfollow_kit_list g_open_list;
static evfollow_kit_list g_follow_list;
static unsigned char g_image[MATCH_MAX_IMAGE];
static uint64_t g_state;

static uint32_t next_number(void) {
    g_state = g_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)(g_state >> 32);
}

static uint32_t build_body(unsigned char *where, uint32_t room, rawfile_type type) {
    unsigned char body[48];
    uint32_t length = next_number() % (uint32_t)sizeof body;
    uint32_t index;
    ev_bytes bytes = {body, length, 0};
    for (index = 0; index < length; index++) body[index] = (unsigned char)next_number();
    return rawfile_put_body(where, room, type, bytes);
}

static uint32_t build_record(unsigned char *where, uint32_t room, uint64_t seq, uint32_t payload_most) {
    rawfile_origin origin = {EVFOLLOW_KIT_SYSTEM, seq, RAWFILE_HEADER_BYTES, 0};
    uint32_t pick = next_number() % 5u;
    if (pick == 0) return build_body(where, room, RAWFILE_OPEN);
    if (pick == 1) return build_body(where, room, RAWFILE_IMPORT);
    if (pick == 2) return evfollow_kit_put_received(where, room, &origin, next_number() % payload_most);
    return evfollow_kit_put_event(where, room, seq, next_number() % payload_most);
}

static bool write_random_group(uint64_t *seq, uint32_t payload_most) {
    uint32_t records = 1u + next_number() % 5u;
    uint32_t used = 0;
    uint32_t index;
    for (index = 0; index < records; index++) {
        uint32_t made = build_record(evfollow_kit_group() + used, EVFOLLOW_KIT_BUFFER_BYTES - used, *seq, payload_most);
        if (made == 0) return false;
        used += made;
        *seq += 1u;
    }
    return rawfile_commit(&g_writer, evfollow_kit_group(), used, EVFOLLOW_KIT_BUFFER_BYTES) == RAWFILE_OK;
}

static bool write_random_groups(uint32_t seed) {
    bool large = seed % MATCH_LONG_EACH == 0;
    uint32_t groups = large ? 20u + next_number() % 12u : 1u + next_number() % 6u;
    uint32_t index;
    uint64_t seq = 1;
    if (!evfollow_kit_start(seed) || !evfollow_kit_open_writer(&g_writer, &g_guard)) return false;
    for (index = 0; index < groups; index++) {
        if (!write_random_group(&seq, large ? MATCH_LONG_PAYLOAD : 64u)) return false;
    }
    if (rawfile_synced_end(&g_writer) > 2u * MATCH_WINDOW_BYTES) g_long_files++;
    return true;
}

static bool perturb_random_file(uint32_t mode) {
    uint64_t size = evfollow_kit_size();
    uint32_t span;
    if (size > sizeof g_image || !evfollow_kit_read_raw(0, g_image, (uint32_t)size)) return false;
    if (size <= RAWFILE_HEADER_BYTES + 1u) return true;
    span = (uint32_t)(size - RAWFILE_HEADER_BYTES);
    if (mode == 1) return evfollow_kit_truncate(size - (1u + next_number() % span));
    if (mode == 2) {
        g_image[RAWFILE_HEADER_BYTES + next_number() % span] ^= 0x01u;
        return evfollow_kit_replace_raw(g_image, (uint32_t)size);
    }
    if (mode == 3) {
        uint32_t extra = 1u + next_number() % 80u;
        return evfollow_kit_append_raw(g_image + RAWFILE_HEADER_BYTES, extra < span ? extra : 16u);
    }
    return true;
}

static bool build_random_file(uint32_t seed) {
    if (!write_random_groups(seed)) return false;
    return perturb_random_file(next_number() % 5u);
}

static void check_one_file(ctest_t *test, uint32_t index) {
    rawfile_opened opened;
    rawfile_rc open_result;
    evfollow_rc follow_result;
    uint64_t groups = 0;
    CHECK(test, build_random_file(1000u + index));
    memset(&g_open_list, 0, sizeof g_open_list);
    open_result = evfollow_kit_read_whole(evfollow_kit_visit(&g_open_list), &opened);
    memset(&g_follow_list, 0, sizeof g_follow_list);
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    follow_result = evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_follow_list), &groups);
    if (open_result == RAWFILE_OK) {
        CHECK_EQ_U64(test, follow_result, EVFOLLOW_NONE);
        CHECK_EQ_U64(test, groups, opened.groups);
    } else {
        CHECK_EQ_U64(test, open_result, RAWFILE_CORRUPT);
        CHECK_EQ_U64(test, follow_result, EVFOLLOW_CORRUPT);
    }
    CHECK_EQ_U64(test, evfollow_at(&g_reader).offset, opened.end);
    CHECK(test, evfollow_kit_same_lists(&g_open_list, &g_follow_list));
}

static void t_the_reader_ends_where_a_new_open_ends(ctest_t *test) {
    uint32_t index;
    g_state = 0x123456789ABCDEF0ULL;
    for (index = 0; index < MATCH_FILES; index++) check_one_file(test, index);
    CHECK(test, g_long_files >= 100);
}

CTEST_SUITE("evfollow_match",
            {"the_reader_ends_where_a_new_open_ends", t_the_reader_ends_where_a_new_open_ends})
