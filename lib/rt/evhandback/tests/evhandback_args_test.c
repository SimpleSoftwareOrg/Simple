#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhandback/tests/evhandback_kit.h"

static evhandback_ask g_ask;
static evhost_input g_input;
static evhandback_program g_new_prog;
static evhandback_program g_old_prog;
static evhandback_config g_config;
static const uint16_t QUESTIONS[] = {HB_KIT_Q_LAST};

static void setup_args(ctest_t *test) {
    CHECK(test, evhandback_kit_reset());
    evhandback_kit_new.application = evhandback_app_old();
    evhandback_kit_old.application = evhandback_app_old();
    CHECK(test, evhandback_kit_seed_source(2));
    CHECK_EQ_I64(test, evhandback_kit_seed_report.result, EVHOST_OK);
    CHECK_EQ_I64(test, evhandback_kit_seed_report.wiring.finding, EVWIRE_OK);
    CHECK_EQ_I64(test, evhandback_kit_seed_report.file, RAWFILE_OK);
    CHECK_EQ_I64(test, evhandback_kit_seed_report.links, EVLINK_OK);
    g_ask.value = 12;
    g_input = (evhost_input){.system = HB_SYSTEM, .kind = HB_ASK_KIND, .len = sizeof g_ask, .payload = &g_ask};
    g_new_prog = evhandback_kit_program(&evhandback_kit_new, EV_REFUSED_BLOB_WINDOWS);
    g_old_prog = evhandback_kit_program(&evhandback_kit_old, EV_REFUSED_BLOB_WINDOWS);
    g_config = evhandback_kit_config(&g_new_prog, &g_old_prog, &g_input, 1);
    g_config.questions = QUESTIONS;
    g_config.question_count = 1;
}

static void t_arguments_and_limits_are_checked(ctest_t *test) {
    evhandback_config bad;
    setup_args(test);
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, NULL), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_check(NULL, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    bad = g_config;
    bad.new_program = NULL;
    CHECK_EQ_I64(test, evhandback_check(&bad, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    bad = g_config;
    bad.buffer_bytes = EVHANDBACK_MIN_BUFFER_BYTES - 1u;
    CHECK_EQ_I64(test, evhandback_check(&bad, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    bad = g_config;
    bad.buffer = evhandback_kit_buffer + 1;
    CHECK_EQ_I64(test, evhandback_check(&bad, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    bad = g_config;
    bad.again_count = 2;
    CHECK_EQ_I64(test, evhandback_check(&bad, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    bad = g_config;
    bad.skip_kind_count = 1;
    bad.skip_kinds = NULL;
    CHECK_EQ_I64(test, evhandback_check(&bad, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    bad = g_config;
    bad.question_count = EVHANDBACK_MAX_QUESTIONS + 1u;
    CHECK_EQ_I64(test, evhandback_check(&bad, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_check(&g_config, NULL, &evhandback_kit_report), EVHANDBACK_ARG);
}

static void t_same_source_and_work_file_is_refused(ctest_t *test) {
    setup_args(test);
    g_config.work_name = g_config.source_name;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_ARGS);
}

static void t_failed_push_run_and_look_are_reported(ctest_t *test) {
    setup_args(test);
    evhandback_kit_new.force_push = EVHOST_FULL;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_NEW_PUSH);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_FULL);
    CHECK_EQ_U64(test, evhandback_kit_new.close_calls, 1);

    setup_args(test);
    evhandback_kit_old.force_run = EVHOST_IO;
    g_config.again_count = 1;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_RUN);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_IO);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);

    setup_args(test);
    evhandback_kit_new.force_look_fail = true;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_NEW_LOOK);
    CHECK_EQ_U64(test, evhandback_kit_new.close_calls, 1);
}

static void t_oversized_answer_and_runaway_run_fail(ctest_t *test) {
    setup_args(test);
    evhandback_kit_old.force_look_oversize = true;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_LOOK);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);

    setup_args(test);
    evhandback_kit_new.force_run_forever = true;
    evhandback_kit_new.steps_of_forced_runs = 1;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_NEW_RUN);
    CHECK_EQ_U64(test, evhandback_kit_new.run_calls, EVHANDBACK_MAX_RUN_CALLS);
    CHECK_EQ_U64(test, evhandback_kit_new.close_calls, 1);
}

static void t_corrupt_and_poisoned_files_never_pass(ctest_t *test) {
    ports_kfs_t files;
    static const unsigned char junk[] = {1, 2, 3, 4};
    setup_args(test);
    files = simfs_port(&evhandback_kit_fs);
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, evhandback_kit_source_name(), (ports_bytes_t){junk, sizeof junk}, 0600),
                 PORTS_KFS_OK);
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);

    setup_args(test);
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, core_str_from_cstr("source.poisoned"), (ports_bytes_t){"0\n", 2}, 0600),
                 PORTS_KFS_OK);
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_POISONED);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_buffer_smaller_than_file_copies_in_chunks(ctest_t *test) {
    ports_kfs_t files;
    size_t size = 0;
    setup_args(test);
    CHECK(test, evhandback_kit_seed_source(900));
    files = simfs_port(&evhandback_kit_fs);
    CHECK_EQ_I64(test, files.ops->read_all(files.ctx, evhandback_kit_source_name(), (ports_room_t){NULL, 0}, &size),
                 PORTS_KFS_E_TOO_BIG);
    CHECK(test, size > EVHANDBACK_MIN_BUFFER_BYTES);
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK(test, evhandback_kit_report.source_records > 900);
    CHECK(test, evhandback_kit_report.work_records > evhandback_kit_report.source_records);
}

