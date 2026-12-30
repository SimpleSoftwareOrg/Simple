#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/version_kit.h"

enum { FLOOR_WITHOUT = 104704, FLOOR_WITH = FLOOR_WITHOUT + 2 * (88 + 40 + 1024), BEFORE_THE_LAST = 65534 };

static evhost_config config;
static evhost_report report;

static uint32_t run_program(ctest_t *test, uint32_t program) {
    config = version_kit_config(program);
    CHECK(test, version_kit_run(&config, program + 1u));
    return kit_walk();
}

static bool holds_every_sort(uint32_t from, uint32_t count) {
    uint32_t received = 0;
    uint32_t refused = 0;
    uint32_t caused = 0;
    for (uint32_t index = from; index < count; index++) {
        received += kit_records[index].type == RAWFILE_RECEIVED ? 1u : 0u;
        refused += kit_records[index].type == RAWFILE_EVENT && kit_records[index].kind == EV_KIND_STEP_REFUSED ? 1u : 0u;
        caused += kit_records[index].cause != 0 ? 1u : 0u;
    }
    return received >= 2 && refused == 1 && caused >= 4;
}

static uint16_t last_number(uint32_t count, uint16_t system) {
    uint16_t number = 0;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (version_kit_plain(record) && record->system == system) number = record->number;
    }
    return number;
}

static void t_every_record_carries_the_version_that_wrote_it(ctest_t *test) {
    static const uint32_t turns[] = {VERSION_FIRST, VERSION_SECOND, VERSION_FIRST, VERSION_THIRD};
    uint32_t before = 0;
    evhost_kit_reset();
    for (uint32_t turn = 0; turn < sizeof turns / sizeof turns[0]; turn++) {
        uint32_t count = run_program(test, turns[turn]);
        CHECK(test, version_kit_written_by(before, count, turns[turn]));
        CHECK(test, holds_every_sort(before, count));
        before = count;
    }
    CHECK_EQ_U64(test, last_number(before, FRONT), 3);
    CHECK_EQ_U64(test, last_number(before, BACK), 4);
    CHECK_EQ_U64(test, kit_count_kind(before, FRONT, EV_KIND_VERSION), 3);
    CHECK_EQ_U64(test, kit_count_kind(before, BACK, EV_KIND_VERSION), 4);
}

static void t_the_same_program_twice_adds_no_row(ctest_t *test) {
    uint32_t count;
    evhost_kit_reset();
    (void)run_program(test, VERSION_FIRST);
    count = run_program(test, VERSION_FIRST);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STARTED), 2);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, EV_KIND_VERSION), 1);
    CHECK_EQ_U64(test, last_number(count, FRONT), 1);
    CHECK_EQ_U64(test, last_number(count, BACK), 1);
    CHECK(test, version_kit_written_by(0, count, VERSION_FIRST));
}

static void t_a_number_that_comes_again_leads_to_the_newer_program(ctest_t *test) {
    uint32_t first;
    uint32_t last;
    uint32_t again;
    evhost_kit_reset();
    first = run_program(test, VERSION_FIRST);
    CHECK(test, version_kit_craft(FRONT, BEFORE_THE_LAST));
    last = run_program(test, VERSION_FIRST);
    CHECK_EQ_U64(test, last_number(last, FRONT), EV_VERSION_LAST);
    again = run_program(test, VERSION_SECOND);
    CHECK_EQ_U64(test, last_number(again, FRONT), 1);
    CHECK(test, version_kit_written_by(0, first, VERSION_FIRST));
    CHECK(test, version_kit_written_by(first + 1u, last, VERSION_FIRST));
    CHECK(test, version_kit_written_by(last, again, VERSION_SECOND));
    again = run_program(test, VERSION_FIRST);
    CHECK_EQ_U64(test, last_number(again, FRONT), 2);
}

static void check_seen(ctest_t *test, bool again, uint16_t number, uint32_t least) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < kit_outlet.count; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->again != again) continue;
        CHECK_EQ_U64(test, seen->number, number);
        found++;
    }
    CHECK(test, found >= least);
}

static bool number_seen(void *context, const rawfile_record *record) {
    uint32_t *numbered = context;
    *numbered += ev_head_version(&record->head) == 1 ? 1u : 0u;
    return true;
}

static void t_a_driver_and_an_outlet_get_the_stored_head_with_its_number(ctest_t *test) {
    uint32_t numbered = 0;
    evhost_kit_reset();
    (void)run_program(test, VERSION_FIRST);
    check_seen(test, false, 1, 3);
    kit_clear_outlet();
    pair_knob.started_reply = true;
    config = version_kit_config(VERSION_SECOND);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    check_seen(test, true, 1, 1);
    check_seen(test, false, 2, 1);
    CHECK_EQ_I64(test, evhost_scan(&kit_host, number_seen, &numbered), EVHOST_OK);
    CHECK(test, numbered > 8);
}

static void t_a_host_without_digests_writes_zero(ctest_t *test) {
    uint32_t before;
    uint32_t count;
    evhost_kit_reset();
    before = run_program(test, VERSION_FIRST);
    config = evhost_kit_config(&pair_application);
    CHECK(test, version_kit_run(&config, 7));
    count = kit_walk();
    for (uint32_t index = before; index < count; index++) CHECK_EQ_U64(test, kit_records[index].number, 0);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 1);
    before = count;
    count = run_program(test, VERSION_FIRST);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 1);
    CHECK(test, version_kit_written_by(before, count, VERSION_FIRST));
}

