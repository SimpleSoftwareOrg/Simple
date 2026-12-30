#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { EVENT_VERSION_AT = 22, RECEIVED_VERSION_AT = 38, FIRST_CHECKED_BYTE = 4, TOTAL_AT = 56 };

typedef struct noted_heads {
    uint32_t handled;
    uint32_t folded;
    uint32_t versions;
} noted_heads;

static noted_heads noted;
static uint64_t note_state;
static evreplay_report report;
static kit_model model;
static const uint16_t two_versions[] = {1, 2};

static void note_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_ask ask;
    unsigned char *place;
    (void)view;
    memcpy(&ask, payload, sizeof ask);
    noted.handled++;
    noted.versions |= ev_head_version(head);
    place = ev_reserve(out, ask.mode == ASK_REFUSE ? DESK_ASK : DESK_REPLY, sizeof(desk_reply));
    if (place == NULL) return;
    memcpy(place, &ask.key, sizeof ask.key);
    ev_commit(out);
}

static void note_fold(void *state, const ev_head *head, const unsigned char *payload) {
    uint64_t *count = state;
    (void)payload;
    (*count)++;
    noted.folded++;
    noted.versions |= ev_head_version(head);
}

static const ev_entry *const note_entries[] = {&evreplay_desk_ask_entry, &evreplay_desk_reply_entry};

static const ev_catalog note_catalog = {.name = "front.desk", .scope = 1, .entries = note_entries, .entry_count = 2};

static const ev_emit note_emits[] = {{.kind = DESK_REPLY, .most = 1, .entry = &evreplay_desk_reply_entry}};

static const ev_handler note_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .handle = note_on_ask,
     .emits = note_emits, .emit_count = 1},
};

static const ev_fold note_folds[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .fold = note_fold},
    {.kind = DESK_REPLY, .least = sizeof(desk_reply), .entry = &evreplay_desk_reply_entry, .fold = note_fold},
};

static const ev_selector note_selectors[] = {
    {.name = "desk.notes", .offset = 0, .bytes = sizeof note_state, .folds = note_folds, .fold_count = 2},
};

static const ev_module note_module = {.name = "desk.notes", .handlers = note_handlers, .handler_count = 1,
                                      .selectors = note_selectors, .selector_count = 1,
                                      .state_bytes = sizeof note_state};

static const ev_instance note_instances[] = {
    {.module = &note_module, .state = &note_state, .state_bytes = sizeof note_state},
};

static const ev_subsystem note_subsystems[] = {
    {.name = "desk", .catalog = &note_catalog, .instances = note_instances, .instance_count = 1},
};

static const ev_kind_ref note_inputs[] = {{.kind = DESK_ASK, .entry = &evreplay_desk_ask_entry}};

static const ev_kind_ref note_outlets[] = {{.kind = DESK_REPLY, .entry = &evreplay_desk_reply_entry}};

static const ev_system note_system = {.name = "front", .subsystems = note_subsystems, .subsystem_count = 1,
                                      .inputs = note_inputs, .input_count = 1, .outlets = note_outlets,
                                      .outlet_count = 1, .step_bytes = APP_STEP_BYTES, .inbox_bytes = 4096,
                                      .inbox_inputs = 8};

static const ev_system *const note_systems[] = {&note_system};

static const ev_application note_application = {.name = "replay", .systems = note_systems, .system_count = 1};

static evreplay_rc replay_mode(const ev_application *application, bool fold_only) {
    evreplay_config config = evreplay_kit_config(application);
    config.fold_only = fold_only;
    return replay_kit_replay(&config, &report);
}

static uint32_t count_version(rawfile_type type, uint16_t version) {
    rawfile_record record;
    uint32_t count = 0;
    for (uint32_t index = 0; kit_record_at(UINT64_MAX, index, &record, NULL); index++) {
        if (record.type == type && ev_head_version(&record.head) == version) count++;
    }
    return count;
}

static void check_same(ctest_t *test) {
    CHECK(test, kit_model_fold(&model));
    CHECK_EQ_I64(test, replay_mode(&replay_app, false), EVREPLAY_SAME);
    CHECK(test, evreplay_kit_states_match(&model));
    CHECK_EQ_I64(test, replay_mode(&replay_app, true), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.skipped, 0);
    CHECK(test, evreplay_kit_states_match(&model));
}

static bool both_versions(rawfile_type type) {
    return count_version(type, 0) == 0 && count_version(type, 1) > 0 && count_version(type, 2) > 0;
}

static bool numbered_file(void) {
    if (!kit_clean_file() || !replay_kit_put_versions(two_versions, 2)) return false;
    return both_versions(RAWFILE_EVENT) && both_versions(RAWFILE_RECEIVED);
}

static bool goes_on_without_versions(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask later = kit_ask_of(901, 34, ASK_FORWARD);
    if (!host_open(&setup) || !host_push(&later) || !host_run_idle()) return false;
    host_close();
    return count_version(RAWFILE_EVENT, 0) > 0 && count_version(RAWFILE_EVENT, 1) > 0;
}

static void t_a_record_with_a_version_is_read(ctest_t *test) {
    evreplay_report plain;
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, replay_mode(&replay_app, false), EVREPLAY_SAME);
    plain = report;
    CHECK(test, numbered_file());
    CHECK_EQ_I64(test, replay_mode(&replay_app, false), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, plain.steps);
    CHECK_EQ_U64(test, report.records, plain.records);
    check_same(test);
    CHECK(test, goes_on_without_versions());
    check_same(test);
}

static uint32_t version_rows(void) {
    rawfile_record record;
    uint32_t count = 0;
    for (uint32_t index = 0; kit_record_at(UINT64_MAX, index, &record, NULL); index++) {
        if (record.type == RAWFILE_EVENT && record.head.kind == EV_KIND_VERSION) count++;
    }
    return count;
}