static _Alignas(8) unsigned char g_big_buffer[131072 + RAWFILE_COMMIT_BYTES];

typedef struct evhandback_open_hook {
    evhost_rc (*base_open)(void *context, const evhandback_open_args *args, evhandback_open_result *result);
    void *base_context;
    evhost_rc open_return;
    bool skip_base;
    bool null_skipped;
    bool force_more_skipped;
    uint16_t skipped_count;
    uint64_t skipped_total;
    evhost_skip_rule seen_skip_rule;
    const evhost_skip_kind *seen_skip_kinds;
    uint16_t seen_skip_count;
} evhandback_open_hook;

static evhandback_open_hook g_old_hook;
static evhost_skipped g_many_skipped_rows[EVHOST_MAX_SKIPPED_KINDS + 1];

static evhost_rc hook_old_open(void *context, const evhandback_open_args *args, evhandback_open_result *result) {
    evhandback_open_hook *hook = context;
    evhost_rc got = hook->open_return;
    hook->seen_skip_rule = args->skip_rule;
    hook->seen_skip_kinds = args->skip_kinds;
    hook->seen_skip_count = args->skip_kind_count;
    if (!hook->skip_base) got = hook->base_open(hook->base_context, args, result);
    if (hook->null_skipped) {
        result->result = hook->skip_base ? hook->open_return : got;
        result->skipped = 5;
        result->skipped_kind_count = 1;
        result->skipped_kinds = NULL;
        return result->result;
    }
    if (hook->skipped_count > 0) {
        result->skipped = hook->skipped_total > 0 ? hook->skipped_total : hook->skipped_count;
        result->skipped_kinds = g_many_skipped_rows;
        result->skipped_kind_count = hook->skipped_count;
        result->more_skipped_kinds = hook->force_more_skipped;
    }
    return got;
}

static evhost_rc hook_old_push(void *context, const evhost_input *input) {
    evhandback_open_hook *hook = context;
    return evhandback_kit_program(&evhandback_kit_old, EV_REFUSED_BLOB_WINDOWS).push(hook->base_context, input);
}

static evhost_rc hook_old_run(void *context, evhost_ran *ran) {
    evhandback_open_hook *hook = context;
    return evhandback_kit_program(&evhandback_kit_old, EV_REFUSED_BLOB_WINDOWS).run(hook->base_context, ran);
}

