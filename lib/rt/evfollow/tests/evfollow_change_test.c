#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evfollow/tests/evfollow_kit.h"
#include "lib/sim/stepdisk/stepdisk.h"

enum { CHANGE_LARGE = 40000, CHANGE_SMALL = 104, CHANGE_READS = 5, CHANGE_MOMENTS_MOST = 100, CHANGE_LATER = 9, SHORT_SEQ = 900, OTHER_SEQ = 901 };

static stepdisk g_disk;
static rawfile g_writer;
static rawfile_guard g_guard;
static evfollow g_reader;
static evfollow_kit_list g_list;
static evfollow_kit_list g_stored;
static _Alignas(8) unsigned char g_open_group[CHANGE_LARGE + EVFOLLOW_KIT_EVENT_BYTES];
static uint32_t g_open_bytes;
static uint64_t g_first_end;
static uint32_t g_taken_back;
static uint32_t g_second_swaps;
static uint64_t g_groups;
static evfollow_rc g_between;
static bool g_swapped;
static bool g_fired;
static uint32_t g_later;
static bool g_grow_again;
static bool g_good;

static void start_on_disk(ctest_t *test, uint32_t length) {
    CHECK(test, evfollow_kit_start(1));
    CHECK(test, stepdisk_open(&g_disk));
    evfollow_kit_use(stepdisk_port(&g_disk));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, length));
    g_first_end = rawfile_synced_end(&g_writer);
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    memset(&g_list, 0, sizeof g_list);
    g_good = true;
    g_swapped = false;
    g_fired = false;
}

static bool write_other_second(uint64_t seq) {
    if (!evfollow_kit_truncate(g_first_end) || !evfollow_kit_open_writer(&g_writer, &g_guard)) return false;
    return evfollow_kit_commit_events(&g_writer, seq, 1, CHANGE_SMALL);
}

static void swap_for_short(void) {
    g_fired = true;
    g_good = write_other_second(SHORT_SEQ) && g_good;
}

static void swap_again(void) {
    g_second_swaps++;
    g_good = write_other_second(OTHER_SEQ) && evfollow_kit_commit_events(&g_writer, 3, 1, CHANGE_SMALL) && g_good;
}

static const stepdisk_ops swap_for_short_ops = {.call = swap_for_short};
static const stepdisk_ops swap_again_ops = {.call = swap_again};

static bool visit_and_swap(void *context, const rawfile_record *record) {
    if (record->head.seq == SHORT_SEQ && !g_swapped) {
        g_swapped = true;
        if (g_later == 0) swap_again();
        else stepdisk_at_step(&g_disk, g_later, &swap_again_ops);
    }
    return evfollow_kit_record(context, record);
}

static const evfollow_visit_ops change_visit_ops = {.call = visit_and_swap};

static bool follow_changes(void) {
    evfollow_visit visit = {&change_visit_ops, &g_list};
    uint32_t turn;
    for (turn = 0; turn < CHANGE_READS; turn++) {
        evfollow_rc result = evfollow_read(&g_reader, NULL, visit, NULL);
        if (result == EVFOLLOW_TAKEN_BACK) {
            g_taken_back++;
            memset(&g_list, 0, sizeof g_list);
            if (!evfollow_kit_open_reader(&g_reader, NULL)) return false;
        } else if (result != EVFOLLOW_NONE) return false;
    }
    return g_good;
}

static bool list_is_the_file(void) {
    rawfile_opened opened;
    memset(&g_stored, 0, sizeof g_stored);
    if (evfollow_kit_read_whole(evfollow_kit_visit(&g_stored), &opened) != RAWFILE_OK) return false;
    return evfollow_kit_same_lists(&g_list, &g_stored);
}

static bool replace_at_moment(ctest_t *test, uint32_t moment) {
    start_on_disk(test, CHANGE_LARGE);
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, 1, CHANGE_LARGE));
    stepdisk_at_step(&g_disk, moment, &swap_for_short_ops);
    CHECK(test, follow_changes());
    stepdisk_at_step(&g_disk, 0, NULL);
    CHECK(test, follow_changes() && list_is_the_file());
    CHECK(test, stepdisk_close(&g_disk));
    return g_fired;
}

static void t_a_group_replaced_at_any_moment_is_said(ctest_t *test) {
    for (g_later = 0; g_later <= CHANGE_LATER; g_later++) {
        uint32_t moment = 1;
        g_taken_back = 0;
        g_second_swaps = 0;
        while (moment < CHANGE_MOMENTS_MOST && replace_at_moment(test, moment)) moment++;
        CHECK(test, moment > 20 && moment < CHANGE_MOMENTS_MOST);
        CHECK(test, g_taken_back > 0 && g_second_swaps > 0);
    }
}

