#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/press.h"
#include "lib/rt/evhost/tests/version_kit.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    SOURCE_MEMORY = 1024 * 1024,
    SOURCE_SCRATCH = 64,
    SOURCE_KINDS = 64,
    SOURCE_REFS = 64,
    SOURCE_INSTANCES = 8,
    SOURCE_FILE_BYTES = 65536,
    SOURCE_YEAR_SECONDS = 31536000,
    SOURCE_EARLY_FACTS = 3,
    SOURCE_QUIET_BYTES = 4000
};

typedef struct source_books {
    press_book press;
    shelf_book shelf;
} source_books;

static evhost_config config;
static source_books live;
static _Alignas(8) unsigned char file_bytes[SOURCE_FILE_BYTES];

static const uint32_t QUIET_CRC = 1101305413;
static const int64_t EARLY_SHIFTS[SOURCE_EARLY_FACTS] = {50 * (int64_t)SOURCE_YEAR_SECONDS, 0, -SOURCE_YEAR_SECONDS};

static void open_as(ctest_t *test, const ev_application *application) {
    kit_process_died();
    press_books_clear();
    config = evhost_kit_config(application);
    config.group_steps = 1;
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
}

static void push_at(ctest_t *test, uint16_t kind, press_fact fact, int64_t shift) {
    evhost_input input = kit_input(PRESS, kind, &fact, sizeof fact);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS + shift, 0);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS, 0);
}

static void write_before_the_flag(ctest_t *test, uint64_t act) {
    evhost_kit_reset();
    open_as(test, &press_unrouted_application);
    push_at(test, PRESS_NOTE, (press_fact){.value = 1, .act = act}, 0);
    for (uint32_t index = 0; index < SOURCE_EARLY_FACTS; index++) {
        push_at(test, PRESS_FACT, (press_fact){.value = 10u + index, .act = act}, EARLY_SHIFTS[index]);
    }
    evhost_close(&kit_host);
    open_as(test, &press_routed_application);
    push_at(test, PRESS_FACT, (press_fact){.value = 20, .act = act}, 0);
    push_at(test, PRESS_NOTE, (press_fact){.value = 2, .act = act}, 0);
    push_at(test, PRESS_FACT, (press_fact){.value = 21, .act = act}, -SOURCE_YEAR_SECONDS);
}

static void keep_live(void) {
    live.press = *press_book_now();
    live.shelf = *press_shelf_now();
}

static void expect_live(ctest_t *test) {
    CHECK_EQ_MEM(test, press_book_now(), sizeof live.press, &live.press, sizeof live.press);
    CHECK_EQ_MEM(test, press_shelf_now(), sizeof live.shelf, &live.shelf, sizeof live.shelf);
}

static bool shelf_keeps(const kit_record *record) {
    if (record->system != SHELF) return false;
    return record->type == RAWFILE_RECEIVED || (record->type == RAWFILE_EVENT && record->kind == SHELF_HEARD);
}

static uint64_t source_before(uint32_t index) {
    return index > 0 && kit_records[index - 1u].type == RAWFILE_RECEIVED ? kit_records[index - 1u].origin.seq : 0;
}

static void expect_row(ctest_t *test, const shelf_row *row, uint32_t index) {
    const kit_record *record = &kit_records[index];
    bool routed = record->type == RAWFILE_RECEIVED;
    CHECK_EQ_U64(test, row->kind, record->kind);
    CHECK_EQ_U64(test, row->seq, record->seq);
    CHECK_EQ_I64(test, row->time_us, record->time_us);
    CHECK_EQ_U64(test, row->source, routed ? record->origin.seq : 0);
    CHECK_EQ_U64(test, row->heard, routed ? 0 : source_before(index));
    CHECK_EQ_U64(test, routed ? record->cause : 0, 0);
}

static uint32_t expect_shelf_of_the_file(ctest_t *test) {
    const shelf_book *book = press_shelf_now();
    uint32_t count = kit_walk();
    uint32_t rows = 0;
    CHECK(test, count != UINT32_MAX && book->count < SHELF_ROWS);
    for (uint32_t index = 0; index < count && count != UINT32_MAX && rows < SHELF_ROWS; index++) {
        if (!shelf_keeps(&kit_records[index])) continue;
        expect_row(test, &book->rows[rows], index);
        rows++;
    }
    CHECK_EQ_U64(test, book->count, rows);
    return rows;
}

static evreplay_rc replay_now(const ev_application *application, bool fold_only) {
    static evreplay replay;
    static rawfile_guard guard;
    static _Alignas(8) unsigned char memory[SOURCE_MEMORY];
    static _Alignas(8) unsigned char scratch[SOURCE_SCRATCH];
    static evplan_kind kinds[SOURCE_KINDS];
    static evplan_ref refs[SOURCE_REFS];
    static evplan_instance instances[SOURCE_INSTANCES];
    static const char name[] = "events";
    evreplay_report report;
    evreplay_config settings = {.application = application, .file_name = {.ptr = name, .len = sizeof name - 1u},
                                .guard = &guard, .memory = memory, .memory_bytes = sizeof memory, .scratch = scratch,
                                .scratch_bytes = sizeof scratch, .group_bytes = KIT_GROUP_BYTES,
                                .window_bytes = KIT_WINDOW_BYTES, .fold_only = fold_only};
    settings.tables = (evplan_tables){kinds, SOURCE_KINDS, refs, SOURCE_REFS, instances, SOURCE_INSTANCES};
    settings.files = simfs_port(&kit_fs);
    guard.poisoned = false;
    press_books_clear();
    return evreplay_run(&replay, &settings, &report);
}

