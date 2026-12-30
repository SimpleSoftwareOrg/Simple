#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/beside_kit.h"

enum { ROUNDS = 40, ONE_GROUP = 1, SMALL_FILE = 65536 };

static _Alignas(8) unsigned char whole[SMALL_FILE];
static _Alignas(8) unsigned char changed[SMALL_FILE];
static const char OTHER_NAME[] = "eventz";

static uint32_t records_before(uint64_t offset, uint32_t count) {
    uint32_t before = 0;
    while (before < count && kit_records[before].offset < offset) before++;
    return before;
}

static bool next_numbers_are(const kit_model *model) {
    for (uint16_t system = 0; system < 2; system++) {
        uint64_t next = model->next_seq[system] == 0 ? 1 : model->next_seq[system];
        if (beside_fold.folding.next_seq[system] != next) return false;
    }
    return true;
}

static bool folded_up_to_here(uint32_t count) {
    const beside_states *states = beside_states_of(BESIDE_NEW);
    kit_model model;
    kit_fold_model(records_before(beside_fold.reader.start, count), &model);
    if (memcmp(&states->front, &model.front, sizeof model.front) != 0) return false;
    return memcmp(&states->back, &model.back, sizeof model.back) == 0 && next_numbers_are(&model);
}

static void t_the_states_are_a_full_fold_at_every_end_of_a_group(ctest_t *test) {
    evhost_behind behind = {.bytes = 1};
    uint64_t groups = 0;
    uint32_t count;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    CHECK_EQ_I64(test, beside_begin(), EVHOST_OK);
    count = kit_walk();
    while (behind.bytes > 0 && groups < KIT_RECORDS) {
        CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, ONE_GROUP, &behind), EVHOST_OK);
        groups++;
        CHECK_EQ_U64(test, behind.groups, groups);
        CHECK(test, folded_up_to_here(count));
    }
    CHECK(test, groups > ROUNDS);
    CHECK_EQ_U64(test, beside_fold.reader.start, evhost_synced_end(&kit_host));
}

static void t_a_turn_without_a_budget_only_says_how_far_it_is_behind(ctest_t *test) {
    evhost_behind behind;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    CHECK_EQ_I64(test, beside_begin(), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, 0, &behind), EVHOST_OK);
    CHECK_EQ_U64(test, behind.bytes, evhost_synced_end(&kit_host) - RAWFILE_HEADER_BYTES);
    CHECK_EQ_U64(test, behind.groups + behind.records + behind.cost, 0);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, UINT64_MAX, &behind), EVHOST_OK);
    CHECK_EQ_U64(test, behind.bytes, 0);
}

static void t_a_host_that_goes_on_is_not_touched(ctest_t *test) {
    beside_states kept;
    uint64_t size;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    kept = *beside_states_of(BESIDE_OLD);
    size = kit_file_size();
    CHECK_EQ_I64(test, beside_begin(), EVHOST_OK);
    CHECK(test, beside_catch_up(ONE_GROUP));
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK(test, memcmp(&kept, beside_states_of(BESIDE_OLD), sizeof kept) == 0);
    CHECK(test, beside_traffic(ROUNDS, 1));
    CHECK(test, kit_lock_held() && beside_catch_up(ONE_GROUP) && beside_switch_is_a_start());
}

static uint32_t wrong_cuts(uint64_t from, uint64_t size) {
    uint32_t wrong = 0;
    for (uint64_t cut = from; cut < size; cut++) {
        beside_states kept = *beside_states_of(BESIDE_NEW);
        bool cut_said = kit_write_file(whole, cut) && evhost_beside_turn(&beside_fold, UINT64_MAX, NULL) == EVHOST_IO;
        if (!cut_said || !beside_fold.open || beside_fold.reader.start != from) wrong++;
        if (memcmp(&kept, beside_states_of(BESIDE_NEW), sizeof kept) != 0) wrong++;
    }
    return wrong;
}