static bool hook_old_look(void *context, uint16_t question, evhandback_answer *answer) {
    evhandback_open_hook *hook = context;
    return evhandback_kit_program(&evhandback_kit_old, EV_REFUSED_BLOB_WINDOWS).look(hook->base_context, question,
                                                                                     answer);
}

static void hook_old_close(void *context) {
    evhandback_open_hook *hook = context;
    evhandback_kit_program(&evhandback_kit_old, EV_REFUSED_BLOB_WINDOWS).close(hook->base_context);
}

static void attach_old_hook(void) {
    memset(&g_old_hook, 0, sizeof g_old_hook);
    g_old_hook.base_context = g_old_prog.context;
    g_old_hook.base_open = g_old_prog.open;
    g_old_prog.context = &g_old_hook;
    g_old_prog.open = hook_old_open;
    g_old_prog.push = hook_old_push;
    g_old_prog.run = hook_old_run;
    g_old_prog.look = hook_old_look;
    g_old_prog.close = hook_old_close;
}

static void check_null_skipped_case(ctest_t *test, evhost_rc open_rc, bool skip_base, uint32_t want_closes) {
    setup_args(test);
    attach_old_hook();
    g_old_hook.open_return = open_rc;
    g_old_hook.skip_base = skip_base;
    g_old_hook.null_skipped = true;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, open_rc);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 0);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, 0);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_OPEN);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, want_closes);
}

static void t_old_open_null_skipped_kinds_is_io(ctest_t *test) {
    check_null_skipped_case(test, EVHOST_UNREAD, true, 0);
    check_null_skipped_case(test, EVHOST_CATALOG, true, 0);
    check_null_skipped_case(test, EVHOST_OK, false, 1);
}

typedef struct evhandback_skip_case {
    uint16_t count;
    uint64_t total;
    bool force_more;
    uint16_t want_count;
    bool want_more;
} evhandback_skip_case;

static void check_skipped_case(ctest_t *test, const evhandback_skip_case *item) {
    setup_args(test);
    attach_old_hook();
    g_old_hook.skipped_count = item->count;
    g_old_hook.skipped_total = item->total;
    g_old_hook.force_more_skipped = item->force_more;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, item->total);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, item->want_count);
    CHECK_EQ_I64(test, evhandback_kit_report.more_skipped_kinds, item->want_more);
}

static void t_skipped_kinds_at_limit_and_above_are_clamped(ctest_t *test) {
    static const evhandback_skip_case at_limit = {EVHOST_MAX_SKIPPED_KINDS, 32, false, EVHOST_MAX_SKIPPED_KINDS, false};
    static const evhandback_skip_case above_limit = {EVHOST_MAX_SKIPPED_KINDS + 1u, 3, false,
                                                     EVHOST_MAX_SKIPPED_KINDS, true};
    static const evhandback_skip_case flag_only = {1, 1, true, 1, true};
    memset(g_many_skipped_rows, 0, sizeof g_many_skipped_rows);
    for (uint16_t index = 0; index < EVHOST_MAX_SKIPPED_KINDS + 1u; index++) {
        g_many_skipped_rows[index].kind = (uint16_t)(index + 1u);
        g_many_skipped_rows[index].count = 2;
    }
    check_skipped_case(test, &at_limit);
    check_skipped_case(test, &above_limit);
    check_skipped_case(test, &flag_only);
}