static bool asked_once(bool rows) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask ask = kit_ask_of(1, 34, ASK_FORWARD);
    setup.version_rows = rows;
    if (!replay_kit_start() || !host_open(&setup) || !host_push(&ask) || !host_run_idle()) return false;
    host_close();
    return true;
}

static void t_a_file_with_rt_version_replays_same(ctest_t *test) {
    evreplay_report plain;
    CHECK(test, asked_once(false));
    CHECK_EQ_I64(test, replay_mode(&replay_app, false), EVREPLAY_SAME);
    plain = report;
    CHECK(test, asked_once(true));
    CHECK_EQ_U64(test, version_rows(), 2);
    CHECK_EQ_I64(test, replay_mode(&replay_app, false), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, plain.steps + 2u);
    CHECK_EQ_U64(test, report.records, plain.records + 2u);
    check_same(test);
}

static void t_every_version_is_read(ctest_t *test) {
    static const uint16_t versions[] = {UINT16_MAX, 0, 0x0100, 0x00FF, 0x8000};
    CHECK(test, kit_clean_file());
    CHECK(test, replay_kit_put_versions(versions, 5));
    CHECK(test, count_version(RAWFILE_EVENT, UINT16_MAX) > 0);
    check_same(test);
}

static bool note_file(void) {
    host_setup setup = kit_setup(&note_application);
    kit_ask first = kit_ask_of(1, 10, ASK_FORWARD);
    kit_ask refused = kit_ask_of(2, 20, ASK_REFUSE);
    kit_ask last = kit_ask_of(3, 30, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup)) return false;
    if (!host_push(&first) || !host_push(&refused) || !host_push(&last) || !host_run_idle()) return false;
    host_close();
    return replay_kit_put_versions(two_versions, 2);
}

static void t_a_module_never_sees_the_version(ctest_t *test) {
    host_setup setup = kit_setup(&note_application);
    CHECK(test, note_file());
    memset(&noted, 0, sizeof noted);
    CHECK_EQ_I64(test, replay_mode(&note_application, false), EVREPLAY_SAME);
    CHECK(test, noted.handled >= 3 && noted.folded >= 5);
    CHECK_EQ_U64(test, noted.versions, 0);
    memset(&noted, 0, sizeof noted);
    CHECK_EQ_I64(test, replay_mode(&note_application, true), EVREPLAY_SAME);
    CHECK_EQ_U64(test, noted.handled, 0);
    CHECK_EQ_U64(test, noted.folded, 5);
    CHECK_EQ_U64(test, noted.versions, 0);
    memset(&noted, 0, sizeof noted);
    CHECK(test, host_open(&setup));
    host_close();
    CHECK_EQ_U64(test, noted.folded, 5);
    CHECK_EQ_U64(test, noted.versions, 0);
}

static void t_a_module_that_got_a_version_would_be_noticed(ctest_t *test) {
    ev_head head = {.len = 0, .kind = DESK_ASK, .reserved = 2, .seq = 1, .cause = 0, .time_us = 0};
    uint64_t count = 0;
    memset(&noted, 0, sizeof noted);
    note_fold(&count, &head, NULL);
    CHECK_EQ_U64(test, noted.versions, 2);
}

static void t_a_changed_payload_is_still_different(ctest_t *test) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    rawfile_record added;
    CHECK(test, numbered_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, &added));
    CHECK(test, ev_head_version(&added.head) != 0);
    CHECK(test, kit_seal_change(added.offset + TOTAL_AT + 2u, 0x40));
    for (uint32_t mode = 0; mode < 2; mode++) {
        config.check_steps = mode == 1;
        CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_DIFFERENT);
        CHECK_EQ_U64(test, report.system, TALLY);
        CHECK_EQ_U64(test, report.offset, added.offset);
        CHECK_EQ_U64(test, report.byte, TOTAL_AT + 2u);
        CHECK_EQ_U64(test, report.step_seq, added.head.seq - 1u);
    }
}

static void check_only_version_is_free(ctest_t *test, kit_wanted wanted, uint32_t version_at) {
    static unsigned char bytes[KIT_FILE_MAX];
    rawfile_record record;
    uint64_t size = 0;
    CHECK(test, kit_find_record(wanted, &record));
    CHECK(test, kit_file_bytes(bytes, sizeof bytes, &size));
    for (uint32_t place = FIRST_CHECKED_BYTE; place < record.size; place++) {
        bool same;
        CHECK(test, kit_file_replace(bytes, size) && kit_seal_change(record.offset + place, 0x41));
        same = replay_mode(&replay_app, false) == EVREPLAY_SAME;
        CHECK_EQ_U64(test, same, place == version_at || place == version_at + 1u);
    }
    CHECK(test, kit_file_replace(bytes, size));
}

static void t_only_the_version_may_differ(ctest_t *test) {
    CHECK(test, numbered_file());
    check_only_version_is_free(test, (kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, EVENT_VERSION_AT);
    check_only_version_is_free(test, (kit_wanted){RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 1}, RECEIVED_VERSION_AT);
}

CTEST_SUITE("evreplay_version", {"a_record_with_a_version_is_read", t_a_record_with_a_version_is_read},
            {"a_file_with_rt_version_replays_same", t_a_file_with_rt_version_replays_same},
            {"every_version_is_read", t_every_version_is_read},
            {"a_module_never_sees_the_version", t_a_module_never_sees_the_version},
            {"a_module_that_got_a_version_would_be_noticed", t_a_module_that_got_a_version_would_be_noticed},
            {"a_changed_payload_is_still_different", t_a_changed_payload_is_still_different},
            {"only_the_version_may_differ", t_only_the_version_may_differ})
