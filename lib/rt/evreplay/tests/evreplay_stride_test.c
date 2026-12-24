#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_host.h"

enum {
    MIDDLE = APP_PAD_BYTES / 2,
    STRAY = 0x5A,
    NEVER = 0,
    FIRST_KEY = 3,
    BLOB_KEY = 9,
    AMOUNT = 25,
    BATCH = 64,
    ONE_STEP = 1,
    BIG_GROUP = 64,
    STRETCH_GROUPS = 16,
    SEQ_AT = 24
};

typedef struct strays {
    uint32_t write;
    uint32_t undo;
    uint32_t calls;
    bool step_mode;
} strays;

typedef struct plan_of_file {
    uint32_t group_steps;
    uint32_t blobs;
    uint32_t owner_after;
    uint16_t owner_mode;
} plan_of_file;

static strays plan;

static const unsigned char *straying_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    bool step_mode = kit_replayed()->config.check_steps;
    if (step_mode != plan.step_mode) plan.calls = 0;
    plan.step_mode = step_mode;
    plan.calls++;
    if (plan.calls == plan.write || plan.calls == plan.undo) app_pad()[MIDDLE] ^= STRAY;
    return kit_blob_window(context, hash, bytes);
}

static bool pushed(const plan_of_file *file, uint32_t index) {
    kit_ask blob = kit_blob_ask(BLOB_KEY);
    kit_ask owner = kit_ask_of(FIRST_KEY, AMOUNT, file->owner_mode);
    if (!host_push(&blob)) return false;
    if (index + 1u == file->owner_after && !host_push(&owner)) return false;
    return (index + 1u) % BATCH != 0 || host_run_idle();
}

static bool written(const plan_of_file *file) {
    host_setup setup = kit_setup(&replay_app_padded);
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    setup.group_steps = file->group_steps;
    for (uint32_t index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index + 1u);
    if (!replay_kit_start() || !host_open(&setup)) return false;
    for (uint32_t index = 0; index < file->blobs; index++) {
        if (!pushed(file, index)) return false;
    }
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static evreplay_rc replayed(bool steps, uint32_t write, uint32_t undo, evreplay_report *report) {
    evreplay_config config = evreplay_kit_config(&replay_app_padded);
    config.blobs = straying_window;
    config.blob_context = kit_blob_bytes();
    config.check_steps = steps;
    plan = (strays){.write = write, .undo = undo, .calls = 0, .step_mode = steps};
    return replay_kit_replay(&config, report);
}

static void ends_as_step_mode_does(ctest_t *test, uint32_t write, uint32_t undo) {
    static evreplay_report steps;
    static evreplay_report groups;
    CHECK_EQ_I64(test, replayed(true, write, undo, &steps), EVREPLAY_DIFFERENT);
    CHECK_EQ_I64(test, replayed(false, write, undo, &groups), EVREPLAY_DIFFERENT);
    CHECK(test, kit_replayed()->reran);
    CHECK_EQ_U64(test, groups.offset, steps.offset);
    CHECK_EQ_U64(test, groups.step_seq, steps.step_seq);
    CHECK_EQ_U64(test, groups.system, steps.system);
}

static void t_a_stray_write_that_stays_is_different(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 8, NEVER, ASK_FORWARD};
    CHECK(test, written(&file));
    ends_as_step_mode_does(test, 2, NEVER);
}

static void t_a_stray_write_the_owner_overwrites_is_different(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 48, 24, ASK_FORWARD};
    CHECK(test, written(&file));
    ends_as_step_mode_does(test, 2, NEVER);
}

static void t_a_stray_write_undone_a_stride_later_is_different(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 48, NEVER, ASK_FORWARD};
    CHECK(test, written(&file));
    for (uint32_t write = 2; write < 2u + STRETCH_GROUPS; write++) {
        ends_as_step_mode_does(test, write, write + STRETCH_GROUPS);
    }
}

static void t_a_stray_write_in_a_state_later_refolded_is_different(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 8, 4, ASK_REFUSE_THERE};
    CHECK(test, written(&file));
    ends_as_step_mode_does(test, 2, NEVER);
}

static void t_a_stray_write_undone_many_bytes_later_is_different(ctest_t *test) {
    static const plan_of_file file = {BIG_GROUP, 520, NEVER, ASK_FORWARD};
    CHECK(test, written(&file));
    CHECK(test, replay_kit_file_size() > 65536u);
    ends_as_step_mode_does(test, 2, 500);
}

static bool damaged(uint32_t nth, bool sealed) {
    rawfile_record record;
    if (!kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_REPLY, nth}, &record)) return false;
    if (sealed) return kit_seal_change(record.offset + SEQ_AT, STRAY);
    return kit_raw_change(record.offset + SEQ_AT, STRAY);
}

static void t_a_stray_write_before_a_damaged_record_is_named(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 8, NEVER, ASK_FORWARD};
    CHECK(test, written(&file));
    CHECK(test, damaged(6, false));
    ends_as_step_mode_does(test, 2, NEVER);
}

static void t_a_stray_write_before_a_wrong_record_is_named(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 8, NEVER, ASK_FORWARD};
    CHECK(test, written(&file));
    CHECK(test, damaged(6, true));
    ends_as_step_mode_does(test, 2, NEVER);
}

static void t_a_damaged_record_alone_is_reported_without_a_rerun(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 8, NEVER, ASK_FORWARD};
    static evreplay_report report;
    CHECK(test, written(&file));
    CHECK(test, damaged(6, false));
    CHECK_EQ_I64(test, replayed(false, NEVER, NEVER, &report), EVREPLAY_CORRUPT);
    CHECK(test, !kit_replayed()->reran);
}

static void t_a_stray_write_undone_between_two_sums_is_not_seen(ctest_t *test) {
    static const plan_of_file file = {ONE_STEP, 8, NEVER, ASK_FORWARD};
    static evreplay_report report;
    CHECK(test, written(&file));
    CHECK_EQ_I64(test, replayed(true, 2, 4, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_I64(test, replayed(false, 2, 4, &report), EVREPLAY_SAME);
}

CTEST_SUITE("evreplay_stride", {"a_stray_write_that_stays", t_a_stray_write_that_stays_is_different},
            {"one_the_owner_overwrites", t_a_stray_write_the_owner_overwrites_is_different},
            {"one_undone_a_stride_later", t_a_stray_write_undone_a_stride_later_is_different},
            {"one_in_a_state_later_refolded", t_a_stray_write_in_a_state_later_refolded_is_different},
            {"one_undone_many_bytes_later", t_a_stray_write_undone_many_bytes_later_is_different},
            {"one_before_a_damaged_record", t_a_stray_write_before_a_damaged_record_is_named},
            {"one_before_a_wrong_record", t_a_stray_write_before_a_wrong_record_is_named},
            {"a_damaged_record_alone", t_a_damaged_record_alone_is_reported_without_a_rerun},
            {"one_undone_between_two_sums", t_a_stray_write_undone_between_two_sums_is_not_seen})
