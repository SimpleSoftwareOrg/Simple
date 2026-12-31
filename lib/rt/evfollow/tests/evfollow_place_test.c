#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evfollow/tests/evfollow_kit.h"

enum {
    ONE_BIG_LEN = 112,
    TWO_SMALL_LEN = 32,
    HEADER_GROUP_MAX_AT = 16,
    HEADER_GROUP_MAX_HIGH_AT = 18,
    HEADER_FRAME_AT = 20,
    HEADER_VALUE_AT = 24,
    HEADER_ZERO_AT = 32,
    HEADER_CRC_AT = 60,
    SAME_GROUP_END = RAWFILE_HEADER_BYTES + EVFOLLOW_KIT_EVENT_BYTES + RAWFILE_COMMIT_BYTES + 200
};

static rawfile g_writer;
static rawfile_guard g_guard;
static evfollow g_reader;
static evfollow_kit_list g_list;

static evfollow_rc read_all_groups(const evfollow_place *stop, uint64_t *groups) {
    g_list.count = 0;
    return evfollow_read(&g_reader, stop, evfollow_kit_visit(&g_list), groups);
}

static uint64_t follow_two_groups(ctest_t *test, evfollow_place places[2]) {
    uint64_t first_end;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(1));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    first_end = rawfile_synced_end(&g_writer);
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    places[0] = evfollow_at(&g_reader);
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, 1, ONE_BIG_LEN));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    places[1] = evfollow_at(&g_reader);
    CHECK_EQ_U64(test, places[1].offset, SAME_GROUP_END);
    return first_end;
}

static void check_replacement(ctest_t *test, uint64_t first_seq, uint32_t count, uint32_t length) {
    evfollow_place places[2];
    uint64_t groups = 0;
    uint64_t first_end = follow_two_groups(test, places);
    CHECK(test, evfollow_kit_truncate(first_end));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, first_seq, count, length));
    CHECK_EQ_U64(test, evfollow_kit_size(), SAME_GROUP_END);
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_TAKEN_BACK);
    CHECK_EQ_U64(test, groups, 0);
    CHECK(test, !evfollow_kit_open_reader(&g_reader, &places[1]));
    CHECK(test, evfollow_kit_open_reader(&g_reader, &places[0]));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, g_list.count, count);
    CHECK_EQ_U64(test, g_list.items[0].seq, first_seq);
    CHECK(test, evfollow_at(&g_reader).crc != places[1].crc);
    CHECK(test, evfollow_kit_truncate(first_end));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_TAKEN_BACK);
}

static void t_a_group_that_was_taken_back_is_said(ctest_t *test) {
    check_replacement(test, 2, 2, TWO_SMALL_LEN);
    check_replacement(test, 900, 1, ONE_BIG_LEN);
}

static void t_the_same_group_written_again_is_no_change(ctest_t *test) {
    evfollow_place places[2];
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_truncate(follow_two_groups(test, places)));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, 1, ONE_BIG_LEN));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 3, 1, ONE_BIG_LEN));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, g_list.items[0].seq, 3);
}

static void record_three_places(ctest_t *test, evfollow_place places[4]) {
    uint64_t groups = 0;
    uint32_t index;
    CHECK(test, evfollow_kit_start(2));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    places[0] = evfollow_at(&g_reader);
    for (index = 1; index <= 3; index++) {
        CHECK(test, evfollow_kit_commit_events(&g_writer, index, 1, EVFOLLOW_KIT_PAYLOAD));
        CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
        places[index] = evfollow_at(&g_reader);
    }
}