static void t_skipped_rows_are_copied_verbatim_without_dedup(ctest_t *test) {
    memset(g_many_skipped_rows, 0, sizeof g_many_skipped_rows);
    for (uint16_t index = 0; index < EVHOST_MAX_SKIPPED_KINDS + 1u; index++) {
        g_many_skipped_rows[index] = (evhost_skipped){.system = HB_SYSTEM, .kind = HB_NOTE_KIND, .count = 1};
    }
    setup_args(test);
    attach_old_hook();
    g_old_hook.skipped_count = EVHOST_MAX_SKIPPED_KINDS + 1u;
    g_old_hook.skipped_total = 17;
    g_old_hook.force_more_skipped = false;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 17);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, EVHOST_MAX_SKIPPED_KINDS);
    CHECK_EQ_I64(test, evhandback_kit_report.more_skipped_kinds, true);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].kind, HB_NOTE_KIND);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[EVHOST_MAX_SKIPPED_KINDS - 1u].kind, HB_NOTE_KIND);

    setup_args(test);
    attach_old_hook();
    g_old_hook.skipped_count = 2;
    g_old_hook.skipped_total = 2;
    g_old_hook.force_more_skipped = false;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, 2);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].kind, HB_NOTE_KIND);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[1].kind, HB_NOTE_KIND);
    CHECK_EQ_I64(test, evhandback_kit_report.more_skipped_kinds, false);
}

static void t_more_skipped_kinds_tracks_distinct_kinds(ctest_t *test) {
    static const evhost_skip_kind both[] = {{HB_SYSTEM, HB_NOTE_KIND}, {HB_SYSTEM, HB_NOTE_KIND_TWO}};
    setup_args(test);
    evhandback_kit_new.application = evhandback_app_new();
    evhandback_app_emit_notes = 16;
    evhandback_app_emit_notes_two = 1;
    g_config.skip_kinds = both;
    g_config.skip_kind_count = 2;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 17);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, 2);
    CHECK(test, !evhandback_kit_report.more_skipped_kinds);
}

static void check_seen_skip(ctest_t *test, const evhost_skip_kind *listed, uint16_t count) {
    CHECK_EQ_I64(test, g_old_hook.seen_skip_rule, EVHOST_SKIP_LISTED);
    CHECK(test, g_old_hook.seen_skip_kinds == listed);
    CHECK_EQ_U64(test, g_old_hook.seen_skip_count, count);
}

static void t_old_open_gets_skip_list_and_trusts_callback(ctest_t *test) {
    static const evhost_skip_kind listed[] = {{HB_SYSTEM, HB_NOTE_KIND}};
    memset(g_many_skipped_rows, 0, sizeof g_many_skipped_rows);
    g_many_skipped_rows[0] = (evhost_skipped){.system = HB_SYSTEM, .kind = 9999, .count = 42};
    setup_args(test);
    attach_old_hook();
    g_config.skip_kinds = NULL;
    g_config.skip_kind_count = 0;
    g_old_hook.skipped_count = 1;
    g_old_hook.skipped_total = 42;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    check_seen_skip(test, NULL, 0);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 42);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, 1);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].kind, 9999);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].count, 42);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);

    setup_args(test);
    attach_old_hook();
    g_config.skip_kinds = listed;
    g_config.skip_kind_count = 1;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    check_seen_skip(test, listed, 1);
}

static bool ignore_big_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static void t_unread_outside_old_open_is_cannot_open(ctest_t *test) {
    setup_args(test);
    evhandback_kit_new.force_open = EVHOST_UNREAD;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_NEW);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_NEW_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_UNREAD);

    setup_args(test);
    g_config.again_count = 1;
    evhandback_kit_old.force_push = EVHOST_UNREAD;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_PUSH);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_UNREAD);

    setup_args(test);
    g_config.again_count = 1;
    evhandback_kit_old.force_run = EVHOST_UNREAD;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_RUN);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_UNREAD);
}

static void t_null_work_read_callbacks_are_refused(ctest_t *test) {
    ports_kfs_ops_t ops;
    setup_args(test);
    ops = *g_config.work_files.ops;
    ops.read_all = NULL;
    g_config.work_files.ops = &ops;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_ARGS);

    setup_args(test);
    ops = *g_config.work_files.ops;
    ops.read_at = NULL;
    g_config.work_files.ops = &ops;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_ARGS);
}

