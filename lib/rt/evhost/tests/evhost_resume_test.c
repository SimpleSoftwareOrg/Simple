#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/beside_kit.h"
#include "lib/sim/simfs/simfs.h"

enum {
    ROUNDS = 12,
    TURNS_MOST = 200,
    ONE_GROUP = 1,
    ONE_EFFECT = 2,
    OTHER_VALUE = 30,
    SMALL_FILE = 65536,
    OTHER_BYTES = 2 * SMALL_FILE,
    OTHER_ROOM_BYTES = OTHER_BYTES + SMALL_FILE
};

static _Alignas(8) unsigned char before[SMALL_FILE];
static _Alignas(8) unsigned char after[SMALL_FILE];
static simfs_t other_files;
static const evhost_skip_kind ONE_KIND[] = {{.system = FRONT, .kind = DESK_REPLY}};

static bool same_after(beside_change change, uint32_t turns, bool *done) {
    evhost_behind behind = {.bytes = 1};
    if (!beside_start(change) || !beside_traffic(0, ROUNDS) || beside_begin() != EVHOST_OK) return false;
    for (uint32_t turn = 0; turn < turns; turn++) {
        if (evhost_beside_turn(&beside_fold, ONE_GROUP, &behind) != EVHOST_OK) return false;
    }
    *done = turns > 0 && behind.bytes == 0;
    return beside_traffic(ROUNDS, 2) && beside_switch_is_a_start();
}

static bool same_from_every_group(beside_change change) {
    bool done = false;
    uint32_t turns = 0;
    while (!done && turns < TURNS_MOST) {
        if (!same_after(change, turns, &done)) return false;
        turns++;
    }
    return done && turns > ROUNDS;
}

static void t_a_switch_from_every_group_is_a_start_with_the_same_program(ctest_t *test) {
    CHECK(test, same_from_every_group(BESIDE_SAME));
}

static void t_a_switch_from_every_group_is_a_start_with_a_changed_fold(ctest_t *test) {
    CHECK(test, same_from_every_group(BESIDE_LOUD_FOLD));
    CHECK(test, beside_states_of(BESIDE_NEW)->front.asks >= BESIDE_LOUD);
}

static void t_a_switch_from_every_group_is_a_start_with_new_kinds_and_systems(ctest_t *test) {
    CHECK(test, same_from_every_group(BESIDE_NEW_KINDS));
    CHECK(test, same_from_every_group(BESIDE_NEW_SYSTEMS));
    CHECK(test, same_from_every_group(BESIDE_FEWER_KINDS));
}

static void t_a_switch_from_every_group_is_a_start_with_new_links(ctest_t *test) {
    CHECK(test, same_from_every_group(BESIDE_NEW_LINK));
    CHECK(test, beside_states_of(BESIDE_NEW)->audit.orders > 1);
    CHECK(test, same_from_every_group(BESIDE_LATE_LINK));
    CHECK(test, same_from_every_group(BESIDE_OLD_LINK));
}

static void t_a_switch_back_to_a_program_without_a_system_is_a_start(ctest_t *test) {
    CHECK(test, same_from_every_group(BESIDE_FEWER_SYSTEMS));
    CHECK(test, beside_states_of(BESIDE_OLD)->audit.orders > 0);
}

static bool ready(void) {
    bool folded = beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS) && beside_begin() == EVHOST_OK && beside_catch_up(ONE_GROUP);
    evhost_close(&kit_host);
    return folded;
}

static bool opens_in_full(const evhost_config *config) {
    static evhost_config full;
    static evhost_report report;
    full = *config;
    full.resume = NULL;
    if (kit_open(&full, &report) != EVHOST_OK || report.resumed) return false;
    evhost_close(&kit_host);
    return true;
}

static bool refused(const evhost_config *wanted) {
    static evhost_config config;
    uint64_t size = 0;
    uint64_t left = 0;
    config = *wanted;
    config.resume = &beside_fold;
    if (!kit_read_file(before, sizeof before, &size) || kit_open(&config, NULL) != EVHOST_PLACE) return false;
    if (kit_lock_held() || beside_fold.open || !kit_read_file(after, sizeof after, &left)) return false;
    if (size != left || memcmp(before, after, size) != 0 || kit_open(&config, NULL) != EVHOST_PLACE) return false;
    return opens_in_full(&config);
}

