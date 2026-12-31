#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_new.h"
#include "tools/bench/phase3/phase3_record.h"
#include "tools/bench/phase3/small_prev_raw.h"
#include "tools/bench/phase3/small_prev_state.h"

enum {
    PREV_RECORDS = 4959,
    PREV_FOLDED = 4958,
    PREFIX_BYTES = 260000,
    LINE_BYTES = 256,
    STATE_BYTES = 32768,
    DAMAGE_AT = 20000,
    COPY_BYTES = PHASE3_RECORD_BYTES
};

static phase3_replay_room room;
static char copy_room[COPY_BYTES];
static char line_room[LINE_BYTES];
static char state_room[STATE_BYTES];

static core_str_t small_file(void) {
    return phase3_record();
}

static core_str_t printed(void) {
    core_buf_t out;
    if (!core_buf_init(&out, line_room, sizeof line_room) || !phase3_replay_print(&room, &out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static core_str_t previous_file(void) {
    return (core_str_t){(const char *)phase3_small_prev_raw, phase3_small_prev_raw_len};
}

static core_str_t small_prefix(void) {
    return (core_str_t){small_file().ptr, PREFIX_BYTES};
}

static uint64_t folded_records(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, 1));
    return room.records;
}

static const char *verdict(void) {
    static char text[64];
    core_buf_t out;
    if (!core_buf_init(&out, text, sizeof text)) return "no room";
    if (room.result == (int)EVREPLAY_SAME) return "same";
    core_buf_put_str(&out, core_str_from_cstr(room.result == (int)EVREPLAY_DIFFERENT ? "different at record " : "refused at record "));
    core_buf_put_u64(&out, room.records);
    core_buf_put_char(&out, '\0');
    return text;
}

static void t_a_verifying_replay_of_a_club_file_is_same(ctest_t *test) {
    (void)phase3_replay_run(&room, small_file(), PHASE3_VERIFY, 1);
    CHECK_EQ_STR(test, verdict(), "same");
    CHECK_EQ_U64(test, room.bytes, small_file().len);
    CHECK(test, core_str_starts_with(printed(), core_str_from_cstr("replay verify rounds 1 bytes ")));
}

static void t_a_verifying_replay_of_a_cut_file_is_same(ctest_t *test) {
    uint64_t cut;
    CHECK(test, PREFIX_BYTES < small_file().len);
    (void)phase3_replay_run(&room, small_prefix(), PHASE3_VERIFY, 1);
    CHECK_EQ_STR(test, verdict(), "same");
    cut = room.records;
    CHECK(test, cut > 0u && cut < folded_records(test));
}

static void t_a_fold_only_replay_reads_every_record(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, 3));
    CHECK(test, room.records > 0u);
    CHECK(test, core_str_starts_with(printed(), core_str_from_cstr("replay fold rounds 3 ")));
}

static size_t bytes_at(uint64_t offset) {
    ports_kfs_t port = simfs_port(&room.files);
    char byte = 0;
    size_t read = 0;
    if (port.ops->read_at(port.ctx, phase3_file_name(), (ports_kfs_window_t){offset, &byte, 1}, &read) != PORTS_KFS_OK) {
        return SIZE_MAX;
    }
    return read;
}

static void t_a_refold_opens_the_same_file_every_round(ctest_t *test) {
    uint64_t records = folded_records(test);
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_REFOLD, 3));
    CHECK_EQ_U64(test, room.result, EVHOST_OK);
    CHECK_EQ_U64(test, room.records + 1u, records);
    CHECK_EQ_U64(test, bytes_at(small_file().len - 1u), 1);
    CHECK_EQ_U64(test, bytes_at(small_file().len), 0);
}

static void t_the_file_of_the_previous_build_folds_same_and_refolds(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, previous_file(), PHASE3_FOLD_ONLY, 1));
    CHECK_EQ_U64(test, room.result, EVREPLAY_SAME);
    CHECK_EQ_U64(test, room.bytes, phase3_small_prev_raw_len);
    CHECK_EQ_U64(test, room.records, PREV_RECORDS);
    CHECK(test, phase3_replay_run(&room, previous_file(), PHASE3_REFOLD, 1));
    CHECK_EQ_U64(test, room.result, EVHOST_OK);
    CHECK_EQ_U64(test, room.records, PREV_FOLDED);
}

static core_str_t state_of_previous(void) {
    core_buf_t out;
    if (!phase3_replay_run(&room, previous_file(), PHASE3_FOLD_ONLY, 1) || !core_buf_init(&out, state_room, sizeof state_room) ||
        !phase3_state_print(&room, &out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static void t_the_previous_file_folds_into_the_committed_state(ctest_t *test) {
    core_str_t wanted = {(const char *)phase3_small_prev_state, phase3_small_prev_state_len};
    core_str_t got = state_of_previous();
    size_t same = 0;
    while (same < got.len && same < wanted.len && got.ptr[same] == wanted.ptr[same]) same++;
    while (same > 0u && got.ptr[same - 1u] != '\n') same--;
    CHECK_EQ_U64(test, got.len, wanted.len);
    CHECK_EQ_STR(test, same < got.len ? got.ptr + same : "", "");
}

static void t_zero_rounds_only_load_the_file(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_VERIFY, 0));
    CHECK_EQ_U64(test, room.records, 0);
    CHECK(test, core_str_starts_with(printed(), core_str_from_cstr("replay verify rounds 0 bytes ")));
}

static void t_a_damaged_file_is_refused(ctest_t *test) {
    size_t length = small_file().len;
    CHECK(test, length > DAMAGE_AT && length <= sizeof copy_room);
    memcpy(copy_room, small_file().ptr, length);
    copy_room[DAMAGE_AT] ^= 0x5A;
    CHECK(test, !phase3_replay_run(&room, (core_str_t){copy_room, length}, PHASE3_VERIFY, 1));
    CHECK(test, room.result != (int)EVREPLAY_SAME);
    CHECK(test, !phase3_replay_run(&room, (core_str_t){copy_room, length}, PHASE3_REFOLD, 1));
}

static void t_too_many_rounds_are_refused(ctest_t *test) {
    CHECK(test, !phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, PHASE3_ROUNDS_MAX + 1u));
}

CTEST_SUITE("phase3_replay",
            {"a_verifying_replay_of_a_club_file_is_same", t_a_verifying_replay_of_a_club_file_is_same},
            {"a_verifying_replay_of_a_cut_file_is_same", t_a_verifying_replay_of_a_cut_file_is_same},
            {"a_fold_only_replay_reads_every_record", t_a_fold_only_replay_reads_every_record},
            {"a_refold_opens_the_same_file_every_round", t_a_refold_opens_the_same_file_every_round},
            {"the_file_of_the_previous_build_folds_same_and_refolds",
             t_the_file_of_the_previous_build_folds_same_and_refolds},
            {"the_previous_file_folds_into_the_committed_state", t_the_previous_file_folds_into_the_committed_state},
            {"zero_rounds_only_load_the_file", t_zero_rounds_only_load_the_file},
            {"a_damaged_file_is_refused", t_a_damaged_file_is_refused},
            {"too_many_rounds_are_refused", t_too_many_rounds_are_refused})