static void t_it_stops_at_a_named_place(ctest_t *test) {
    evfollow_place places[4];
    evfollow_place bad;
    uint64_t groups = 0;
    record_three_places(test, places);
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(&places[0], &groups), EVFOLLOW_STOPPED);
    CHECK_EQ_U64(test, groups, 0);
    CHECK_EQ_U64(test, read_all_groups(&places[2], &groups), EVFOLLOW_STOPPED);
    CHECK_EQ_U64(test, groups, 2);
    CHECK_EQ_U64(test, evfollow_at(&g_reader).offset, places[2].offset);
    CHECK_EQ_U64(test, evfollow_at(&g_reader).group, places[2].group);
    CHECK_EQ_U64(test, evfollow_at(&g_reader).crc, places[2].crc);
    CHECK_EQ_U64(test, read_all_groups(&places[1], &groups), EVFOLLOW_PLACE);
    bad = places[1];
    bad.group = places[3].group;
    CHECK_EQ_U64(test, read_all_groups(&bad, &groups), EVFOLLOW_PLACE);
    bad = places[3];
    bad.crc ^= 1u;
    CHECK_EQ_U64(test, read_all_groups(&bad, &groups), EVFOLLOW_PLACE);
    CHECK_EQ_U64(test, g_list.count, 0);
    bad = places[3];
    bad.offset -= 8;
    CHECK_EQ_U64(test, read_all_groups(&bad, &groups), EVFOLLOW_PLACE);
}

static void check_bad_from_places(ctest_t *test, evfollow_args *args, const evfollow_place *saved) {
    evfollow_place bad = *saved;
    bad.crc ^= 0x10u;
    args->from = &bad;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_PLACE);
    bad = *saved;
    bad.group += 1u;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_PLACE);
    bad = *saved;
    bad.offset = evfollow_kit_size() + 8;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_PLACE);
    bad = evfollow_start_place();
    bad.crc = 1;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_PLACE);
    bad = evfollow_start_place();
    bad.offset = 56;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_PLACE);
    bad = evfollow_start_place();
    bad.offset = 72;
    bad.group = 1;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_PLACE);
}

static void t_a_saved_place_resumes_and_bad_places_are_refused(ctest_t *test) {
    evfollow_place saved;
    evfollow_args args;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(3));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 2, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    saved = evfollow_at(&g_reader);
    evfollow_close(&g_reader);
    CHECK(test, evfollow_kit_commit_events(&g_writer, 3, 2, EVFOLLOW_KIT_PAYLOAD));
    args = (evfollow_args){evfollow_kit_port(), evfollow_kit_name(), evfollow_kit_buffer(),
                           EVFOLLOW_KIT_BUFFER_BYTES, &saved, 0};
    CHECK_EQ_U64(test, evfollow_open(&g_reader, &args), EVFOLLOW_OK);
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, g_list.count, 2);
    CHECK_EQ_U64(test, g_list.items[0].seq, 3);
    check_bad_from_places(test, &args, &saved);
}

static void check_open_arg_errors(ctest_t *test, evfollow_args *args) {
    unsigned char tiny[16];
    char long_name[EVFOLLOW_MAX_NAME_BYTES + 1];
    CHECK_EQ_U64(test, evfollow_open(NULL, args), EVFOLLOW_ARG);
    CHECK_EQ_U64(test, evfollow_open(&g_reader, NULL), EVFOLLOW_ARG);
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_MISSING);
    memset(long_name, 'a', sizeof long_name);
    args->name = (core_str_t){long_name, sizeof long_name};
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_ARG);
    args->name = evfollow_kit_name();
    args->buffer = evfollow_kit_buffer() + 1;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_ARG);
    args->buffer = evfollow_kit_buffer();
    args->buffer_bytes = EVFOLLOW_MIN_BUFFER_BYTES - 8;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_ARG);
    CHECK(test, evfollow_kit_replace_raw(tiny, sizeof tiny));
    args->buffer_bytes = EVFOLLOW_KIT_BUFFER_BYTES;
    CHECK_EQ_U64(test, evfollow_open(&g_reader, args), EVFOLLOW_CORRUPT);
}