static void t_another_wiring_or_rule_is_refused(ctest_t *test) {
    static evhost_config config;
    CHECK(test, ready());
    config = beside_config(BESIDE_OLD);
    CHECK(test, refused(&config));
    CHECK(test, ready());
    config = beside_config(BESIDE_NEW);
    config.skip_rule = EVHOST_SKIP_NONE;
    CHECK(test, refused(&config));
    CHECK(test, ready());
    config.skip_rule = EVHOST_SKIP_LISTED;
    config.skip_kinds = ONE_KIND;
    config.skip_kind_count = 1;
    CHECK(test, refused(&config));
}

static bool refused_after_a_cut(uint32_t groups) {
    static evhost_config config;
    uint64_t cut = 0;
    uint64_t size = 0;
    uint32_t count;
    if (!ready()) return false;
    count = kit_walk();
    for (uint32_t index = count; index > 0 && groups > 0; index--) {
        if (kit_records[index - 1u].group == cut) continue;
        cut = kit_records[index - 1u].group;
        groups--;
    }
    if (!kit_read_file(before, sizeof before, &size) || !kit_write_file(before, cut)) return false;
    config = beside_config(BESIDE_NEW);
    return refused(&config);
}

static void t_a_file_that_lost_its_last_groups_is_refused(ctest_t *test) {
    CHECK(test, refused_after_a_cut(1));
    CHECK(test, refused_after_a_cut(2));
    CHECK(test, refused_after_a_cut(ROUNDS));
}

static void t_another_file_is_refused(ctest_t *test) {
    static evhost_config config;
    CHECK(test, ready());
    CHECK(test, kit_write_file(before, 0));
    config = beside_config(BESIDE_NEW);
    config.resume = &beside_fold;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_CORRUPT);
    CHECK(test, ready());
    config.file_name.len--;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_PLACE);
}

static bool goes_another_way(uint64_t *size) {
    bool went = beside_start(BESIDE_SAME) && beside_traffic(OTHER_VALUE, 1) && beside_traffic(1, ROUNDS - 1);
    evhost_close(&kit_host);
    return went && kit_read_file(after, sizeof after, size);
}

static bool only_the_end_is_the_same(uint64_t size) {
    uint64_t end = size - RAWFILE_COMMIT_BYTES;
    uint64_t left = 0;
    if (!kit_read_file(before, sizeof before, &left) || left != size) return false;
    return memcmp(before, after, end) != 0 && memcmp(before + end, after + end, RAWFILE_COMMIT_BYTES) == 0;
}

static bool in_other_files(evhost_config *config, uint64_t size) {
    static _Alignas(16) unsigned char room[OTHER_ROOM_BYTES];
    ports_kfs_t files;
    if (simfs_storage_bytes(1, OTHER_BYTES) > sizeof room || !simfs_init(&other_files, (simfs_storage){room, sizeof room}, 1, OTHER_BYTES)) return false;
    files = simfs_port(&other_files);
    if (files.ops->replace(files.ctx, config->file_name, (ports_bytes_t){after, (size_t)size}, RAWFILE_FILE_MODE) != PORTS_KFS_OK) return false;
    config->files.ctx = files.ctx;
    return true;
}

static void t_a_copy_that_went_another_way_to_the_same_end_is_refused(ctest_t *test) {
    static evhost_config config;
    uint64_t size = 0;
    uint64_t steps;
    CHECK(test, goes_another_way(&size));
    CHECK(test, ready() && only_the_end_is_the_same(size));
    config = beside_config(BESIDE_NEW);
    CHECK(test, in_other_files(&config, size));
    config.resume = &beside_fold;
    steps = simfs_steps(&other_files);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_PLACE);
    CHECK_EQ_U64(test, simfs_steps(&other_files), steps);
    CHECK(test, opens_in_full(&config));
}

static uint32_t deliveries_called_new(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kit_outlet.count; index++) count += !kit_outlet.seen[index].again;
    return count;
}