static void grow_open_group(void) {
    g_good = evfollow_kit_append_raw(g_open_group, g_open_bytes) && g_good;
}

static const stepdisk_ops grow_open_group_ops = {.call = grow_open_group};

static void cut_open_group(void) {
    g_good = evfollow_kit_truncate(g_first_end) && g_good;
    if (g_grow_again) stepdisk_at_step(&g_disk, 1, &grow_open_group_ops);
}

static const stepdisk_ops cut_open_group_ops = {.call = cut_open_group};

static bool cut_at_moment(ctest_t *test, uint32_t moment) {
    bool waits;
    uint32_t taken_before = g_taken_back;
    start_on_disk(test, CHANGE_SMALL);
    grow_open_group();
    stepdisk_at_step(&g_disk, moment, &cut_open_group_ops);
    CHECK(test, follow_changes());
    waits = stepdisk_waits(&g_disk);
    stepdisk_at_step(&g_disk, 0, NULL);
    CHECK_EQ_U64(test, g_taken_back, taken_before);
    CHECK_EQ_U64(test, g_list.count, 1);
    CHECK(test, evfollow_kit_truncate(g_first_end));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, 1, CHANGE_SMALL));
    CHECK(test, follow_changes() && list_is_the_file());
    CHECK_EQ_U64(test, g_list.count, 2);
    CHECK(test, stepdisk_close(&g_disk));
    return waits;
}

static void t_an_open_group_cut_at_any_moment_does_not_disturb(ctest_t *test) {
    uint32_t moment;
    uint32_t again;
    g_open_bytes = evfollow_kit_put_event(g_open_group, sizeof g_open_group, 2, CHANGE_LARGE);
    CHECK(test, g_open_bytes > CHANGE_LARGE);
    for (again = 0; again < 2; again++) {
        g_grow_again = again == 1;
        moment = 1;
        while (moment < CHANGE_MOMENTS_MOST && !cut_at_moment(test, moment)) moment++;
        CHECK(test, moment > 10 && moment < CHANGE_MOMENTS_MOST);
    }
}

static void read_between(void) {
    g_between = evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &g_groups);
}

static const stepdisk_ops read_between_ops = {.call = read_between};

static void t_a_group_whose_last_sync_failed_is_said(ctest_t *test) {
    evfollow_place after_first;
    start_on_disk(test, CHANGE_SMALL);
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), NULL), EVFOLLOW_NONE);
    after_first = evfollow_at(&g_reader);
    stepdisk_fail_sync(&g_disk, 2, &read_between_ops);
    CHECK(test, !evfollow_kit_commit_events(&g_writer, 2, 1, CHANGE_SMALL));
    CHECK_EQ_U64(test, g_between, EVFOLLOW_NONE);
    CHECK_EQ_U64(test, g_groups, 1);
    CHECK_EQ_U64(test, g_list.items[1].seq, 2);
    CHECK_EQ_U64(test, evfollow_kit_size(), g_first_end);
    CHECK(test, write_other_second(OTHER_SEQ));
    CHECK_EQ_U64(test, evfollow_kit_size(), evfollow_at(&g_reader).offset);
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &g_groups), EVFOLLOW_TAKEN_BACK);
    CHECK_EQ_U64(test, g_list.count, 2);
    CHECK(test, evfollow_kit_open_reader(&g_reader, &after_first));
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &g_groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, g_list.items[2].seq, OTHER_SEQ);
    CHECK(test, stepdisk_close(&g_disk));
}

static void t_a_disk_that_does_not_read_is_said(ctest_t *test) {
    start_on_disk(test, CHANGE_SMALL);
    stepdisk_say_longer(&g_disk, RAWFILE_COMMIT_BYTES);
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &g_groups), EVFOLLOW_IO);
    CHECK_EQ_U64(test, g_list.count, 0);
    stepdisk_say_longer(&g_disk, 0);
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &g_groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, g_groups, 1);
    CHECK(test, stepdisk_close(&g_disk));
}

CTEST_SUITE("evfollow_change",
            {"a_group_replaced_at_any_moment_is_said", t_a_group_replaced_at_any_moment_is_said},
            {"an_open_group_cut_at_any_moment_does_not_disturb", t_an_open_group_cut_at_any_moment_does_not_disturb},
            {"a_group_whose_last_sync_failed_is_said", t_a_group_whose_last_sync_failed_is_said},
            {"a_disk_that_does_not_read_is_said", t_a_disk_that_does_not_read_is_said})