static void t_open_and_read_report_edges_and_errors(ctest_t *test) {
    evfollow_args args;
    evfollow_kit_commit commit = {16, 1, 2, 0};
    unsigned char bad_tail[RAWFILE_COMMIT_BYTES];
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(4));
    args = (evfollow_args){evfollow_kit_port(), evfollow_kit_name(), evfollow_kit_buffer(),
                           EVFOLLOW_KIT_BUFFER_BYTES, NULL, 0};
    check_open_arg_errors(test, &args);
    CHECK(test, evfollow_kit_start(5));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 2, EVFOLLOW_KIT_PAYLOAD));
    CHECK_EQ_U64(test, evfollow_open(&g_reader, &args), EVFOLLOW_OK);
    CHECK_EQ_U64(test, evfollow_group_max(&g_reader), EVFOLLOW_KIT_GROUP_MAX);
    g_list.refuse_at = 2;
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_REFUSED);
    CHECK(test, !evfollow_is_open(&g_reader));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_CLOSED);
    g_list.refuse_at = 0;
    CHECK(test, evfollow_kit_file_value(&commit.value));
    CHECK(test, evfollow_kit_put_commit(bad_tail, &commit));
    CHECK(test, evfollow_kit_append_raw(bad_tail, sizeof bad_tail));
    CHECK_EQ_U64(test, evfollow_open(&g_reader, &args), EVFOLLOW_OK);
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_CORRUPT);
}

static void t_a_pending_named_place_waits_until_committed(ctest_t *test) {
    evfollow_place target;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(6));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    target = evfollow_at(&g_reader);
    CHECK(test, evfollow_kit_truncate(RAWFILE_HEADER_BYTES + EVFOLLOW_KIT_EVENT_BYTES + RAWFILE_COMMIT_BYTES));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(&target, &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK_EQ_U64(test, read_all_groups(&target, &groups), EVFOLLOW_STOPPED);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, g_list.items[0].seq, 2);
}

static bool put_header(uint32_t place, unsigned char change, bool sealed) {
    unsigned char header[RAWFILE_HEADER_BYTES];
    uint32_t crc;
    uint32_t index;
    if (!evfollow_kit_start(7) || !evfollow_kit_open_writer(&g_writer, &g_guard)) return false;
    if (!evfollow_kit_read_raw(0, header, sizeof header)) return false;
    header[place] ^= change;
    crc = rawfile_crc32c(header, HEADER_CRC_AT);
    for (index = 0; sealed && index < 4; index++) header[HEADER_CRC_AT + index] = (crc >> (index * 8u)) & 0xFFu;
    return evfollow_kit_replace_raw(header, sizeof header);
}

static evfollow_rc sealed_header_answer(uint32_t place) {
    if (place >= HEADER_VALUE_AT && place < HEADER_ZERO_AT) return EVFOLLOW_OK;
    if (place >= HEADER_GROUP_MAX_AT && place < HEADER_FRAME_AT && place != HEADER_GROUP_MAX_HIGH_AT) return EVFOLLOW_ARG;
    return EVFOLLOW_CORRUPT;
}

static void t_a_damaged_header_is_refused(ctest_t *test) {
    evfollow_args args;
    uint32_t place;
    for (place = 0; place < RAWFILE_HEADER_BYTES; place++) {
        CHECK(test, put_header(place, 1, false));
        args = (evfollow_args){evfollow_kit_port(), evfollow_kit_name(), evfollow_kit_buffer(),
                               EVFOLLOW_KIT_BUFFER_BYTES, NULL, 0};
        CHECK_EQ_U64(test, evfollow_open(&g_reader, &args), EVFOLLOW_CORRUPT);
        if (place >= HEADER_CRC_AT) continue;
        CHECK(test, put_header(place, 1, true));
        CHECK_EQ_U64(test, evfollow_open(&g_reader, &args), sealed_header_answer(place));
    }
}

static void t_a_file_cut_into_its_header_is_said(ctest_t *test) {
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(9));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK(test, evfollow_kit_truncate(RAWFILE_HEADER_BYTES - 1));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_TAKEN_BACK);
    CHECK(test, !evfollow_kit_open_reader(&g_reader, NULL));
}

static void t_a_tail_longer_than_a_group_is_refused(ctest_t *test) {
    uint64_t groups = 0;
    memset(evfollow_kit_group(), 0, EVFOLLOW_KIT_BUFFER_BYTES);
    CHECK(test, evfollow_kit_start(8));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_append_raw(evfollow_kit_group(), EVFOLLOW_KIT_BUFFER_BYTES));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK(test, evfollow_kit_append_raw(evfollow_kit_group(), 1));
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_CORRUPT);
}