static void t_the_last_delivery_is_given_again_and_said_so(ctest_t *test) {
    static evhost_config config;
    static evhost_report report;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(ONE_EFFECT, 1));
    CHECK(test, kit_outlet.effects == 1 && beside_begin() == EVHOST_OK && beside_catch_up(ONE_GROUP));
    evhost_close(&kit_host);
    kit_clear_outlet();
    config = beside_config(BESIDE_NEW);
    config.resume = &beside_fold;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK(test, report.resumed && report.redelivered == kit_outlet.count);
    CHECK_EQ_U64(test, deliveries_called_new(), 0);
    CHECK(test, kit_outlet.effects == 0 && kit_outlet.unknowns == 1);
}

static void t_a_fold_is_used_once_and_the_report_says_so(ctest_t *test) {
    static evhost_config config;
    evhost_report report;
    CHECK(test, ready());
    config = beside_config(BESIDE_NEW);
    config.resume = &beside_fold;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK(test, report.resumed && report.records == beside_fold.report.records);
    CHECK(test, kit_host.config.resume == NULL && !beside_fold.open);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_PLACE);
    CHECK(test, opens_in_full(&config));
}

static void t_unread_records_are_judged_as_in_a_start(ctest_t *test) {
    static evhost_config config;
    CHECK(test, beside_start(BESIDE_FEWER_KINDS) && beside_traffic(0, ROUNDS));
    config = beside_config(BESIDE_NEW);
    config.skip_rule = EVHOST_SKIP_NONE;
    CHECK_EQ_I64(test, evhost_beside_open(&beside_fold, &kit_host, &config), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, UINT64_MAX, NULL), EVHOST_UNREAD);
    CHECK(test, !beside_fold.open && beside_fold.report.system == FRONT && beside_fold.report.offset > 0);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_UNREAD);
}

static void t_a_catalog_of_another_history_ends_the_fold(ctest_t *test) {
    static evhost_config config;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    config = kit_second_config(&pair_forked_application);
    CHECK_EQ_I64(test, evhost_beside_open(&beside_fold, &kit_host, &config), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, UINT64_MAX, NULL), EVHOST_CATALOG);
    CHECK_EQ_I64(test, beside_fold.report.links, EVLINK_CATALOG);
    CHECK(test, !beside_fold.open && evhost_is_open(&kit_host) && beside_traffic(ROUNDS, 1));
}

static bool put_back_twice(const evhost_config *config, const evhost_left *left) {
    return evhost_put_back(config, left) == EVHOST_OK && evhost_put_back(config, left) == EVHOST_OK && !kit_lock_held();
}

static evhost_left left_by(beside_box box) {
    const evhost_config config = beside_config(box);
    evhost_left left = {.place = beside_fold.reader.place};
    memcpy(left.digest, config.codes[0].digest, sizeof left.digest);
    return left;
}

static bool keeps_file(void) {
    static evhost_config config;
    uint64_t size = 0;
    uint64_t left = 0;
    evhost_left left_behind = left_by(BESIDE_NEW);
    evhost_close(&kit_host);
    if (!kit_read_file(before, sizeof before, &size)) return false;
    config = beside_config(BESIDE_NEW);
    config.resume = &beside_fold;
    if (kit_open(&config, NULL) != EVHOST_OK || !beside_traffic(ROUNDS, 2)) return false;
    evhost_close(&kit_host);
    config = beside_config(BESIDE_OLD);
    if (!put_back_twice(&config, &left_behind)) return false;
    if (!kit_read_file(after, sizeof after, &left) || size != left || memcmp(before, after, size) != 0) return false;
    return kit_open(&config, NULL) == EVHOST_OK && beside_traffic(ROUNDS, 1);
}

static void t_what_was_written_behind_a_place_is_put_aside(ctest_t *test) {
    for (uint32_t change = 0; change < BESIDE_CHANGES; change++) {
        CHECK(test, beside_start((beside_change)change) && beside_traffic(0, ROUNDS));
        CHECK(test, beside_begin() == EVHOST_OK && beside_catch_up(ONE_GROUP) && keeps_file());
        evhost_close(&kit_host);
    }
}

static bool cuts_nothing(const evhost_left *wanted, evhost_rc because) {
    static evhost_config config;
    uint64_t size = 0;
    uint64_t left = 0;
    config = beside_config(BESIDE_OLD);
    if (!kit_read_file(before, sizeof before, &size) || evhost_put_back(&config, wanted) != because) return false;
    return kit_read_file(after, sizeof after, &left) && size == left && memcmp(before, after, size) == 0 && !kit_lock_held();
}