static void t_an_end_cut_at_any_byte_is_not_read(ctest_t *test) {
    uint64_t from;
    uint64_t size;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    CHECK_EQ_I64(test, beside_begin(), EVHOST_OK);
    CHECK(test, beside_catch_up(UINT64_MAX));
    from = evhost_synced_end(&kit_host);
    CHECK_EQ_I64(test, kit_ask(BESIDE_VALUE, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK(test, kit_read_file(whole, sizeof whole, &size) && size > from);
    CHECK_EQ_U64(test, wrong_cuts(from, size), 0);
    CHECK(test, kit_write_file(whole, size) && beside_catch_up(UINT64_MAX));
    CHECK(test, beside_switch_is_a_start());
}

static bool closed_by_a_changed_byte(uint64_t place, uint64_t size) {
    memcpy(changed, whole, size);
    changed[place] ^= 1u;
    if (!kit_write_file(whole, size) || beside_begin() != EVHOST_OK || !kit_write_file(changed, size)) return false;
    return evhost_beside_turn(&beside_fold, UINT64_MAX, NULL) == EVHOST_CORRUPT && !beside_fold.open;
}

static void t_a_changed_byte_ends_the_fold(ctest_t *test) {
    uint64_t size = 0;
    uint32_t wrong = 0;
    CHECK(test, beside_start(BESIDE_SAME) && kit_read_file(whole, sizeof whole, &size));
    for (uint64_t place = RAWFILE_HEADER_BYTES; place < size; place++) wrong += !closed_by_a_changed_byte(place, size);
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, UINT64_MAX, NULL), EVHOST_NOT_OPEN);
}

static void t_what_the_host_has_not_synced_is_not_read(ctest_t *test) {
    uint64_t synced;
    uint64_t size;
    evhost_behind behind;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    CHECK_EQ_I64(test, beside_begin(), EVHOST_OK);
    synced = evhost_synced_end(&kit_host);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1u, DESK_REPLY, evhost_next_seq(&kit_host, FRONT), 1), RAWFILE_OK);
    CHECK(test, kit_read_file(whole, sizeof whole, &size) && size > synced);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, UINT64_MAX, &behind), EVHOST_OK);
    CHECK_EQ_U64(test, behind.bytes, 0);
    CHECK_EQ_U64(test, beside_fold.reader.start, synced);
}

static void t_a_fold_is_only_opened_beside_an_open_host(ctest_t *test) {
    static evhost_config config;
    CHECK(test, beside_start(BESIDE_SAME));
    config = beside_config(BESIDE_NEW);
    CHECK_EQ_I64(test, evhost_beside_open(NULL, &kit_host, &config), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_beside_open(&beside_fold, NULL, &config), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_beside_open(&beside_fold, &kit_host, NULL), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_beside_open(&beside_fold, &kit_second, &config), EVHOST_NOT_OPEN);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, ONE_GROUP, NULL), EVHOST_NOT_OPEN);
    CHECK_EQ_I64(test, evhost_beside_turn(NULL, ONE_GROUP, NULL), EVHOST_ARG);
    CHECK_EQ_I64(test, beside_begin(), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, evhost_beside_turn(&beside_fold, ONE_GROUP, NULL), EVHOST_NOT_OPEN);
    CHECK(test, beside_fold.open);
}

static simfs_t other_files;

static bool refused(const evhost_config *config, evhost_rc wanted) {
    beside_states kept = *beside_states_of(BESIDE_OLD);
    if (evhost_beside_open(&beside_fold, &kit_host, config) != wanted || beside_fold.open) return false;
    return memcmp(&kept, beside_states_of(BESIDE_OLD), sizeof kept) == 0;
}