static evfollow_rc open_after(uint64_t end) {
    const evfollow_args args = {.files = evfollow_kit_port(), .name = evfollow_kit_name(), .buffer = evfollow_kit_buffer(),
                                .buffer_bytes = EVFOLLOW_KIT_BUFFER_BYTES, .after = end};
    return evfollow_open(&g_reader, &args);
}

static void t_a_reader_begins_after_a_named_end(ctest_t *test) {
    evfollow_place places[2];
    uint64_t groups = 0;
    const uint64_t first_end = follow_two_groups(test, places);
    CHECK_EQ_U64(test, open_after(places[1].offset), EVFOLLOW_OK);
    evfollow_place found = evfollow_at(&g_reader);
    CHECK(test, found.offset == places[1].offset && found.group == places[1].group && found.crc == places[1].crc);
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 0);
    CHECK_EQ_U64(test, open_after(first_end), EVFOLLOW_OK);
    found = evfollow_at(&g_reader);
    CHECK(test, found.offset == places[0].offset && found.group == places[0].group && found.crc == places[0].crc);
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK(test, groups == 1 && g_list.count > 0);
    CHECK_EQ_U64(test, open_after(RAWFILE_HEADER_BYTES), EVFOLLOW_OK);
    CHECK_EQ_U64(test, read_all_groups(NULL, &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 2);
}

static void t_an_end_that_closes_no_group_is_refused(ctest_t *test) {
    evfollow_place places[2];
    unsigned char bytes[RAWFILE_COMMIT_BYTES] = {0};
    const uint64_t first_end = follow_two_groups(test, places);
    CHECK_EQ_U64(test, open_after(first_end + 8), EVFOLLOW_PLACE);
    CHECK(test, !evfollow_is_open(&g_reader));
    CHECK_EQ_U64(test, open_after(first_end + 1), EVFOLLOW_PLACE);
    CHECK_EQ_U64(test, open_after(places[1].offset + 8), EVFOLLOW_PLACE);
    CHECK_EQ_U64(test, open_after(RAWFILE_HEADER_BYTES + 8), EVFOLLOW_PLACE);
    CHECK(test, evfollow_kit_append_raw(bytes, sizeof bytes));
    CHECK_EQ_U64(test, open_after(places[1].offset + sizeof bytes), EVFOLLOW_PLACE);
    const evfollow_args both = {.files = evfollow_kit_port(), .name = evfollow_kit_name(), .buffer = evfollow_kit_buffer(),
                                .buffer_bytes = EVFOLLOW_KIT_BUFFER_BYTES, .from = &places[0], .after = first_end};
    CHECK_EQ_U64(test, evfollow_open(&g_reader, &both), EVFOLLOW_ARG);
}

CTEST_SUITE("evfollow_place",
            {"a_reader_begins_after_a_named_end", t_a_reader_begins_after_a_named_end},
            {"an_end_that_closes_no_group_is_refused", t_an_end_that_closes_no_group_is_refused},
            {"a_group_that_was_taken_back_is_said", t_a_group_that_was_taken_back_is_said},
            {"the_same_group_written_again_is_no_change", t_the_same_group_written_again_is_no_change},
            {"a_damaged_header_is_refused", t_a_damaged_header_is_refused},
            {"a_tail_longer_than_a_group_is_refused", t_a_tail_longer_than_a_group_is_refused},
            {"a_file_cut_into_its_header_is_said", t_a_file_cut_into_its_header_is_said},
            {"it_stops_at_a_named_place", t_it_stops_at_a_named_place},
            {"a_saved_place_resumes_and_bad_places_are_refused", t_a_saved_place_resumes_and_bad_places_are_refused},
            {"open_and_read_report_edges_and_errors", t_open_and_read_report_edges_and_errors},
            {"a_pending_named_place_waits_until_committed", t_a_pending_named_place_waits_until_committed})