static void t_a_place_that_is_not_in_the_file_cuts_nothing(ctest_t *test) {
    static evhost_config config;
    evhost_left left;
    CHECK(test, ready());
    left = left_by(BESIDE_NEW);
    left.place.crc++;
    CHECK(test, cuts_nothing(&left, EVHOST_PLACE));
    config = beside_config(BESIDE_OLD);
    CHECK_EQ_I64(test, evhost_put_back(&config, NULL), EVHOST_ARG);
}

static bool caught_up(void) {
    return beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS) && beside_begin() == EVHOST_OK && beside_catch_up(ONE_GROUP);
}

static void t_what_the_one_before_wrote_on_stays(ctest_t *test) {
    evhost_left left;
    CHECK(test, caught_up());
    left = left_by(BESIDE_NEW);
    CHECK(test, beside_traffic(ROUNDS, 1));
    evhost_close(&kit_host);
    CHECK(test, cuts_nothing(&left, EVHOST_OK));
    for (uint32_t groups = 1; groups <= ROUNDS; groups++) {
        CHECK(test, caught_up() && beside_traffic(ROUNDS, groups) && keeps_file());
        evhost_close(&kit_host);
    }
}

static void t_the_start_of_another_program_is_never_cut(ctest_t *test) {
    static evhost_config config;
    evhost_left left;
    CHECK(test, caught_up());
    left = left_by(BESIDE_NEW);
    evhost_close(&kit_host);
    config = beside_config(BESIDE_OLD);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK(test, cuts_nothing(&left, EVHOST_STRANGER));
    CHECK(test, caught_up());
    left = left_by(BESIDE_NEW);
    left.digest[0]++;
    evhost_close(&kit_host);
    config = beside_config(BESIDE_NEW);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK(test, cuts_nothing(&left, EVHOST_STRANGER));
    left.digest[0]--;
    config = beside_config(BESIDE_OLD);
    CHECK_EQ_I64(test, evhost_put_back(&config, &left), EVHOST_OK);
}

CTEST_SUITE("evhost_resume",
            {"what_was_written_behind_a_place_is_put_aside", t_what_was_written_behind_a_place_is_put_aside},
            {"what_the_one_before_wrote_on_stays", t_what_the_one_before_wrote_on_stays},
            {"the_start_of_another_program_is_never_cut", t_the_start_of_another_program_is_never_cut},
            {"a_place_that_is_not_in_the_file_cuts_nothing", t_a_place_that_is_not_in_the_file_cuts_nothing},
            {"a_switch_from_every_group_is_a_start_with_the_same_program", t_a_switch_from_every_group_is_a_start_with_the_same_program},
            {"a_switch_from_every_group_is_a_start_with_a_changed_fold", t_a_switch_from_every_group_is_a_start_with_a_changed_fold},
            {"a_switch_from_every_group_is_a_start_with_new_kinds_and_systems", t_a_switch_from_every_group_is_a_start_with_new_kinds_and_systems},
            {"a_switch_from_every_group_is_a_start_with_new_links", t_a_switch_from_every_group_is_a_start_with_new_links},
            {"another_wiring_or_rule_is_refused", t_another_wiring_or_rule_is_refused},
            {"a_file_that_lost_its_last_groups_is_refused", t_a_file_that_lost_its_last_groups_is_refused},
            {"another_file_is_refused", t_another_file_is_refused},
            {"a_copy_that_went_another_way_to_the_same_end_is_refused", t_a_copy_that_went_another_way_to_the_same_end_is_refused},
            {"the_last_delivery_is_given_again_and_said_so", t_the_last_delivery_is_given_again_and_said_so},
            {"a_fold_is_used_once_and_the_report_says_so", t_a_fold_is_used_once_and_the_report_says_so},
            {"unread_records_are_judged_as_in_a_start", t_unread_records_are_judged_as_in_a_start},
            {"a_catalog_of_another_history_ends_the_fold", t_a_catalog_of_another_history_ends_the_fold},
            {"a_switch_back_to_a_program_without_a_system_is_a_start", t_a_switch_back_to_a_program_without_a_system_is_a_start})