static void check_bad_name(ctest_t *test, core_str_t name) {
    setup_args(test);
    g_config.source_name = name;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_ARGS);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_invalid_kfs_names_are_refused(ctest_t *test) {
    static const char with_nul[] = "bad\0name";
    static const char long_name[RAWFILE_MAX_NAME_BYTES + 2u] =
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    check_bad_name(test, core_str_from_cstr("bad/name"));
    check_bad_name(test, core_str_from_cstr(".hidden"));
    check_bad_name(test, core_str_from_cstr("."));
    check_bad_name(test, core_str_from_cstr(".."));
    check_bad_name(test, core_str_from_cstr("bad\x01name"));
    check_bad_name(test, core_str_from_cstr("bad\x7fname"));
    check_bad_name(test, (core_str_t){.ptr = with_nul, .len = sizeof with_nul - 1u});
    check_bad_name(test, core_str_from_cstr(""));
    check_bad_name(test, (core_str_t){.ptr = long_name, .len = RAWFILE_MAX_NAME_BYTES + 1u});

    setup_args(test);
    g_config.source_name = (core_str_t){.ptr = long_name, .len = RAWFILE_MAX_NAME_BYTES};
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_SCAN_SOURCE);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_MISSING);
}

static void seed_big_group_file(ctest_t *test, core_str_t name) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    rawfile_open_args oargs;
    memset(&oargs, 0, sizeof oargs);
    oargs.files = simfs_port(&evhandback_kit_fs);
    oargs.random = simrng_port(&evhandback_kit_rng);
    oargs.name = name;
    oargs.guard = &guard;
    oargs.group_max = 131072;
    oargs.buffer = g_big_buffer;
    oargs.buffer_bytes = sizeof g_big_buffer;
    oargs.visit = ignore_big_visit;
    CHECK_EQ_I64(test, rawfile_open(&file, &oargs, &opened), RAWFILE_OK);
    rawfile_close(&file);
}

static void t_larger_group_max_needs_larger_buffer(ctest_t *test) {
    core_str_t name = core_str_from_cstr("biggroup");
    setup_args(test);
    seed_big_group_file(test, name);
    g_config.source_name = name;
    g_config.min_source_records = 0;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_SCAN_SOURCE);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_ARG);

    g_config.buffer = g_big_buffer;
    g_config.buffer_bytes = sizeof g_big_buffer;
    evhandback_kit_new.group_bytes = 131072;
    evhandback_kit_old.group_bytes = 131072;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_OK);
}

CTEST_SUITE("evhandback_args",
            {"arguments_and_limits_are_checked", t_arguments_and_limits_are_checked},
            {"same_source_and_work_file_is_refused", t_same_source_and_work_file_is_refused},
            {"failed_push_run_and_look_are_reported", t_failed_push_run_and_look_are_reported},
            {"oversized_answer_and_runaway_run_fail", t_oversized_answer_and_runaway_run_fail},
            {"corrupt_and_poisoned_files_never_pass", t_corrupt_and_poisoned_files_never_pass},
            {"buffer_smaller_than_file_copies_in_chunks", t_buffer_smaller_than_file_copies_in_chunks},
            {"unread_outside_old_open_is_cannot_open", t_unread_outside_old_open_is_cannot_open},
            {"null_work_read_callbacks_are_refused", t_null_work_read_callbacks_are_refused},
            {"invalid_kfs_names_are_refused", t_invalid_kfs_names_are_refused},
            {"larger_group_max_needs_larger_buffer", t_larger_group_max_needs_larger_buffer},
            {"old_open_null_skipped_kinds_is_io", t_old_open_null_skipped_kinds_is_io},
            {"skipped_kinds_at_limit_and_above_are_clamped", t_skipped_kinds_at_limit_and_above_are_clamped},
            {"skipped_rows_are_copied_verbatim_without_dedup", t_skipped_rows_are_copied_verbatim_without_dedup},
            {"more_skipped_kinds_tracks_distinct_kinds", t_more_skipped_kinds_tracks_distinct_kinds},
            {"old_open_gets_skip_list_and_trusts_callback", t_old_open_gets_skip_list_and_trusts_callback})