static void t_memory_or_a_file_of_the_host_is_refused(ctest_t *test) {
    static evhost_config old;
    static evhost_config config;
    uint32_t wrong = 0;
    CHECK(test, beside_start(BESIDE_SAME) && beside_traffic(0, ROUNDS));
    old = beside_config(BESIDE_OLD);
    config = beside_config(BESIDE_NEW);
    config.memory = old.memory;
    wrong += !refused(&config, EVHOST_ARG);
    config = beside_config(BESIDE_NEW);
    config.tables.refs = old.tables.refs;
    wrong += !refused(&config, EVHOST_ARG);
    config = beside_config(BESIDE_NEW);
    config.head_rows = old.head_rows + 1;
    config.head_cap = 1;
    wrong += !refused(&config, EVHOST_ARG);
    config = beside_config(BESIDE_NEW);
    config.file_name.ptr = OTHER_NAME;
    wrong += !refused(&config, EVHOST_ARG);
    config = beside_config(BESIDE_NEW);
    config.files.ctx = &other_files;
    wrong += !refused(&config, EVHOST_ARG);
    CHECK_EQ_U64(test, wrong, 0);
    config = beside_config(BESIDE_NEW);
    config.application = old.application;
    CHECK(test, refused(&config, EVHOST_STATES));
    config = beside_config(BESIDE_NEW);
    config.resume = &beside_fold;
    CHECK(test, refused(&config, EVHOST_ARG));
}

static bool reads_back(beside_change change) {
    if (!beside_start(change) || !beside_traffic(0, ROUNDS) || beside_begin() != EVHOST_OK) return false;
    return beside_catch_up(ONE_GROUP) && evlink_reads_back(&beside_fold.folding.links);
}

static void t_a_new_link_into_the_past_is_seen_before_the_switch(ctest_t *test) {
    CHECK(test, reads_back(BESIDE_NEW_LINK));
    CHECK(test, !reads_back(BESIDE_OLD_LINK) && beside_fold.open);
    CHECK(test, !reads_back(BESIDE_SAME) && beside_fold.open);
    CHECK(test, !reads_back(BESIDE_LATE_LINK) && beside_fold.open);
    CHECK(test, !reads_back(BESIDE_FEWER_SYSTEMS) && beside_fold.open);
}

static void t_another_file_under_the_same_name_is_refused(ctest_t *test) {
    static evhost_config config;
    uint64_t size = 0;
    CHECK(test, beside_start(BESIDE_SAME) && kit_read_file(whole, sizeof whole, &size));
    CHECK(test, kit_write_file(whole, 0));
    config = beside_config(BESIDE_NEW);
    CHECK(test, refused(&config, EVHOST_CORRUPT));
    memcpy(changed, whole, size);
    changed[24] ^= 1u;
    for (uint32_t byte = 0; byte < 4; byte++) changed[60 + byte] = (rawfile_crc32c(changed, 60) >> (8u * byte)) & 0xFFu;
    CHECK(test, kit_write_file(changed, size));
    CHECK(test, refused(&config, EVHOST_PLACE));
}

CTEST_SUITE("evhost_beside",
            {"the_states_are_a_full_fold_at_every_end_of_a_group", t_the_states_are_a_full_fold_at_every_end_of_a_group},
            {"a_turn_without_a_budget_only_says_how_far_it_is_behind", t_a_turn_without_a_budget_only_says_how_far_it_is_behind},
            {"a_host_that_goes_on_is_not_touched", t_a_host_that_goes_on_is_not_touched},
            {"an_end_cut_at_any_byte_is_not_read", t_an_end_cut_at_any_byte_is_not_read},
            {"a_changed_byte_ends_the_fold", t_a_changed_byte_ends_the_fold},
            {"what_the_host_has_not_synced_is_not_read", t_what_the_host_has_not_synced_is_not_read},
            {"a_fold_is_only_opened_beside_an_open_host", t_a_fold_is_only_opened_beside_an_open_host},
            {"memory_or_a_file_of_the_host_is_refused", t_memory_or_a_file_of_the_host_is_refused},
            {"a_new_link_into_the_past_is_seen_before_the_switch", t_a_new_link_into_the_past_is_seen_before_the_switch},
            {"another_file_under_the_same_name_is_refused", t_another_file_under_the_same_name_is_refused})