static void t_a_stored_number_of_zero_is_not_gone_on_with(ctest_t *test) {
    static evhost_code codes[VERSION_SYSTEMS];
    uint32_t count;
    evhost_kit_reset();
    (void)run_program(test, VERSION_FIRST);
    CHECK(test, version_kit_craft(FRONT, 0));
    memcpy(codes, version_kit_codes[VERSION_FIRST], sizeof codes);
    count = kit_walk();
    memcpy(codes[FRONT].digest, kit_told[count - 1u].digest, sizeof codes[FRONT].digest);
    config.codes = codes;
    CHECK(test, version_kit_run(&config, 9));
    count = kit_walk();
    CHECK_EQ_U64(test, last_number(count, FRONT), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 3);
}

static void expect_refused(ctest_t *test, const evhost_code *codes, uint16_t count) {
    config = evhost_kit_config(&pair_application);
    config.codes = codes;
    config.code_count = count;
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_ARG);
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, kit_file_size(), 0);
}

static void t_a_list_of_digests_that_does_not_fit_is_refused(ctest_t *test) {
    static evhost_code codes[VERSION_SYSTEMS + 1];
    memcpy(codes, version_kit_codes[VERSION_FIRST], sizeof version_kit_codes[VERSION_FIRST]);
    codes[VERSION_SYSTEMS].form = EV_VERSION_PROGRAM;
    evhost_kit_reset();
    expect_refused(test, codes, VERSION_SYSTEMS - 1);
    expect_refused(test, codes, VERSION_SYSTEMS + 1);
    expect_refused(test, NULL, 1);
    codes[BACK].form = 0;
    expect_refused(test, codes, VERSION_SYSTEMS);
    codes[BACK].form = EV_VERSION_SHARED_OBJECT + 1;
    expect_refused(test, codes, VERSION_SYSTEMS);
    codes[BACK].form = EV_VERSION_SHARED_OBJECT;
    config.code_count = VERSION_SYSTEMS;
    config.codes = codes;
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
}

static void t_the_floor_counts_the_version_records(ctest_t *test) {
    evhost_kit_reset();
    config = version_kit_config(VERSION_FIRST);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_host.floor_bytes, FLOOR_WITH);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_U64(test, kit_host.floor_bytes, FLOOR_WITHOUT);
}

static void t_a_record_broken_in_its_own_step_is_not_sealed_again(ctest_t *test) {
    uint64_t size;
    evhost_kit_reset();
    config = version_kit_config(VERSION_FIRST);
    config.check_states = false;
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    size = kit_file_size();
    pair_knob.stray_cheat = CHEAT_OWN;
    CHECK_EQ_I64(test, evhost_kit_ask(5, ACT_STRAY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, kit_file_size(), size);
}

static void t_a_refusal_in_the_version_step_carries_the_number(ctest_t *test) {
    uint32_t before;
    uint32_t count;
    evhost_kit_reset();
    before = run_program(test, VERSION_FIRST);
    config = version_kit_config(VERSION_SECOND);
    pair_knob.state_target = (unsigned char *)pair_back_state();
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
    pair_knob.state_target = NULL;
    evhost_close(&kit_host);
    count = kit_walk();
    CHECK_EQ_U64(test, kit_records[before + 1u].kind, EV_KIND_VERSION);
    CHECK_EQ_U64(test, kit_records[before + 2u].kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_U64(test, kit_records[before + 2u].number, 2);
    CHECK(test, version_kit_written_by(before, count, VERSION_SECOND));
}

static void t_no_driver_can_send_rt_version(ctest_t *test) {
    static const evhost_wait_kind waits[] = {{.system = FRONT, .kind = EV_KIND_VERSION}};
    ev_version version = {.digest = {1}, .index = 1, .form = EV_VERSION_PROGRAM};
    evhost_input input = kit_input(FRONT, EV_KIND_VERSION, &version, sizeof version);
    evinbox_entry entry = {.kind = EV_KIND_VERSION, .len = sizeof version, .payload = input.payload};
    evhost_kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
    CHECK_EQ_I64(test, evinbox_push(&kit_host.inboxes[FRONT], &entry), EVINBOX_NOT_INPUT);
    kit_host.push_mark = UINT64_MAX;
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
    evhost_close(&kit_host);
    config = evhost_kit_config(&pair_application);
    config.wait_kinds = waits;
    config.wait_kind_count = 1;
    config.reserve_bytes = evhost_drain_bytes(&config);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_ARG);
}

CTEST_SUITE("evhost_version",
            {"every_record_carries_the_version_that_wrote_it", t_every_record_carries_the_version_that_wrote_it},
            {"the_same_program_twice_adds_no_row", t_the_same_program_twice_adds_no_row},
            {"a_number_that_comes_again_leads_to_the_newer_program",
             t_a_number_that_comes_again_leads_to_the_newer_program},
            {"a_driver_and_an_outlet_get_the_stored_head_with_its_number",
             t_a_driver_and_an_outlet_get_the_stored_head_with_its_number},
            {"a_host_without_digests_writes_zero", t_a_host_without_digests_writes_zero},
            {"a_stored_number_of_zero_is_not_gone_on_with", t_a_stored_number_of_zero_is_not_gone_on_with},
            {"a_list_of_digests_that_does_not_fit_is_refused", t_a_list_of_digests_that_does_not_fit_is_refused},
            {"the_floor_counts_the_version_records", t_the_floor_counts_the_version_records},
            {"a_record_broken_in_its_own_step_is_not_sealed_again",
             t_a_record_broken_in_its_own_step_is_not_sealed_again},
            {"a_refusal_in_the_version_step_carries_the_number", t_a_refusal_in_the_version_step_carries_the_number},
            {"no_driver_can_send_rt_version", t_no_driver_can_send_rt_version})