static void expect_same_after_a_restart(ctest_t *test, const ev_application *application) {
    keep_live();
    evhost_close(&kit_host);
    open_as(test, application);
    expect_live(test);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, replay_now(application, false), EVREPLAY_SAME);
    expect_live(test);
    CHECK_EQ_I64(test, replay_now(application, true), EVREPLAY_SAME);
    expect_live(test);
    open_as(test, application);
}

static void take_history(ctest_t *test, uint64_t facts) {
    uint64_t before = press_shelf_now()->count;
    for (uint32_t turn = 0; turn < KIT_RECORDS && press_shelf_now()->count < before + 2u * facts; turn++) {
        CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    }
    CHECK_EQ_U64(test, press_shelf_now()->count, before + 2u * facts);
}

static void t_a_live_fold_and_handler_get_the_number_of_the_source(ctest_t *test) {
    write_before_the_flag(test, PRESS_TELL);
    CHECK_EQ_U64(test, expect_shelf_of_the_file(test), 6);
    CHECK_EQ_U64(test, press_shelf_now()->rows[1].kind, SHELF_FACT);
    CHECK(test, press_shelf_now()->rows[1].source != press_shelf_now()->rows[1].seq);
    evhost_close(&kit_host);
}

static void t_an_old_fact_that_arrives_late_carries_its_old_number(ctest_t *test) {
    const shelf_row *rows = press_shelf_now()->rows;
    write_before_the_flag(test, PRESS_TELL);
    evhost_close(&kit_host);
    open_as(test, &press_history_application);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, expect_shelf_of_the_file(test), 12);
    CHECK(test, rows[6].source < rows[1].source && rows[6].time_us > rows[1].time_us);
    CHECK(test, rows[6].source < rows[8].source && rows[8].source < rows[10].source);
    CHECK(test, rows[10].source < rows[1].source && rows[1].source < rows[4].source);
    CHECK_EQ_U64(test, press_shelf_now()->kept_source, rows[4].source);
    CHECK_EQ_U64(test, press_shelf_now()->kept_value, 21);
    expect_same_after_a_restart(test, &press_history_application);
    evhost_close(&kit_host);
}

static void t_a_restart_inside_the_history_keeps_every_number(ctest_t *test) {
    for (uint64_t taken = 0; taken <= SOURCE_EARLY_FACTS; taken++) {
        write_before_the_flag(test, PRESS_TELL);
        evhost_close(&kit_host);
        open_as(test, &press_history_application);
        take_history(test, taken);
        expect_same_after_a_restart(test, &press_history_application);
        CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
        CHECK_EQ_U64(test, expect_shelf_of_the_file(test), 12);
        CHECK_EQ_U64(test, press_shelf_now()->kept_value, 21);
        evhost_close(&kit_host);
    }
}

static void t_a_refolded_system_keeps_every_number(ctest_t *test) {
    write_before_the_flag(test, PRESS_TELL);
    push_at(test, PRESS_FACT, (press_fact){.value = 22, .act = PRESS_REFUSE}, 0);
    CHECK_EQ_U64(test, press_shelf_now()->refusals, 1);
    CHECK_EQ_U64(test, expect_shelf_of_the_file(test), 7);
    CHECK_EQ_U64(test, press_shelf_now()->kept_value, 22);
    expect_same_after_a_restart(test, &press_routed_application);
    evhost_close(&kit_host);
}

static void t_a_refusal_routed_back_has_no_number(ctest_t *test) {
    write_before_the_flag(test, PRESS_TELL);
    push_at(test, PRESS_FACT, (press_fact){.value = 22, .act = PRESS_REFUSE}, 0);
    CHECK_EQ_U64(test, press_book_now()->refusals, 1);
    CHECK_EQ_U64(test, press_book_now()->folded_cause, 0);
    CHECK_EQ_U64(test, press_book_now()->lost, 1);
    CHECK_EQ_U64(test, press_book_now()->handled_cause, 0);
    CHECK_EQ_U64(test, press_book_now()->refused_seq, press_shelf_now()->rows[6].source);
    expect_same_after_a_restart(test, &press_routed_application);
    evhost_close(&kit_host);
}

static void t_a_file_is_written_as_the_earlier_build_wrote_it(ctest_t *test) {
    uint64_t size = 0;
    write_before_the_flag(test, PRESS_QUIET);
    push_at(test, PRESS_FACT, (press_fact){.value = 22, .act = PRESS_REFUSE}, 0);
    evhost_close(&kit_host);
    open_as(test, &press_history_application);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    CHECK_EQ_U64(test, version_kit_rows(3, 2), 6);
    CHECK(test, kit_read_file(file_bytes, sizeof file_bytes, &size));
    CHECK_EQ_U64(test, size, SOURCE_QUIET_BYTES);
    CHECK_EQ_U64(test, rawfile_crc32c(file_bytes, (uint32_t)size), QUIET_CRC);
}

CTEST_SUITE("evhost_source",
            {"a_live_fold_and_handler_get_the_number_of_the_source",
             t_a_live_fold_and_handler_get_the_number_of_the_source},
            {"an_old_fact_that_arrives_late_carries_its_old_number",
             t_an_old_fact_that_arrives_late_carries_its_old_number},
            {"a_restart_inside_the_history_keeps_every_number", t_a_restart_inside_the_history_keeps_every_number},
            {"a_refolded_system_keeps_every_number", t_a_refolded_system_keeps_every_number},
            {"a_refusal_routed_back_has_no_number", t_a_refusal_routed_back_has_no_number},
            {"a_file_is_written_as_the_earlier_build_wrote_it", t_a_file_is_written_as_the_earlier_build_wrote_it})
