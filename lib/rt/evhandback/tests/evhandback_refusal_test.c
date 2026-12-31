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

static void setup_case(ctest_t *test, uint16_t old_max_reason) {
    CHECK(test, evhandback_kit_reset());
    evhandback_kit_new.application = evhandback_app_old();
    evhandback_kit_old.application = evhandback_app_old();
    CHECK(test, evhandback_kit_seed_source(2));
    g_ask.value = 55;
    g_input = (evhost_input){.system = HB_SYSTEM, .kind = HB_ASK_KIND, .len = sizeof g_ask, .payload = &g_ask};
    g_new_prog = evhandback_kit_program(&evhandback_kit_new, EV_REFUSED_BLOB_WINDOWS + 1u);
    g_old_prog = evhandback_kit_program(&evhandback_kit_old, old_max_reason);
    g_config = evhandback_kit_config(&g_new_prog, &g_old_prog, &g_input, 1);
    g_config.questions = QUESTIONS;
    g_config.question_count = 1;
}

static void t_an_old_program_cannot_read_an_input_that_was_put_aside(ctest_t *test) {
    uint64_t seq;
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS + 1u, seq));
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS + 1u, seq + 1u));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_SCAN_SOURCE);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, 2);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reason_count, 1);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reasons[0].reason, EV_REFUSED_BLOB_WINDOWS + 1u);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reasons[0].count, 2);
    CHECK_EQ_U64(test, evhandback_kit_report.seq, seq);
    CHECK_EQ_U64(test, evhandback_kit_new.open_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_a_put_aside_refusal_written_by_new_program_is_found(ctest_t *test) {
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    evhandback_kit_new.write_refusal_on_close = true;
    evhandback_kit_new.refusal_reason = EV_REFUSED_BLOB_WINDOWS + 2u;
    evhandback_kit_new.refusal_count = 3;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_NEW);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_SCAN_WORK);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, 3);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reason_count, 1);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reasons[0].reason, EV_REFUSED_BLOB_WINDOWS + 2u);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reasons[0].count, 3);
    CHECK_EQ_U64(test, evhandback_kit_new.open_calls, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_refusal_reason_at_the_limit_passes_and_above_fails(ctest_t *test) {
    uint64_t seq;
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS, seq));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, 0);
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS + 1u, seq + 1u));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reasons[0].reason, EV_REFUSED_BLOB_WINDOWS + 1u);
}

static void t_zero_refusal_reason_is_refused(ctest_t *test) {
    uint64_t seq;
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), 0, seq));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, 1);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reasons[0].reason, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_sixteen_unknown_reasons_fit_and_one_more_sets_the_flag(ctest_t *test) {
    uint64_t seq;
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    for (uint16_t index = 0; index < EVHANDBACK_MAX_UNKNOWN_REASONS; index++) {
        uint16_t reason = (uint16_t)(EV_REFUSED_BLOB_WINDOWS + 1u + index);
        CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), reason, seq + index));
    }
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reason_count, EVHANDBACK_MAX_UNKNOWN_REASONS);
    CHECK(test, !evhandback_kit_report.more_unknown_reasons);
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(),
                                              EV_REFUSED_BLOB_WINDOWS + 1u + EVHANDBACK_MAX_UNKNOWN_REASONS,
                                              seq + EVHANDBACK_MAX_UNKNOWN_REASONS));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, EVHANDBACK_MAX_UNKNOWN_REASONS + 1u);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_reason_count, EVHANDBACK_MAX_UNKNOWN_REASONS);
    CHECK(test, evhandback_kit_report.more_unknown_reasons);
}

static void t_malformed_refusal_record_is_io_error(ctest_t *test) {
    uint64_t seq;
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    CHECK(test, evhandback_kit_append_bad_refusal(evhandback_kit_source_name(), 8, seq));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK(test, evhandback_kit_report.malformed_refusal);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_unknown_refusal_yields_to_poison_and_malformed(ctest_t *test) {
    ports_kfs_t files;
    uint64_t seq;
    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS + 1u, seq));
    files = simfs_port(&evhandback_kit_fs);
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, core_str_from_cstr("source.poisoned"), (ports_bytes_t){"0\n", 2}, 0600),
                 PORTS_KFS_OK);
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_POISONED);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, 1);
    CHECK_EQ_U64(test, evhandback_kit_new.open_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);

    setup_case(test, EV_REFUSED_BLOB_WINDOWS);
    seq = evhandback_kit_next_seq(evhandback_kit_source_name());
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS + 1u, seq));
    CHECK(test, evhandback_kit_append_bad_refusal(evhandback_kit_source_name(), 8, seq + 1u));
    CHECK(test, evhandback_kit_append_refusal(evhandback_kit_source_name(), EV_REFUSED_BLOB_WINDOWS + 2u, seq + 2u));
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.file_result, RAWFILE_CORRUPT);
    CHECK(test, evhandback_kit_report.malformed_refusal);
    CHECK_EQ_U64(test, evhandback_kit_report.unknown_refusals, 1);
    CHECK_EQ_U64(test, evhandback_kit_report.seq, seq);
    CHECK_EQ_U64(test, evhandback_kit_new.open_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

CTEST_SUITE("evhandback_refusal",
            {"an_old_program_cannot_read_an_input_that_was_put_aside",
             t_an_old_program_cannot_read_an_input_that_was_put_aside},
            {"a_put_aside_refusal_written_by_new_program_is_found",
             t_a_put_aside_refusal_written_by_new_program_is_found},
            {"refusal_reason_at_the_limit_passes_and_above_fails",
             t_refusal_reason_at_the_limit_passes_and_above_fails},
            {"zero_refusal_reason_is_refused", t_zero_refusal_reason_is_refused},
            {"sixteen_unknown_reasons_fit_and_one_more_sets_the_flag",
             t_sixteen_unknown_reasons_fit_and_one_more_sets_the_flag},
            {"malformed_refusal_record_is_io_error", t_malformed_refusal_record_is_io_error},
            {"unknown_refusal_yields_to_poison_and_malformed", t_unknown_refusal_yields_to_poison_and_malformed})
